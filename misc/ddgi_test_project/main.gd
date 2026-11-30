extends Node3D
## DDGI test scenes. Builds everything from code so the scenes stay easy to
## diff. See DDGI.md in the repository root.
##
## Views:
##   room     closed room: white walls, red and green side walls, colored
##            emissive panels, a moving light and moving objects
##   outdoor  sun with a time-of-day cycle, a large area of repeated
##            buildings and pillars; the camera flies through it (scrolling)
##   stress   thousands of instances, many fast-changing lights, moving
##            geometry and an orbiting camera
##   interior closed house lit only by the sun through one window, with a
##            windowless back room behind a doorway (bounce light only)
##   bleed    a white wall and a red sphere bouncing in front of it in
##            bright sun: the red bounce light on the wall (color bleeding,
##            blobs, lag); --shape=box|pole|plank|capsule for other shapes
##   tunnel   a closed concrete tunnel, 12 m long, open at one end onto
##            sunlit ground: inside, all light is indirect and dark (noise,
##            blotches); the camera looks from deep inside toward the opening;
##            --plain without the grid texture (path tracer comparisons)
##   reflect  a showroom with a glossy floor, a mirror and a water pool
##            (planar reflections), metal spheres and a box-projected
##            reflection probe, a skylight, a moving light and ball
##   texture  a closed room lit by the sun through a roof opening under an
##            alpha-scissor leaf canopy (dappled light), with a checker
##            textured floor and a striped poster (texture color bleeding)
##   forest   400 trees with alpha-scissor leaf cards in the sun (foliage
##            policy, cache memory); --trees=N

const VIEWS := {
	"room": [Vector3(0, 2.0, 3.6), Vector3(0, 1.6, -2.0)],
	"outdoor": [Vector3(200, 6, 40), Vector3(200, 2, 0)],
	"stress": [Vector3(-200, 18, 40), Vector3(-200, 0, 0)],
	"interior": [Vector3(395.0, 1.6, -4.0), Vector3(401.5, 1.0, 0.5)],
	"bleed": [Vector3(600.0, 1.6, -5.0), Vector3(600.0, 1.1, 2.0)],
	"tunnel": [Vector3(800.0, 1.4, 4.5), Vector3(800.3, 1.0, -6.0)],
	"reflect": [Vector3(1001.5, 1.7, 4.2), Vector3(1000.0, 0.9, -2.0)],
	"texture": [Vector3(1203.3, 2.2, 3.3), Vector3(1199.0, 0.4, -1.5)],
	"forest": [Vector3(1400.0, 2.0, 46.0), Vector3(1400.0, 3.0, 20.0)],
}
const VIEW_KEYS := ["room", "outdoor", "stress", "interior", "bleed", "tunnel", "reflect", "texture", "forest"]
const GI_MODES := ["none", "sdfgi", "ddgi"]
const DEBUG_MODE_COUNT := 7

var args := {}
var env: Environment
var sun: DirectionalLight3D
var camera: Camera3D
var hud: Label
var view := "room"
var gi_mode := "ddgi"
var animate := true
var move_camera := false
var time := 0.0
var animated: Array[Callable] = []
var bench_samples := []
# With --volume: a DDGIVolume node (fixed box) instead of the camera-following
# Environment cascades. Needed for baking.
var volume: DDGIVolume
var step_emissive: MeshInstance3D
var jitter_object: Callable
# The viewport the 3D scene renders to: the window, or with --res an
# offscreen SubViewport of exactly that size (the window can't be larger
# than the screen).
var vp: Viewport


func _ready() -> void:
	for arg in OS.get_cmdline_user_args():
		var parts: PackedStringArray = arg.trim_prefix("--").split("=", true, 1)
		args[parts[0]] = parts[1] if parts.size() > 1 else "1"

	vp = get_viewport()
	if args.has("res"):
		var res: PackedStringArray = args["res"].split("x")
		var sub := SubViewport.new()
		sub.size = Vector2i(int(res[0]), int(res[1]))
		sub.render_target_update_mode = SubViewport.UPDATE_ALWAYS
		add_child(sub)
		vp = sub

	_build_environment()
	_build_room(Vector3(0, 0, 0))
	_build_outdoor(Vector3(200, 0, 0))
	_build_stress(Vector3(-200, 0, 0))
	_build_interior(Vector3(400, 0, 0))
	_build_bleed(Vector3(600, 0, 0))
	_build_tunnel(Vector3(800, 0, 0))
	_build_reflect(Vector3(1000, 0, 0))
	_build_texture(Vector3(1200, 0, 0))
	# Only when asked for: its 2,800 instances would slow every view's
	# ray tracing scene and change their benchmarks.
	if args.get("view", "") == "forest":
		_build_forest(Vector3(1400, 0, 0))

	camera = Camera3D.new()
	camera.fov = 60.0
	camera.far = 600.0
	if vp == get_viewport():
		add_child(camera)
	else:
		vp.add_child(camera)
		# Show the offscreen image in the window too.
		var rect := TextureRect.new()
		rect.texture = (vp as SubViewport).get_texture()
		rect.set_anchors_preset(Control.PRESET_FULL_RECT)
		rect.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		rect.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		add_child(rect)

	hud = Label.new()
	hud.position = Vector2(12, 8)
	hud.add_theme_color_override("font_outline_color", Color.BLACK)
	hud.add_theme_constant_override("outline_size", 6)
	var hud_layer := CanvasLayer.new()
	hud_layer.add_child(hud)
	add_child(hud_layer)

	_apply_args()
	_setup_volume()
	hud.visible = args.get("hud", "1") == "1"

	if args.has("shot") or args.has("bench") or args.has("measure") or args.has("weather"):
		hud.visible = false
		_run_capture()
	elif args.has("chaos"):
		hud.visible = false
		_run_chaos(int(args["chaos"]))


func _apply_args() -> void:
	animate = args.get("anim", "1") == "1"
	move_camera = args.get("move", "0") == "1"
	if args.has("quality"):
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/quality", int(args["quality"]))
	if args.has("budget"):
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/gpu_time_budget_ms", float(args["budget"]))
	if args.has("half"):
		RenderingServer.gi_set_use_half_resolution(args["half"] == "1")
	# --osc=1: turn OSC-GI on (project setting and environment). --osc_off=N:
	# turn it off again after N frames (tests that its view state is freed).
	if args.has("osc"):
		var on: bool = args["osc"] == "1"
		ProjectSettings.set_setting("rendering/global_illumination/osc_gi/enabled", on)
		env.osc_gi_enabled = on
		if on and args.has("osc_off"):
			_osc_off_after(int(args["osc_off"]))
	# --osc_set=name:value,...: OSC-GI project settings by name (quality 4 = Custom
	# with the custom_* values), e.g. --osc_set=quality:4,custom_diffuse_history:16.
	if args.has("osc_set"):
		for pair in String(args["osc_set"]).split(","):
			var kv := pair.split(":")
			if kv.size() == 2:
				var value: Variant = float(kv[1]) if kv[1].contains(".") else int(kv[1])
				ProjectSettings.set_setting("rendering/global_illumination/osc_gi/" + kv[0], value)
	# --osc_debug=1..4: OSC-GI debug view (islands, entries, direct only, single bounce).
	if args.has("osc_debug"):
		ProjectSettings.set_setting("rendering/global_illumination/osc_gi/debug_view", int(args["osc_debug"]))
	# --apply_res=0..3: DDGI apply resolution (full, 1/2, 1/4, 1/8).
	if args.has("apply_res"):
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/apply_resolution", int(args["apply_res"]))
	if args.has("cascades"):
		env.ddgi_cascades = int(args["cascades"])
	if args.has("spacing"):
		env.ddgi_probe_spacing = float(args["spacing"])
	if args.has("grid"):
		var g: PackedStringArray = args["grid"].split(",")
		env.ddgi_probe_grid = Vector3i(int(g[0]), int(g[1]), int(g[2]))
	if args.has("hysteresis"):
		env.ddgi_hysteresis = float(args["hysteresis"])
	if args.has("energy"):
		env.ddgi_energy = float(args["energy"])
	# Screen-space effects and exposure for comparison shots.
	env.ssao_enabled = args.get("ssao", "0") == "1"
	env.ssil_enabled = args.get("ssil", "0") == "1"
	env.ssr_enabled = args.get("ssr", "0") == "1"
	if args.has("bounce"):
		env.ddgi_bounce_energy = float(args["bounce"])
	if args.has("tonemap_exposure"):
		env.tonemap_exposure = float(args["tonemap_exposure"])
	if args.has("realtime"):
		env.ddgi_realtime_updates = args["realtime"] == "1"
	if args.has("transition"):
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/light_transition_time", float(args["transition"]))
	if args.has("rt_rays"):
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/realtime_rays_per_probe", int(args["rt_rays"]))
	if args.has("reloc"):
		env.ddgi_probe_relocation = args["reloc"] == "1"
	if args.has("classify"):
		env.ddgi_probe_classification = args["classify"] == "1"
	env.ddgi_debug_mode = int(args.get("debug", "0"))
	env.pathtracing_enabled = args.get("pt", "0") == "1"
	env.pathtracing_samples_per_pixel = int(args.get("spp", "2"))
	if args.has("bounces"):
		env.pathtracing_max_bounces = int(args["bounces"])
	# --diffuse_bounces=N: path tracer diffuse bounce limit (default 2); 8 for references.
	if args.has("diffuse_bounces"):
		ProjectSettings.set_setting("rendering/pathtracing/max_diffuse_bounces", int(args["diffuse_bounces"]))
	env.pathtracing_denoiser = int(args.get("denoiser", "0"))
	if args.has("msaa"):
		vp.msaa_3d = int(args["msaa"]) # 0 off, 1 2x, 2 4x, 3 8x.
	if args.has("scale3d"):
		# 0 bilinear, 1 FSR1, 2 FSR2, 6 DLSS (see Viewport.Scaling3DMode).
		vp.scaling_3d_mode = int(args["scale3d"])
		vp.scaling_3d_scale = float(args.get("scale", "0.67"))
	if args.has("linear"):
		env.tonemap_mode = Environment.TONE_MAPPER_LINEAR
		env.tonemap_exposure = float(args.get("exposure", "1.0"))
	# Reflections (rendering/global_illumination/reflections/): --probes=0|1,
	# --probe_faces=N (cubemap faces per frame, 0 = legacy), --norm=0..1 (DDGI
	# normalization of probes), --ddgi_ambient=0|1 (DDGI overrides probe
	# ambient), --planar=0|1, --planar_half=0|1, --planar_max=N.
	var refl := "rendering/global_illumination/reflections/"
	if args.has("probes"):
		ProjectSettings.set_setting(refl + "probes_enabled", args["probes"] == "1")
	if args.has("probe_faces"):
		ProjectSettings.set_setting(refl + "probe_update_faces_per_frame", int(args["probe_faces"]))
	if args.has("norm"):
		ProjectSettings.set_setting(refl + "probe_ddgi_normalization", float(args["norm"]))
	if args.has("ddgi_ambient"):
		ProjectSettings.set_setting(refl + "ddgi_overrides_probe_ambient", args["ddgi_ambient"] == "1")
	if args.has("planar"):
		ProjectSettings.set_setting(refl + "planar_enabled", args["planar"] == "1")
	if args.has("planar_half"):
		ProjectSettings.set_setting(refl + "planar_resolution", int(args["planar_half"]))
	if args.has("planar_max"):
		ProjectSettings.set_setting(refl + "planar_max_reflectors", int(args["planar_max"]))
	if args.has("mirror_render"):
		ProjectSettings.set_setting(refl + "planar_mirror_render", int(args["mirror_render"]))
	if args.has("mirror_scale"):
		ProjectSettings.set_setting(refl + "planar_mirror_scale", float(args["mirror_scale"]))
	if args.has("adaptive"):
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/adaptive_budget", args["adaptive"] == "1")
	if args.has("ppf"):
		# Custom quality with this many probes traced per frame (other values as Medium).
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/quality", 4)
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/custom_probes_per_frame", int(args["ppf"]))
	if args.has("custom"):
		# Custom quality: rays per probe, probes per frame, irradiance and distance texels.
		var c: PackedStringArray = args["custom"].split(",")
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/quality", 4)
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/custom_rays_per_probe", int(c[0]))
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/custom_probes_per_frame", int(c[1]))
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/custom_irradiance_texels", int(c[2]))
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/custom_distance_texels", int(c[3]))
	if args.has("bclamp"):
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/brightness_clamp", float(args["bclamp"]))
	_set_gi_mode(args.get("gi", "ddgi"))
	_set_view(args.get("view", "room"))


func _set_gi_mode(p_mode: String) -> void:
	gi_mode = p_mode
	env.ddgi_enabled = p_mode == "ddgi"
	env.sdfgi_enabled = p_mode == "sdfgi"
	if hud:
		_update_hud()


func _set_view(p_view: String) -> void:
	if not VIEWS.has(p_view):
		push_error("Unknown view '%s'. Known: %s" % [p_view, ", ".join(VIEWS.keys())])
		p_view = "room"
	view = p_view
	camera.look_at_from_position(VIEWS[view][0], VIEWS[view][1])
	# --cam=x,y,z,tx,ty,tz: another camera position and target for the view.
	if args.has("cam"):
		var c: PackedStringArray = args["cam"].split(",")
		camera.look_at_from_position(Vector3(float(c[0]), float(c[1]), float(c[2])), Vector3(float(c[3]), float(c[4]), float(c[5])))
	if view == "bleed":
		# A bright sun from the side and a little behind the wall (see
		# _build_bleed()).
		sun.rotation_degrees = Vector3(-30, 75, 0)
		sun.light_energy = float(args.get("sun", "4.0"))
	elif view == "texture":
		# Steep, through the roof opening and the canopy (_build_texture()).
		sun.rotation_degrees = Vector3(-62, 25, 0)
		sun.light_energy = float(args.get("sun", "3.0"))
	# The sun is for the outdoor and stress areas; the room is closed anyway.
	_update_hud()


func _update_hud() -> void:
	var q: int = ProjectSettings.get_setting("rendering/global_illumination/ddgi/quality")
	hud.text = "view: %s   GI: %s   DDGI quality: %s   debug: %d   animation: %s   path tracing: %s\n1-7 views   G GI mode   U quality   Tab debug   L animation   M camera path   P path tracing\nfly: hold right mouse to look, WASD move, Q/E down/up, Shift faster" % [
		view, gi_mode, ["Low", "Medium", "High", "Ultra", "Custom"][q], env.ddgi_debug_mode,
		"on" if animate else "off", "on" if env.pathtracing_enabled else "off"]


func _process(delta: float) -> void:
	# Fixed time step when capturing, so a given --frames is reproducible.
	var capturing := args.has("shot") or args.has("bench") or args.has("measure") or args.has("weather")
	var dt := 1.0 / 60.0 if capturing else delta
	if animate:
		# --anim_speed=k: animation k times faster (moving-object tests).
		time += dt * float(args.get("anim_speed", "1"))
		for f in animated:
			f.call(time)
	elif jitter_object.is_valid():
		jitter_object.call()
	if move_camera:
		_camera_path(dt)
	elif not capturing:
		_fly(delta)
	# --churn=N: every N frames the outdoor area is freed and built again
	# from new meshes and materials, as a level streamer unloads and loads
	# cells (GI caches must free what they held and stay bounded).
	if args.has("churn") and Engine.get_process_frames() % int(args["churn"]) == 0:
		var old := get_node_or_null("Outdoor")
		if old:
			remove_child(old)
			old.queue_free()
			_build_outdoor(Vector3(200, 0, 0))
			print("CHURN frame=%d" % Engine.get_process_frames())


# Camera paths for moving-camera tests: through the outdoor area (scrolling
# probe volumes) or around the stress test.
func _camera_path(dt: float) -> void:
	if view == "outdoor":
		var speed := float(args.get("speed", "8.0"))
		camera.position.z -= speed * dt
		if camera.position.z < -160.0:
			camera.position.z = 40.0
	else:
		var target: Vector3 = VIEWS[view][1]
		var offset := camera.position - target
		camera.look_at_from_position(target + offset.rotated(Vector3.UP, 0.4 * dt), target)


const FLY_SPEED := 6.0
const FLY_SENSITIVITY := 0.003


func _fly(delta: float) -> void:
	var move := Vector3.ZERO
	if Input.is_physical_key_pressed(KEY_W):
		move.z -= 1.0
	if Input.is_physical_key_pressed(KEY_S):
		move.z += 1.0
	if Input.is_physical_key_pressed(KEY_A):
		move.x -= 1.0
	if Input.is_physical_key_pressed(KEY_D):
		move.x += 1.0
	if Input.is_physical_key_pressed(KEY_E):
		move.y += 1.0
	if Input.is_physical_key_pressed(KEY_Q):
		move.y -= 1.0
	if move != Vector3.ZERO:
		var speed := FLY_SPEED * (5.0 if Input.is_physical_key_pressed(KEY_SHIFT) else 1.0)
		camera.translate(move.normalized() * speed * delta)


func _unhandled_input(event: InputEvent) -> void:
	var button := event as InputEventMouseButton
	if button and button.button_index == MOUSE_BUTTON_RIGHT:
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED if button.pressed else Input.MOUSE_MODE_VISIBLE
	var motion := event as InputEventMouseMotion
	if motion and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
		var rot := camera.rotation
		rot.y -= motion.relative.x * FLY_SENSITIVITY
		rot.x = clampf(rot.x - motion.relative.y * FLY_SENSITIVITY, -1.5, 1.5)
		rot.z = 0.0
		camera.rotation = rot


func _unhandled_key_input(event: InputEvent) -> void:
	var key := event as InputEventKey
	if key == null or not key.pressed or key.echo:
		return
	if key.keycode >= KEY_1 and key.keycode <= KEY_7:
		_set_view(VIEW_KEYS[key.keycode - KEY_1])
	elif key.keycode == KEY_G:
		_set_gi_mode(GI_MODES[(GI_MODES.find(gi_mode) + 1) % GI_MODES.size()])
	elif key.keycode == KEY_U:
		var q: int = ProjectSettings.get_setting("rendering/global_illumination/ddgi/quality")
		ProjectSettings.set_setting("rendering/global_illumination/ddgi/quality", (q + 1) % 4)
	elif key.keycode == KEY_TAB:
		env.ddgi_debug_mode = (env.ddgi_debug_mode + 1) % DEBUG_MODE_COUNT
	elif key.keycode == KEY_L:
		animate = not animate
	elif key.keycode == KEY_M:
		move_camera = not move_camera
	elif key.keycode == KEY_P:
		env.pathtracing_enabled = not env.pathtracing_enabled
	_update_hud()


# --volume=cx,cy,cz,sx,sy,sz adds a DDGIVolume (center and size) with
# --vspacing= and --vcascades= (default 1 m, 1 cascade). --bake=path bakes it
# before the capture and saves the DDGIProbeData; --baked=path loads one with
# --bake_mode=0|1|2 (dynamic, baked, baked + dynamic; default 1),
# --bake_ls=0|1 (least-squares refinement of the bake; default 1).
func _osc_off_after(p_frames: int) -> void:
	for i in p_frames:
		await get_tree().process_frame
	env.osc_gi_enabled = false
	print("OSC_OFF frame=%d" % Engine.get_process_frames())


func _setup_volume() -> void:
	if not args.has("volume"):
		return
	var v: PackedStringArray = args["volume"].split(",")
	volume = DDGIVolume.new()
	volume.position = Vector3(float(v[0]), float(v[1]), float(v[2]))
	volume.size = Vector3(float(v[3]), float(v[4]), float(v[5]))
	volume.probe_spacing = float(args.get("vspacing", "1.0"))
	volume.cascades = int(args.get("vcascades", "1"))
	volume.enabled = gi_mode == "ddgi"
	if args.has("bounce"):
		volume.bounce_energy = float(args["bounce"])
	volume.realtime_updates = env.ddgi_realtime_updates
	# --bake_ls=0|1: least-squares refinement of the bake (default on).
	volume.bake_least_squares = args.get("bake_ls", "1") == "1"
	volume.auto_reflections = args.get("auto_refl", "1") == "1"
	volume.auto_reflection_probe_realtime = args.get("auto_refl_rt", "0") == "1"
	add_child(volume)
	if args.has("baked"):
		volume.probe_data = load(args["baked"])
		volume.bake_mode = int(args.get("bake_mode", "1"))


# --- Screenshots and benchmarks ---------------------------------------------

# --frames=N renders N frames first (probes converge), then either saves
# --shot=path.png, or measures --bench=N more frames and prints one BENCH line:
# GPU and CPU frame time, the DDGI pass times (with --gpu-profile on the
# engine command line) and video memory.
func _run_capture() -> void:
	RenderingServer.viewport_set_measure_render_time(vp.get_viewport_rid(), true)
	if args.has("bake") and volume:
		# --ps_scale3d=N: the project's default 3D scaling mode during the bake
		# (new viewports, like the bake's own, take it).
		if args.has("ps_scale3d"):
			ProjectSettings.set_setting("rendering/scaling_3d/mode", int(args["ps_scale3d"]))
			ProjectSettings.set_setting("rendering/scaling_3d/scale", 0.67)
		await RenderingServer.frame_post_draw
		var t0 := Time.get_ticks_msec()
		var data := volume.bake()
		var bake_ms := Time.get_ticks_msec() - t0
		var err := ResourceSaver.save(data, args["bake"], ResourceSaver.FLAG_COMPRESS) if data else FAILED
		print("BAKE %s in %d ms: %s, %d bytes" % [args["bake"], bake_ms, error_string(err), FileAccess.get_file_as_bytes(args["bake"]).size() if err == OK else 0])
	for i in int(args.get("frames", "120")):
		await RenderingServer.frame_post_draw
	# --auto_refl=0|1 (with --volume): the volume's automatic reflections.
	if volume:
		print("AUTO_REFL enabled=%s planar_reflectors=%d" % [volume.auto_reflections, volume.get_auto_planar_reflector_count()])

	if args.has("bench"):
		var frames := int(args["bench"])
		var gpu := 0.0
		var cpu := 0.0
		var passes := {}
		var start := Time.get_ticks_usec()
		for i in frames:
			await RenderingServer.frame_post_draw
			gpu += RenderingServer.viewport_get_measured_render_time_gpu(vp.get_viewport_rid())
			cpu += RenderingServer.viewport_get_measured_render_time_cpu(vp.get_viewport_rid())
			var p := _ddgi_pass_times()
			for k in p:
				passes[k] = passes.get(k, 0.0) + p[k]
		var wall_ms := (Time.get_ticks_usec() - start) / 1000.0 / frames
		# --dump_ts: the GPU timestamps of the last frame (names and ms), to find passes.
		if args.has("dump_ts"):
			var rd := RenderingServer.get_rendering_device()
			for i in rd.get_captured_timestamps_count() - 1:
				print("TS %3d %.3f %s" % [i, (rd.get_captured_timestamp_gpu_time(i + 1) - rd.get_captured_timestamp_gpu_time(i)) / 1000000.0, rd.get_captured_timestamp_name(i)])
		var pass_text := ""
		var ddgi_total := 0.0
		for k in passes:
			pass_text += "  %s=%.3f" % [k, passes[k] / frames]
			if k != "refl_probes" and k != "planar":
				ddgi_total += passes[k] / frames
		var vram := RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_VIDEO_MEM_USED) / 1048576.0
		var tex_mem := RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TEXTURE_MEM_USED) / 1048576.0
		var buf_mem := RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_BUFFER_MEM_USED) / 1048576.0
		print("BENCH view=%s gi=%s quality=%s half=%s budget=%s move=%s res=%dx%d scale3d=%s frames=%d  gpu_ms=%.3f cpu_ms=%.3f frame_ms=%.3f fps=%.1f  ddgi_ms=%.3f%s  vram_mb=%.1f tex_mb=%.1f buf_mb=%.1f" % [
			view, gi_mode, args.get("quality", "1"), args.get("half", "0"), args.get("budget", "0"), args.get("move", "0"), vp.get_visible_rect().size.x, vp.get_visible_rect().size.y,
			args.get("scale3d", "native"), frames, gpu / frames, cpu / frames, wall_ms, 1000.0 / wall_ms,
			ddgi_total, pass_text, vram, tex_mem, buf_mem])

	if args.has("measure"):
		await _measure(int(args["measure"]))

	# --weather=dir: a storm rolls in over --weather_frames (default 120)
	# frames: the sun dims to a cold light and the sky darkens. Every frame
	# from the start to 120 frames after the end is saved as dir/fNNN.png
	# (use --debug=1 to see only the indirect light).
	if args.has("weather"):
		var dir: String = args["weather"]
		DirAccess.make_dir_recursive_absolute(dir)
		var n := int(args.get("weather_frames", "120"))
		var sky_mat := env.sky.sky_material as ProceduralSkyMaterial
		for f in n + 120:
			var t := clampf(float(f) / n, 0.0, 1.0)
			sun.light_energy = lerpf(1.5, 0.25, t)
			sun.light_color = Color.WHITE.lerp(Color(0.6, 0.66, 0.8), t)
			sky_mat.energy_multiplier = lerpf(1.0, 0.25, t)
			await RenderingServer.frame_post_draw
			vp.get_texture().get_image().save_png(dir.path_join("f%03d.png" % f))
		print("WEATHER %d frames saved to %s" % [n + 120, dir])

	if args.has("shot"):
		var path: String = args["shot"]
		var err := vp.get_texture().get_image().save_png(path)
		print("Screenshot %s: %s" % [path, error_string(err)])

	# --settle=N: stop the camera after --shot, wait N frames for the probes to
	# converge and save --shot with _settled appended. The difference between
	# the two images is the error that scrolling leaves while moving.
	if args.has("settle") and args.has("shot"):
		move_camera = false
		for i in int(args["settle"]):
			await RenderingServer.frame_post_draw
		var path: String = String(args["shot"]).get_basename() + "_settled.png"
		vp.get_texture().get_image().save_png(path)
		print("Screenshot %s" % path)

	# --switch: turn every light and emitter of the current view off, then
	# save --shot with _N appended N frames later for each N in --after
	# (default 1,5,10,20,40,80), to measure how fast the GI follows.
	if args.has("switch") and args.has("shot"):
		for light in find_children("*", "Light3D", true, false):
			light.visible = false
		for node in find_children("*", "MeshInstance3D", true, false):
			var mat := (node as MeshInstance3D).material_override as StandardMaterial3D
			if mat and mat.emission_enabled:
				mat.emission_energy_multiplier = 0.0
		# Something to light the room again: one white panel on the ceiling.
		var panel := _box(self, Vector3(0, 3.95, 0), Vector3(1.5, 0.05, 1.5), _emissive(Color.WHITE, 8.0))
		panel.name = "SwitchPanel"
		var frame := 0
		for n in String(args.get("after", "1,5,10,20,40,80")).split(","):
			while frame < int(n):
				await RenderingServer.frame_post_draw
				frame += 1
			var path: String = String(args["shot"]).get_basename() + "_%d.png" % frame
			vp.get_texture().get_image().save_png(path)
			print("Screenshot %s" % path)
	get_tree().quit()


# --chaos=N: N runtime changes, 20 frames apart, chosen by a fixed seed
# (--seed=): DDGI settings and quality, apply resolution, near-field rays,
# realtime updates, half resolution GI, debug modes, the GI mode (SDFGI and
# back), views, the viewport size and the 3D scale. Prints one CHAOS line
# per change and "CHAOS done" at the end; a stable build shows no ERROR
# lines and doesn't crash.
func _run_chaos(p_steps: int) -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = int(args.get("seed", "1"))
	var sizes := [Vector2i(640, 360), Vector2i(1280, 720), Vector2i(1001, 563), Vector2i(320, 200)]
	for step in p_steps:
		for i in 20:
			await RenderingServer.frame_post_draw
		var change := ""
		match rng.randi() % (17 if args.has("chaos_refl") else 13):
			0:
				var q := rng.randi() % 5
				ProjectSettings.set_setting("rendering/global_illumination/ddgi/quality", q)
				change = "quality=%d" % q
			1:
				var r := rng.randi() % 4
				ProjectSettings.set_setting("rendering/global_illumination/ddgi/apply_resolution", r)
				change = "apply_res=%d" % r
			2:
				var on := rng.randi() % 2 == 0
				ProjectSettings.set_setting("rendering/global_illumination/ddgi/emissive_lights", on)
				change = "emissive_lights=%s" % on
			3:
				env.ddgi_realtime_updates = not env.ddgi_realtime_updates
				change = "realtime=%s" % env.ddgi_realtime_updates
			4:
				var half := rng.randi() % 2 == 0
				RenderingServer.gi_set_use_half_resolution(half)
				change = "half=%s" % half
			5:
				env.ddgi_debug_mode = rng.randi() % 7
				change = "debug=%d" % env.ddgi_debug_mode
			6:
				var modes := ["ddgi", "sdfgi", "none", "ddgi"]
				_set_gi_mode(modes[rng.randi() % modes.size()])
				change = "gi=%s" % gi_mode
			7:
				_set_view(VIEWS.keys()[rng.randi() % VIEWS.size()])
				change = "view=%s" % view
			8:
				if vp is SubViewport:
					(vp as SubViewport).size = sizes[rng.randi() % sizes.size()]
					change = "size=%s" % (vp as SubViewport).size
			9:
				vp.scaling_3d_scale = [1.0, 0.77, 0.5][rng.randi() % 3]
				change = "scale3d=%.2f" % vp.scaling_3d_scale
			10:
				env.ddgi_cascades = 1 + rng.randi() % 4
				change = "cascades=%d" % env.ddgi_cascades
			11:
				env.ddgi_probe_spacing = [0.5, 1.0, 2.0][rng.randi() % 3]
				change = "spacing=%.1f" % env.ddgi_probe_spacing
			12:
				var g := [Vector3i(24, 12, 24), Vector3i(16, 8, 16), Vector3i(32, 16, 32)]
				env.ddgi_probe_grid = g[rng.randi() % g.size()]
				change = "grid=%s" % env.ddgi_probe_grid
			# --chaos_refl: reflection settings too (and only the reflect view).
			13:
				var on := rng.randi() % 3 != 0
				ProjectSettings.set_setting("rendering/global_illumination/reflections/planar_enabled", on)
				change = "planar=%s" % on
			14:
				var r := rng.randi() % 2
				ProjectSettings.set_setting("rendering/global_illumination/reflections/planar_resolution", r)
				change = "planar_resolution=%d" % r
			15:
				var f: int = [0, 1, 2, 6][rng.randi() % 4]
				ProjectSettings.set_setting("rendering/global_illumination/reflections/probe_update_faces_per_frame", f)
				change = "probe_faces=%d" % f
			16:
				var on := rng.randi() % 3 != 0
				ProjectSettings.set_setting("rendering/global_illumination/reflections/probes_enabled", on)
				for probe in find_children("*", "ReflectionProbe", true, false):
					(probe as ReflectionProbe).update_mode = rng.randi() % 2
				change = "probes=%s, modes changed" % on
		if args.has("chaos_refl") and view != "reflect" and rng.randi() % 2 == 0:
			_set_view("reflect")
		print("CHAOS %d %s" % [step, change])
	for i in 60:
		await RenderingServer.frame_post_draw
	print("CHAOS done steps=%d" % p_steps)
	get_tree().quit()


# --measure=N: N frames of the final image (sRGB decoded to linear). Prints
# one MEASURE line: the mean linear luminance (brightness, compare against
# --pt=1), the mean temporal standard deviation of each pixel in 8-bit levels
# (flicker) and the share of pixels whose deviation is above 2 levels. With
# --mean=path the per-pixel mean image is saved too, with --stdmap=path the
# deviation (white = 8 levels). Every second pixel per
# axis is used. With --anim=0 a perfect result has no flicker at all.
func _measure(p_frames: int) -> void:
	# --sun_step=factor: multiply the sun energy as the measurement starts, to
	# trace how fast the indirect light follows (with --trace_mean=1).
	if args.has("sun_step") and sun:
		sun.light_energy *= float(args["sun_step"])
	# --anim_stop=1: the animation stops as the measurement starts, to trace
	# how fast the light settles after objects stop moving (--trace_mean=1),
	# or to compare the stopped pose with the path tracer.
	if args.get("anim_stop", "0") == "1":
		animate = false
	# The emissive step test: the sphere jumps 4.5 m across the room. Prints
	# how far the image still is from where it ends up (STEPERR: mean
	# absolute difference to the mean of the last 30 frames, minus the noise
	# floor, as a share of the difference at the jump), then the frames to
	# 50% / 90% / 98%. The noise floor is the mean error of frames
	# p_frames - 200 to p_frames - 30 (use --measure=600).
	if step_emissive:
		step_emissive.position = Vector3(-1.0, 0.6, -2.5)
	var step_frames: Array[PackedFloat32Array] = []
	var w := 0
	var h := 0
	var sum := PackedFloat32Array()
	var sum_sq := PackedFloat32Array()
	var sum_rgb := PackedFloat32Array()
	for f in p_frames:
		await RenderingServer.frame_post_draw
		var img := vp.get_texture().get_image()
		img.convert(Image.FORMAT_RGB8)
		var data := img.get_data()
		if f == 0:
			w = img.get_width() / 2
			h = img.get_height() / 2
			sum.resize(w * h)
			sum_sq.resize(w * h)
			sum_rgb.resize(w * h * 3)
			sum.fill(0.0)
			sum_sq.fill(0.0)
			sum_rgb.fill(0.0)
		var stride := img.get_width() * 3
		if args.has("trace_px"):
			var tp: PackedStringArray = args["trace_px"].split(",")
			var tc := img.get_pixel(int(tp[0]), int(tp[1]))
			print("PX %d %.1f" % [f, 255.0 * (0.2126 * tc.r + 0.7152 * tc.g + 0.0722 * tc.b)])
		var frame_sum := 0.0
		var frame_luma := PackedFloat32Array()
		if step_emissive:
			frame_luma.resize(w * h)
		for y in h:
			var row := y * 2 * stride
			for x in w:
				var o := row + x * 6
				var r := data[o]
				var g := data[o + 1]
				var b := data[o + 2]
				var luma := 0.2126 * r + 0.7152 * g + 0.0722 * b
				var i := y * w + x
				sum[i] += luma
				frame_sum += luma
				if step_emissive:
					frame_luma[i] = luma
				sum_sq[i] += luma * luma
				sum_rgb[i * 3] += r
				sum_rgb[i * 3 + 1] += g
				sum_rgb[i * 3 + 2] += b
		# --trace_mean=1: the image mean (8-bit luma) of every captured frame.
		if args.has("trace_mean"):
			print("MEANF %d %.3f" % [f, frame_sum / float(w * h)])
		if step_emissive:
			step_frames.push_back(frame_luma)
	if step_emissive and p_frames > 60:
		var final := PackedFloat32Array()
		final.resize(w * h)
		final.fill(0.0)
		for f in range(p_frames - 30, p_frames):
			for i in w * h:
				final[i] += step_frames[f][i] / 30.0
		var errors := PackedFloat32Array()
		for f in p_frames:
			var e := 0.0
			for i in w * h:
				e += absf(step_frames[f][i] - final[i])
			errors.push_back(e / (w * h))
		var floor_from := maxi(p_frames - 200, 1)
		var noise_floor := 0.0
		for f in range(floor_from, p_frames - 30):
			noise_floor += errors[f] / float(p_frames - 30 - floor_from)
		var span := maxf(errors[0] - noise_floor, 1e-6)
		var reached := [-1, -1, -1]
		var levels := [0.5, 0.1, 0.02]
		for k in 3:
			for f in p_frames:
				if errors[f] - noise_floor <= span * levels[k]:
					reached[k] = f
					break
		for f in range(0, p_frames, 10):
			print("STEPERR %d %.3f" % [f, (errors[f] - noise_floor) / span])
		print("EMISSIVE_STEP start_err=%.3f noise_floor=%.3f frames50=%d frames90=%d frames98=%d" % [errors[0], noise_floor, reached[0], reached[1], reached[2]])
	var n := float(p_frames)
	var lin_sum := 0.0
	var std_sum := 0.0
	var flicker_pixels := 0
	var mean_img := Image.create(w, h, false, Image.FORMAT_RGB8)
	var std_img := Image.create(w, h, false, Image.FORMAT_RGB8)
	for y in h:
		for x in w:
			var i := y * w + x
			var c := Color8(int(sum_rgb[i * 3] / n), int(sum_rgb[i * 3 + 1] / n), int(sum_rgb[i * 3 + 2] / n))
			mean_img.set_pixel(x, y, c)
			var lc := c.srgb_to_linear()
			lin_sum += 0.2126 * lc.r + 0.7152 * lc.g + 0.0722 * lc.b
			var m := sum[i] / n
			var sd := sqrt(maxf(sum_sq[i] / n - m * m, 0.0))
			std_sum += sd
			std_img.set_pixel(x, y, Color(minf(sd / 8.0, 1.0), minf(sd / 8.0, 1.0), minf(sd / 8.0, 1.0)))
			if sd > 2.0:
				flicker_pixels += 1
	var count := float(w * h)
	print("MEASURE view=%s gi=%s quality=%s anim=%s frames=%d  mean_linear=%.4f  flicker_std=%.3f  flicker_px=%.2f%%" % [
		view, gi_mode, args.get("quality", "1"), args.get("anim", "1"), p_frames, lin_sum / count, std_sum / count, 100.0 * flicker_pixels / count])
	if args.has("mean"):
		mean_img.save_png(args["mean"])
	if args.has("stdmap"):
		# White = 8 levels or more of standard deviation.
		std_img.save_png(args["stdmap"])


# DDGI pass times (ms) of the last captured frame, from the RenderingDevice
# timestamps (needs --gpu-profile). Each pass lasts until the next timestamp.
func _ddgi_pass_times() -> Dictionary:
	var rd := RenderingServer.get_rendering_device()
	var result := {}
	if rd == null:
		return result
	var count := rd.get_captured_timestamps_count()
	var in_as := false
	var in_probes := false
	for i in count - 1:
		var name := rd.get_captured_timestamp_name(i)
		# GPU times are in nanoseconds.
		var ms := (rd.get_captured_timestamp_gpu_time(i + 1) - rd.get_captured_timestamp_gpu_time(i)) / 1000000.0
		var key := ""
		if name.begins_with("Render ReflectionProbes"):
			in_probes = name != "Render ReflectionProbes Done"
		if in_probes:
			result["refl_probes"] = result.get("refl_probes", 0.0) + ms
			continue
		if name == "Process Planar Reflections":
			result["planar"] = result.get("planar", 0.0) + ms
			continue
		if name == "DDGI Build Acceleration Structures":
			in_as = true
			key = "as"
		elif in_as and (name == "BLAS Build" or name == "TLAS Build"):
			key = "as"
		elif name == "DDGI Done":
			in_as = false
		elif name.begins_with("OSC-GI ") and name != "OSC-GI Done":
			in_as = false
			key = "osc_" + name.trim_prefix("OSC-GI ").to_snake_case()
		elif name.begins_with("DDGI "):
			in_as = false
			key = name.trim_prefix("DDGI ").to_snake_case()
		else:
			in_as = false
		if key != "":
			result[key] = result.get(key, 0.0) + ms
	return result


# --- Building blocks --------------------------------------------------------

func _mat(p_albedo: Color, p_roughness := 0.8, p_metallic := 0.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = p_albedo
	m.roughness = p_roughness
	m.metallic = p_metallic
	# --lambert: Lambert diffuse (the path tracer's BRDF) instead of the
	# default Burley, to compare the raster's direct light with it.
	if args.has("lambert"):
		m.diffuse_mode = BaseMaterial3D.DIFFUSE_LAMBERT
	# --nospec: no specular reflection (direct light comparisons).
	if args.has("nospec"):
		m.metallic_specular = 0.0
	return m


func _emissive(p_color: Color, p_energy: float) -> StandardMaterial3D:
	var m := _mat(p_color, 1.0)
	m.emission_enabled = true
	m.emission = p_color
	m.emission_energy_multiplier = p_energy
	return m


func _box(p_parent: Node3D, p_pos: Vector3, p_size: Vector3, p_mat: Material, p_name := "") -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var mesh := BoxMesh.new()
	mesh.size = p_size
	mi.mesh = mesh
	mi.material_override = p_mat
	mi.position = p_pos
	if p_name != "":
		mi.name = p_name
	p_parent.add_child(mi)
	return mi


func _sphere(p_parent: Node3D, p_pos: Vector3, p_radius: float, p_mat: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var mesh := SphereMesh.new()
	mesh.radius = p_radius
	mesh.height = p_radius * 2.0
	mi.mesh = mesh
	mi.material_override = p_mat
	mi.position = p_pos
	p_parent.add_child(mi)
	return mi


func _build_environment() -> void:
	env = Environment.new()
	env.background_mode = Environment.BG_SKY
	var sky := Sky.new()
	var sky_mat := ProceduralSkyMaterial.new()
	sky.sky_material = sky_mat
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	var world_env := WorldEnvironment.new()
	world_env.environment = env
	add_child(world_env)

	sun = DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, -30, 0)
	sun.light_energy = 1.5
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 200.0
	add_child(sun)
	animated.append(func(t: float) -> void:
		if view != "bleed" and args.get("tod", "1") == "1":
			# A day in 60 seconds: the sun sweeps from morning to evening.
			sun.rotation_degrees = Vector3(-15.0 - 60.0 * absf(sin(t * TAU / 60.0)), -30.0 + t * 6.0, 0))


# Closed room (walls are boxes, so probes outside them are classified as
# outside). Lit by a moving omni light and emissive panels only.
func _build_room(o: Vector3) -> void:
	var room := Node3D.new()
	room.name = "Room"
	room.position = o
	add_child(room)
	var white := _mat(Color(0.8, 0.8, 0.8))
	var t := 0.3
	_box(room, Vector3(0, -t * 0.5, 0), Vector3(8 + 2 * t, t, 8 + 2 * t), white) # Floor.
	_box(room, Vector3(0, 4 + t * 0.5, 0), Vector3(8 + 2 * t, t, 8 + 2 * t), white) # Ceiling.
	_box(room, Vector3(0, 2, -4 - t * 0.5), Vector3(8, 4, t), white) # Back.
	_box(room, Vector3(0, 2, 4 + t * 0.5), Vector3(8, 4, t), white) # Front (behind the camera).
	_box(room, Vector3(-4 - t * 0.5, 2, 0), Vector3(t, 4, 8), _mat(Color(0.75, 0.08, 0.06))) # Left, red.
	_box(room, Vector3(4 + t * 0.5, 2, 0), Vector3(t, 4, 8), _mat(Color(0.08, 0.6, 0.1))) # Right, green.

	# Colored emissive panels: they light the room only through GI.
	_box(room, Vector3(-1.5, 2.6, -3.95), Vector3(1.6, 0.6, 0.05), _emissive(Color(1.0, 0.45, 0.1), 6.0), "PanelOrange")
	_box(room, Vector3(1.5, 2.6, -3.95), Vector3(1.6, 0.6, 0.05), _emissive(Color(0.1, 0.5, 1.0), 6.0), "PanelBlue")

	# Static furniture.
	_box(room, Vector3(-2.0, 0.6, -1.5), Vector3(1.2, 1.2, 1.2), white)
	_box(room, Vector3(2.2, 1.0, -2.2), Vector3(0.9, 2.0, 0.9), _mat(Color(0.9, 0.85, 0.3)))

	# Moving objects.
	var spinner := _box(room, Vector3(0.5, 0.8, -0.5), Vector3(1.0, 1.0, 1.0), _mat(Color(0.9, 0.9, 0.9)))
	var ball := _sphere(room, Vector3(0, 0.5, 1.0), 0.5, _mat(Color(0.2, 0.3, 0.9)))
	animated.append(func(time_s: float) -> void:
		spinner.rotation.y = time_s * 0.8
		ball.position = Vector3(sin(time_s * 0.7) * 2.5, 0.5 + absf(sin(time_s * 2.0)) * 1.0, 1.0))

	# A moving, color-changing omni light.
	var lamp := OmniLight3D.new()
	lamp.omni_range = 9.0
	lamp.light_energy = 2.0
	lamp.shadow_enabled = true
	lamp.position = Vector3(0, 3.2, 0)
	room.add_child(lamp)
	animated.append(func(time_s: float) -> void:
		lamp.position = Vector3(sin(time_s * 0.5) * 2.5, 3.2, cos(time_s * 0.5) * 2.0 - 0.5)
		lamp.light_color = Color.from_hsv(fmod(time_s * 0.05, 1.0), 0.3, 1.0))


# Outdoor area: rows of open-fronted buildings, colored walls and pillars over
# a 400 m ground, so the camera can fly far through scrolling probe volumes.
func _build_outdoor(o: Vector3) -> void:
	var area := Node3D.new()
	area.name = "Outdoor"
	area.position = o
	add_child(area)
	_box(area, Vector3(0, -0.5, -60), Vector3(240, 1, 400), _mat(Color(0.45, 0.42, 0.38)))
	var colors := [Color(0.8, 0.2, 0.15), Color(0.2, 0.6, 0.25), Color(0.85, 0.8, 0.7), Color(0.25, 0.35, 0.8), Color(0.9, 0.7, 0.2)]
	var rng := RandomNumberGenerator.new()
	rng.seed = 1234
	for row in range(-12, 4):
		for side in [-1, 1]:
			var z := row * 14.0
			var x: float = side * (10.0 + rng.randf() * 6.0)
			var h := 4.0 + rng.randf() * 8.0
			var w := 6.0 + rng.randf() * 4.0
			var c: Color = colors[rng.randi() % colors.size()]
			# Three walls and a roof: an open-fronted building facing the street.
			var b := Node3D.new()
			b.position = Vector3(x, 0, z)
			area.add_child(b)
			_box(b, Vector3(side * w * 0.5, h * 0.5, 0), Vector3(0.4, h, 8), _mat(c))
			_box(b, Vector3(0, h * 0.5, -4), Vector3(w, h, 0.4), _mat(c))
			_box(b, Vector3(0, h * 0.5, 4), Vector3(w, h, 0.4), _mat(c))
			_box(b, Vector3(0, h + 0.2, 0), Vector3(w + 0.4, 0.4, 8.4), _mat(Color(0.3, 0.3, 0.3)))
		# Pillars along the street.
		for k in 3:
			_box(area, Vector3(-3 + k * 3.0, 2.0, row * 14.0 + 7.0), Vector3(0.6, 4.0, 0.6), _mat(Color(0.85, 0.85, 0.85)))


# Stress test: thousands of instances (MultiMesh), moving geometry and many
# fast-changing lights.
func _build_stress(o: Vector3) -> void:
	var area := Node3D.new()
	area.name = "Stress"
	area.position = o
	add_child(area)
	_box(area, Vector3(0, -0.5, 0), Vector3(120, 1, 120), _mat(Color(0.6, 0.6, 0.6)))

	var count := int(args.get("instances", "4000"))
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	var cube := BoxMesh.new()
	cube.size = Vector3(1, 1, 1)
	var cube_mat := _mat(Color.WHITE)
	cube_mat.vertex_color_use_as_albedo = true
	cube.material = cube_mat
	mm.mesh = cube
	mm.instance_count = count
	var rng := RandomNumberGenerator.new()
	rng.seed = 42
	for i in count:
		var p := Vector3(rng.randf_range(-55, 55), 0, rng.randf_range(-55, 55))
		var s := rng.randf_range(0.5, 2.5)
		var h := rng.randf_range(0.5, 6.0)
		mm.set_instance_transform(i, Transform3D(Basis.from_scale(Vector3(s, h, s)).rotated(Vector3.UP, rng.randf() * TAU), p + Vector3(0, h * 0.5, 0)))
		mm.set_instance_color(i, Color.from_hsv(rng.randf(), 0.5, 0.9))
	var mmi := MultiMeshInstance3D.new()
	mmi.multimesh = mm
	area.add_child(mmi)

	# Moving geometry.
	var movers: Array[MeshInstance3D] = []
	for i in 40:
		movers.append(_box(area, Vector3(rng.randf_range(-40, 40), 3.0, rng.randf_range(-40, 40)), Vector3(3, 0.5, 3), _mat(Color.from_hsv(rng.randf(), 0.7, 0.9))))
	animated.append(func(t: float) -> void:
		for i in movers.size():
			movers[i].position.y = 3.0 + sin(t * 1.5 + i) * 2.5
			movers[i].rotation.y = t + i)

	# Many lights that change quickly.
	var lights: Array[OmniLight3D] = []
	for i in int(args.get("lights", "32")):
		var l := OmniLight3D.new()
		l.omni_range = 14.0
		l.light_energy = 3.0
		l.position = Vector3(rng.randf_range(-50, 50), 2.5, rng.randf_range(-50, 50))
		area.add_child(l)
		lights.append(l)
	animated.append(func(t: float) -> void:
		for i in lights.size():
			lights[i].light_color = Color.from_hsv(fmod(t * 0.5 + i * 0.13, 1.0), 1.0, 1.0)
			lights[i].light_energy = 1.5 + 1.5 * sin(t * 4.0 + i))


# Interior: a closed house lit only by the sun through one window in the
# front wall. A partition with a doorway separates a windowless back room that
# only gets bounce light. Thick walls, so the probes inside them are found.
func _build_interior(o: Vector3) -> void:
	var house := Node3D.new()
	house.name = "Interior"
	house.position = o
	add_child(house)
	_box(house, Vector3(0, -0.5, 0), Vector3(60, 1, 60), _mat(Color(0.4, 0.45, 0.35))) # Ground outside.
	var plaster := _mat(Color(0.75, 0.72, 0.68))
	var t := 0.3
	var hgt := 3.0
	_box(house, Vector3(0, hgt + t * 0.5, 0), Vector3(12 + 2 * t, t, 10 + 2 * t), plaster) # Ceiling.
	_box(house, Vector3(0, 0.02, 0), Vector3(12, 0.04, 10), _mat(Color(0.55, 0.4, 0.28))) # Wooden floor.
	_box(house, Vector3(0, hgt * 0.5, -5 - t * 0.5), Vector3(12 + 2 * t, hgt, t), plaster) # Back.
	_box(house, Vector3(-6 - t * 0.5, hgt * 0.5, 0), Vector3(t, hgt, 10), plaster) # Left.
	_box(house, Vector3(6 + t * 0.5, hgt * 0.5, 0), Vector3(t, hgt, 10), plaster) # Right.
	# Front wall (toward the sun) with a window from x -3.5 to -0.5, y 0.9 to 2.3.
	var front_z := 5 + t * 0.5
	_box(house, Vector3(-4.75 - t * 0.5, hgt * 0.5, front_z), Vector3(2.5 + t, hgt, t), plaster)
	_box(house, Vector3(2.75 + t * 0.5, hgt * 0.5, front_z), Vector3(6.5 + t, hgt, t), plaster)
	_box(house, Vector3(-2.0, 0.45, front_z), Vector3(3.0, 0.9, t), plaster)
	_box(house, Vector3(-2.0, 2.65, front_z), Vector3(3.0, 0.7, t), plaster)
	# Partition at x = 1.5 with a doorway from z -1.0 to 0.4, 2.2 m high.
	_box(house, Vector3(1.5, hgt * 0.5, -3.0), Vector3(t, hgt, 4.0), plaster)
	_box(house, Vector3(1.5, hgt * 0.5, 2.7), Vector3(t, hgt, 4.6), plaster)
	_box(house, Vector3(1.5, 2.6, -0.3), Vector3(t, 0.8, 1.4), plaster)
	# Furniture: a sofa block and a table in the lit room, a cabinet in the back room.
	_box(house, Vector3(-4.5, 0.4, -2.5), Vector3(1.0, 0.8, 2.5), _mat(Color(0.2, 0.3, 0.6)))
	_box(house, Vector3(-1.5, 0.75, -1.0), Vector3(1.4, 0.06, 0.9), _mat(Color(0.6, 0.45, 0.3)))
	_box(house, Vector3(4.5, 0.9, -3.8), Vector3(1.6, 1.8, 0.6), _mat(Color(0.7, 0.25, 0.2)))
	_sphere(house, Vector3(3.5, 0.4, 1.5), 0.4, _mat(Color(0.85, 0.85, 0.85)))
	# --emissive_step=1: a bright emissive sphere in the lit room. It moves to
	# another spot when the measurement starts (see _measure()).
	if args.get("emissive_step", "0") == "1":
		step_emissive = _sphere(house, Vector3(-4.0, 0.6, 1.5), 0.25, _emissive(Color(1.0, 0.55, 0.2), 40.0))


# Color bleeding: a white wall, 2 m high, and a red sphere bouncing in front
# of it. A bright sun (set in _set_view(), --sun=<energy>, default 4), 30
# degrees high, comes from the side and a little from behind the wall: it
# lights the sphere, also the side that faces the wall, while the wall's
# front gets no direct sun, so the red bounce light shows on it. The DDGI
# indirect light view (--debug=1) shows the bounce alone. --anim=0 stops
# the sphere.
func _build_bleed(o: Vector3) -> void:
	var bleed := Node3D.new()
	bleed.name = "Bleed"
	bleed.position = o
	add_child(bleed)
	var white := _mat(Color(0.85, 0.85, 0.85))
	_box(bleed, Vector3(0, -0.5, 0), Vector3(30, 1, 30), white) # Floor.
	_box(bleed, Vector3(0, 1.0, 2.15), Vector3(10, 2, 0.3), white) # Wall, front at z = 2.
	# --shape: ball (default), box, pole, plank or capsule, all red. The
	# other shapes also turn slowly, so their light changes with their
	# orientation. Their lowest point stays about where the ball's is.
	var red := _mat(Color(0.8, 0.04, 0.03))
	var shape: String = args.get("shape", "ball")
	var ball: MeshInstance3D
	var low := 0.6 # Height of the center at the lowest point.
	var reach := 0.6 # Farthest point from the center, turning included.
	match shape:
		"box":
			ball = _box(bleed, Vector3.ZERO, Vector3(1.0, 1.0, 1.0), red)
			low = 0.85
			reach = 0.87
		"pole":
			ball = MeshInstance3D.new()
			var cylinder := CylinderMesh.new()
			cylinder.top_radius = 0.12
			cylinder.bottom_radius = 0.12
			cylinder.height = 2.2
			ball.mesh = cylinder
			ball.material_override = red
			bleed.add_child(ball)
			low = 1.2
			reach = 1.11
		"plank":
			ball = _box(bleed, Vector3.ZERO, Vector3(1.8, 0.06, 0.9), red)
			low = 0.5
			reach = 1.01
		"capsule":
			ball = MeshInstance3D.new()
			var capsule := CapsuleMesh.new()
			capsule.radius = 0.35
			capsule.height = 1.6
			ball.mesh = capsule
			ball.material_override = red
			bleed.add_child(ball)
			low = 0.95
			reach = 0.8
		_:
			ball = _sphere(bleed, Vector3.ZERO, 0.6, red)
	ball.name = "BleedObject"
	var place := func(time_s: float) -> void:
		# Its farthest point passes 0.1 to 0.4 m in front of the wall (z = 2).
		ball.position = Vector3(sin(time_s * 0.5) * 3.0, low + absf(sin(time_s * 1.6)) * 1.2, 2.0 - reach - 0.1 - 0.3 * (0.5 + 0.5 * sin(time_s * 0.23)))
		if shape != "ball":
			ball.rotation = Vector3(0.6 * sin(time_s * 0.3), time_s * 0.4, 0.4 * sin(time_s * 0.21))
	place.call(0.0)
	animated.append(place)
	# --jitter: with --anim=0, the object moves by 0.1 mm every frame, so it
	# counts as a moving object (DDGI skip_moving_objects) but stays in place
	# (comparisons with the path tracer).
	if args.has("jitter"):
		var step := [0]
		jitter_object = func() -> void:
			step[0] += 1
			ball.position.x += 0.0001 if step[0] % 2 == 0 else -0.0001


# Textures and alpha test against the path tracer: a closed room 8 x 8 m
# and 3 m high, lit only by the sun through a 2 x 2 m roof opening under a
# leaf canopy (an alpha-scissor plane, half leaves, half holes). The floor
# is an orange and white checker (0.5 m tiles), the back wall carries a
# blue and yellow striped poster: their bounce light is the textures' mean
# color, not the material's white.
func _build_texture(o: Vector3) -> void:
	var room := Node3D.new()
	room.name = "Texture"
	room.position = o
	add_child(room)
	var white := _mat(Color(0.8, 0.8, 0.8))
	_box(room, Vector3(0, -0.5, 0), Vector3(9, 1, 9), white) # Base under the floor.
	_box(room, Vector3(0, 1.5, -4.25), Vector3(9, 3, 0.5), white) # Back wall.
	_box(room, Vector3(0, 1.5, 4.25), Vector3(9, 3, 0.5), white) # Front wall.
	_box(room, Vector3(-4.25, 1.5, 0), Vector3(0.5, 3, 8), white) # Left wall.
	_box(room, Vector3(4.25, 1.5, 0), Vector3(0.5, 3, 8), white) # Right wall.
	# The roof around a 2 x 2 m opening at its center.
	_box(room, Vector3(0, 3.15, -2.75), Vector3(9, 0.3, 3.5), white)
	_box(room, Vector3(0, 3.15, 2.75), Vector3(9, 0.3, 3.5), white)
	_box(room, Vector3(-2.75, 3.15, 0), Vector3(3.5, 0.3, 2), white)
	_box(room, Vector3(2.75, 3.15, 0), Vector3(3.5, 0.3, 2), white)

	# Checker floor: 16 x 16 tiles over 8 m.
	var checker := Image.create(256, 256, false, Image.FORMAT_RGB8)
	for y in 256:
		for x in 256:
			var on := ((x / 16) + (y / 16)) % 2 == 0
			checker.set_pixel(x, y, Color(0.95, 0.45, 0.08) if on else Color(0.9, 0.9, 0.9))
	checker.generate_mipmaps()
	var floor_mat := _mat(Color.WHITE)
	floor_mat.albedo_texture = ImageTexture.create_from_image(checker)
	var floor_mesh := PlaneMesh.new()
	floor_mesh.size = Vector2(8, 8)
	var floor_mi := MeshInstance3D.new()
	floor_mi.mesh = floor_mesh
	floor_mi.material_override = floor_mat
	floor_mi.position = Vector3(0, 0.001, 0)
	room.add_child(floor_mi)

	# Striped poster on the back wall, 6 x 2.4 m, 8 vertical stripes.
	var stripes := Image.create(128, 64, false, Image.FORMAT_RGB8)
	for y in 64:
		for x in 128:
			stripes.set_pixel(x, y, Color(0.1, 0.25, 0.85) if (x / 16) % 2 == 0 else Color(0.95, 0.8, 0.1))
	stripes.generate_mipmaps()
	var poster_mat := _mat(Color.WHITE)
	poster_mat.albedo_texture = ImageTexture.create_from_image(stripes)
	var poster_mesh := QuadMesh.new()
	poster_mesh.size = Vector2(6, 2.4)
	var poster := MeshInstance3D.new()
	poster.mesh = poster_mesh
	poster.material_override = poster_mat
	poster.position = Vector3(0, 1.5, -3.99)
	room.add_child(poster)

	# Leaf canopy 0.3 m above the opening, both faces.
	var canopy_mesh := PlaneMesh.new()
	canopy_mesh.size = Vector2(4, 4)
	var canopy := MeshInstance3D.new()
	canopy.mesh = canopy_mesh
	canopy.material_override = _leaf_material()
	canopy.position = Vector3(0, 3.6, 0)
	room.add_child(canopy)


# Green disks (leaves) on a transparent texture, half covered: an
# alpha-scissor material seen from both faces.
func _leaf_material() -> StandardMaterial3D:
	var leaves := Image.create(256, 256, false, Image.FORMAT_RGBA8)
	leaves.fill(Color(0.2, 0.45, 0.1, 0.0))
	var rng := RandomNumberGenerator.new()
	rng.seed = 7
	for i in 90:
		var c := Vector2(rng.randf() * 256.0, rng.randf() * 256.0)
		var r := rng.randf_range(10.0, 22.0)
		for y in range(int(c.y - r), int(c.y + r) + 1):
			for x in range(int(c.x - r), int(c.x + r) + 1):
				if Vector2(x, y).distance_to(c) <= r:
					leaves.set_pixel(posmod(x, 256), posmod(y, 256), Color(0.2, 0.45, 0.1, 1.0))
	leaves.generate_mipmaps()
	var leaf_mat := _mat(Color.WHITE)
	leaf_mat.albedo_texture = ImageTexture.create_from_image(leaves)
	leaf_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_SCISSOR
	leaf_mat.alpha_scissor_threshold = 0.5
	leaf_mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	return leaf_mat


# Foliage: 400 trees on a 100 x 100 m ground in the sun, each a trunk and
# six crossed leaf cards (alpha scissor, 3 x 3 m) in two layers: 2,400 leaf
# surfaces as separate instances (foliage policy, cache memory).
func _build_forest(o: Vector3) -> void:
	var forest := Node3D.new()
	forest.name = "Forest"
	forest.position = o
	add_child(forest)
	_box(forest, Vector3(0, -0.5, 0), Vector3(100, 1, 100), _mat(Color(0.45, 0.4, 0.3)))
	var bark := _mat(Color(0.35, 0.25, 0.15))
	var leaf_mat := _leaf_material()
	var card := QuadMesh.new()
	card.size = Vector2(3, 3)
	var rng := RandomNumberGenerator.new()
	rng.seed = 99
	for i in int(args.get("trees", "400")):
		var p := Vector3(rng.randf_range(-48, 48), 0, rng.randf_range(-48, 48))
		var h := rng.randf_range(3.0, 5.0)
		_box(forest, p + Vector3(0, h * 0.5, 0), Vector3(0.3, h, 0.3), bark)
		var turn := rng.randf() * PI
		for layer in 2:
			for k in 3:
				var leaf := MeshInstance3D.new()
				leaf.mesh = card
				leaf.material_override = leaf_mat
				leaf.position = p + Vector3(0, h + layer * 1.4, 0)
				leaf.rotation = Vector3(0, turn + k * PI / 3.0 + layer * 0.5, 0)
				forest.add_child(leaf)


# A grid texture like a prototype level's: light tiles, dark lines.
func _grid_material(p_albedo: Color) -> StandardMaterial3D:
	if args.has("plain"):
		# --plain: no texture (the path tracer doesn't use triplanar UVs).
		return _mat(p_albedo)
	var image := Image.create(64, 64, false, Image.FORMAT_RGB8)
	image.fill(p_albedo)
	var line := p_albedo * 0.45
	for i in 64:
		for k in [0, 1, 32]:
			image.set_pixel(i, k, line)
			image.set_pixel(k, i, line)
	image.generate_mipmaps()
	var m := _mat(Color.WHITE)
	m.albedo_texture = ImageTexture.create_from_image(image)
	m.uv1_triplanar = true
	m.uv1_scale = Vector3(0.5, 0.5, 0.5)
	return m


# Dark indirect light: a closed tunnel (walls, floor, roof and a back wall)
# 12 m long, 3 m wide and 2.6 m high, open at its far end (z = -6) onto a
# sunlit ground. Inside, every surface is lit only by light bouncing in
# through the opening. The camera looks from near the closed end toward it.
func _build_tunnel(o: Vector3) -> void:
	var tunnel := Node3D.new()
	tunnel.name = "Tunnel"
	tunnel.position = o
	add_child(tunnel)
	var grid := _grid_material(Color(0.8, 0.8, 0.8))
	var t := 0.4
	_box(tunnel, Vector3(0, -0.5, -10), Vector3(40, 1, 50), _grid_material(Color(0.7, 0.7, 0.72))) # Ground.
	_box(tunnel, Vector3(0, 2.6 + t * 0.5, 0), Vector3(3 + 2 * t, t, 12), grid) # Roof.
	# --overlap: the walls reach into the roof instead of just touching it.
	var wall_h := 2.6 + (t if args.has("overlap") else 0.0)
	_box(tunnel, Vector3(-1.5 - t * 0.5, wall_h * 0.5, 0), Vector3(t, wall_h, 12), grid) # Left wall.
	_box(tunnel, Vector3(1.5 + t * 0.5, wall_h * 0.5, 0), Vector3(t, wall_h, 12), grid) # Right wall.
	_box(tunnel, Vector3(0, 1.3 + t * 0.5, 6 + t * 0.5), Vector3(3 + 2 * t, 2.6 + t, t), grid) # Closed end.


# Reflections (see REFLECTIONS.md): a showroom, 12 x 10 m and 4 m high, with
# a skylight. A glossy dark floor and a water pool (normal-mapped ripples)
# reflect through PlanarReflector3D nodes, a mirror on the back wall through
# a vertical one; metal spheres and a chrome pillar use a box-projected
# ReflectionProbe. An omni light and a colored ball move through the room.
# --probe_mode=once|always (default once), --mirror=0 and --pool=0 leave
# those reflectors out.
func _build_reflect(o: Vector3) -> void:
	var room := Node3D.new()
	room.name = "Reflect"
	room.position = o
	add_child(room)
	var white := _mat(Color(0.8, 0.8, 0.78))
	var t := 0.3
	var hgt := 4.0
	_box(room, Vector3(0, -0.5, 0), Vector3(40, 1, 40), _mat(Color(0.4, 0.42, 0.36))) # Ground outside.
	# Floor: dark polished stone.
	var floor_mat := _mat(Color(0.08, 0.08, 0.09), 0.08)
	_box(room, Vector3(0, 0.0, 0), Vector3(12, 0.02, 10), floor_mat)
	# Walls: white, a red and a blue one; the front (+z) is open toward the camera side.
	_box(room, Vector3(0, hgt * 0.5, -5 - t * 0.5), Vector3(12 + 2 * t, hgt, t), white) # Back.
	_box(room, Vector3(-6 - t * 0.5, hgt * 0.5, 0), Vector3(t, hgt, 10), _mat(Color(0.75, 0.12, 0.1))) # Left.
	_box(room, Vector3(6 + t * 0.5, hgt * 0.5, 0), Vector3(t, hgt, 10), _mat(Color(0.12, 0.25, 0.75))) # Right.
	_box(room, Vector3(0, hgt * 0.5, 5 + t * 0.5), Vector3(12 + 2 * t, hgt, t), white) # Front (behind the camera).
	# Ceiling with a 3 x 3 m skylight over the center-left.
	_box(room, Vector3(-4.5, hgt + t * 0.5, 0), Vector3(3 + 2 * t, t, 10 + 2 * t), white)
	_box(room, Vector3(2.5, hgt + t * 0.5, 0), Vector3(7 + 2 * t, t, 10 + 2 * t), white)
	_box(room, Vector3(-1.5, hgt + t * 0.5, -3.25), Vector3(3, t, 3.5 + t), white)
	_box(room, Vector3(-1.5, hgt + t * 0.5, 3.25), Vector3(3, t, 3.5 + t), white)

	# Objects to reflect.
	_box(room, Vector3(-4.0, 0.5, -3.0), Vector3(1.0, 1.0, 1.0), _mat(Color(0.9, 0.7, 0.1)))
	_box(room, Vector3(4.2, 0.75, -3.5), Vector3(0.8, 1.5, 0.8), _mat(Color(0.1, 0.7, 0.3)))
	_sphere(room, Vector3(-1.5, 0.5, -1.0), 0.5, _mat(Color(0.95, 0.95, 0.95), 0.05, 1.0)) # Chrome.
	_sphere(room, Vector3(0.0, 0.5, -1.5), 0.5, _mat(Color(1.0, 0.75, 0.35), 0.3, 1.0)) # Rough gold.
	_sphere(room, Vector3(1.5, 0.5, -1.0), 0.5, _mat(Color(0.9, 0.9, 0.9), 0.6, 1.0)) # Brushed metal.
	var pillar := MeshInstance3D.new()
	var cylinder := CylinderMesh.new()
	cylinder.top_radius = 0.25
	cylinder.bottom_radius = 0.25
	cylinder.height = hgt
	pillar.mesh = cylinder
	pillar.material_override = _mat(Color(0.9, 0.9, 0.9), 0.1, 1.0)
	pillar.position = Vector3(3.0, hgt * 0.5, 0.5)
	room.add_child(pillar)

	# A colored ball circling the room and a moving warm light.
	var ball := _sphere(room, Vector3.ZERO, 0.35, _emissive(Color(1.0, 0.3, 0.6), 2.0))
	var light := OmniLight3D.new()
	light.light_color = Color(1.0, 0.8, 0.6)
	light.light_energy = 3.0
	light.omni_range = 9.0
	light.shadow_enabled = true
	room.add_child(light)
	var place := func(time_s: float) -> void:
		ball.position = Vector3(sin(time_s * 0.6) * 3.5, 1.2 + 0.4 * sin(time_s * 1.3), cos(time_s * 0.6) * 2.5 - 0.5)
		light.position = Vector3(-3.0 + 2.0 * sin(time_s * 0.35), 2.8, 1.0 + 1.5 * cos(time_s * 0.35))
	place.call(0.0)
	animated.append(place)

	# --manual_refl=0: no PlanarReflector3D or ReflectionProbe nodes; with
	# --volume, the DDGIVolume's automatic reflections take over.
	var manual: bool = args.get("manual_refl", "1") == "1"
	# Mirror on the back wall: a chrome panel, 4 x 2.4 m, 2 cm in front of it.
	if args.get("mirror", "1") == "1":
		_box(room, Vector3(0.0, 1.8, -5 + 0.01), Vector3(4.0, 2.4, 0.02), _mat(Color(0.95, 0.95, 0.95), 0.0, 1.0))
		var mirror := PlanarReflector3D.new()
		mirror.name = "MirrorReflector"
		mirror.size = Vector2(4.0, 2.4)
		mirror.position = Vector3(0.0, 1.8, -5 + 0.02)
		mirror.rotation_degrees = Vector3(90, 0, 0) # Normal (+Y) toward +z, into the room.
		if manual:
			room.add_child(mirror)
		else:
			mirror.free()

	# Floor reflector, covering the floor.
	var floor_reflector := PlanarReflector3D.new()
	floor_reflector.name = "FloorReflector"
	floor_reflector.size = Vector2(12, 10)
	floor_reflector.position = Vector3(0, 0.01, 0)
	if manual:
		room.add_child(floor_reflector)
	else:
		floor_reflector.free()

	# Water pool in the front right: transparent water with moving ripples over a dark basin.
	if args.get("pool", "1") == "1":
		_box(room, Vector3(3.0, 0.02, 2.75), Vector3(4.0, 0.02, 3.0), _mat(Color(0.05, 0.12, 0.12), 0.9))
		var water := MeshInstance3D.new()
		var plane := PlaneMesh.new()
		plane.size = Vector2(4.0, 3.0)
		water.mesh = plane
		var water_mat := StandardMaterial3D.new()
		water_mat.albedo_color = Color(0.1, 0.25, 0.3, 0.35)
		water_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		water_mat.roughness = 0.02
		water_mat.metallic_specular = 0.5
		var noise := FastNoiseLite.new()
		noise.frequency = 0.03
		var normal_tex := NoiseTexture2D.new()
		normal_tex.noise = noise
		normal_tex.seamless = true
		normal_tex.as_normal_map = true
		normal_tex.bump_strength = 4.0
		water_mat.normal_enabled = true
		water_mat.normal_texture = normal_tex
		water_mat.normal_scale = 0.4
		water_mat.uv1_scale = Vector3(2, 2, 2)
		water.material_override = water_mat
		water.position = Vector3(3.0, 0.15, 2.75)
		room.add_child(water)
		animated.append(func(time_s: float) -> void:
			water_mat.uv1_offset = Vector3(time_s * 0.03, time_s * 0.02, 0))
		var pool := PlanarReflector3D.new()
		pool.name = "PoolReflector"
		pool.size = Vector2(4.0, 3.0)
		pool.position = Vector3(3.0, 0.15, 2.75)
		pool.normal_distortion = 0.4
		if manual:
			room.add_child(pool)
		else:
			pool.free()

	# Box-projected reflection probe for the metal and the floor outside the
	# reflectors' screen content.
	var probe := ReflectionProbe.new()
	probe.name = "RoomProbe"
	probe.size = Vector3(12, hgt, 10)
	probe.position = Vector3(0, hgt * 0.5, 0)
	probe.origin_offset = Vector3(0, -0.4, 0)
	probe.box_projection = true
	probe.max_distance = 20.0 # The walls are at the box faces: render past them.
	probe.blend_distance = 0.0 # Full weight up to the faces (the floor and the mirror are on them).
	probe.interior = false
	probe.enable_shadows = true
	probe.update_mode = ReflectionProbe.UPDATE_ALWAYS if args.get("probe_mode", "once") == "always" else ReflectionProbe.UPDATE_ONCE
	if manual:
		room.add_child(probe)
	# --extra_probes=N: N more small probes along the walls (atlas growth, update
	# budget and priority with many probes).
	for i in int(args.get("extra_probes", "0")):
		var extra := ReflectionProbe.new()
		extra.name = "ExtraProbe%d" % i
		extra.size = Vector3(1.5, 2.0, 1.5)
		extra.position = Vector3(-5.0 + 10.0 * float(i % 8) / 7.0, 1.0, -4.0 + 8.0 * float(i / 8) / maxf(1.0, float((int(args["extra_probes"]) - 1) / 8)))
		extra.update_mode = probe.update_mode
		extra.intensity = 0.5
		room.add_child(extra)
	if not manual:
		probe.free()
