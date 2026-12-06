extends Node3D
## Measured lighting tests. Every view prints `METRIC <name> <value>` lines and
## quits by itself. Values are read from the linear HDR viewport (hdr_2d on,
## linear tonemapper, exposure 1, no auto exposure), so they are radiance in the
## scene's own units. See docs/rendering/VALIDATION.md for what each view proves.
##
## User arguments (after `--`):
##   --view=furnace|sphere_light|terminator|materials|perf
##   --frames=N        frames to render before measuring (default 30)
##   --out=path        save the measured frame (.exr keeps linear values, .png is tonemapped view)
##   furnace:          --sky=1.0 (uniform sky radiance)
##   sphere_light:     --size=0.0 --height=2.0 --floor=diffuse|metal|dielectric --rough=0.3
##   terminator:       --size=0.0
##   materials:        --tonemap=agx (names as for tonemap), --exposure=1.0; meant for screenshots
##   tonemap:          --tonemap=linear|reinhard|filmic|aces|agx|aces_reference|piecewise
##                     piecewise also takes --toe_strength --toe_length --shoulder_strength
##                     --shoulder_length --shoulder_angle (tools/piecewise_check.py checks it).
##                     256 known scene-linear colors through the tonemapper; prints
##                     `PATCH i in_r in_g in_b out_r out_g out_b` (output display-linear).
##                     --perf=1 instead alternates the tonemappers in one process and
##                     prints their GPU frame times (--rounds, --block as for perf;
##                     use a large --resolution so the tonemap pass dominates).
##   exposure:         --metering=histogram|average --lum=1.0 (background radiance)
##                     --spot=0.0 (screen fraction of a bright square) --spot_gain=1000
##                     --step_to=L --step_frame=60 (background radiance after that frame)
##                     --low=10 --high=90 --speed=0.5 --darker_speed=0.5
##                     Auto exposure on, linear tonemapper; prints `EXPO frame adapted`
##                     every frame, where adapted = lum * scale / background pixel.
##                     Use --fixed-fps to fix the time step. --perf=1 times auto
##                     exposure off / average / histogram in rotating blocks.
##   specocc:          --rough=0.3. Metal quads at N.V 0.2..1 (columns) with material
##                     AO 0.2..1 (rows) under a uniform sky; prints
##                     `SO nv ao ratio`, the quad's value over the AO = 1 quad's.
##                     Compare with tools/specocc_check.py.
##   atmosphere:       --sun_elev=20 --sun_az=0 (degrees; azimuth from north, -Z, toward
##                     east, +X) --sun_energy=1 --sun_size=0.5 --height=2 (camera, m)
##                     --fov=1 (degrees). Black sky shader seen through the atmosphere.
##                     Prints `SKY elev az r g b` for a set of view directions, `SUN r g b`
##                     at the sun's center, and `AP dist_m black_rgb white_rgb` for an
##                     unshaded black and white quad at each --ap_dists (m, comma list).
##                     Compare with tools/atmosphere_check.py. --shot=elev,az --out=path
##                     saves one picture instead (with --fov, --scenery=1 for ground and
##                     pillars out to 20 km along +Z). --perf=1 instead times
##                     the frame with the atmosphere off and on (--rounds, --block).
##   contact:          --light=omni|spot|area|directional|multi --length=2 (0..2, as
##                     contact_shadow/shadow_length) --light_size=0 --floor_subdiv=200 --range=6. Five thin pillars on a white floor.
##                     Renders the floor without and with the pillars, with the pillars
##                     casting shadow-map shadows only (the reference) and with contact
##                     shadows only, and with contact shadows disallowed on the lights;
##                     saves them as --out=prefix (default user://contact) + _bare,
##                     _lit, _ref, _cs, _cs_off .raw (uint32 w, h, RGBA float32). tools/contact_check.py prefix
##                     compares them. multi lights the scene with a red omni, a green
##                     spot and a blue directional light at once, one light per
##                     channel, to show each light reads its own contact shadow
##                     layer. --perf=1 instead times the frame with N
##                     shadowed omni lights (--lights=8, on a circle of --spread=0.25 m,
##                     --range=6; --light=directional for one directional light instead)
##                     with contact shadows off and on.
##   perf:             --lights=64 --size=0.25 --rounds=10 --block=60
##                     GPU time of the same scene with point lights and with lights of
##                     the given size, alternated within one process, plus an A/A pair.

var args := {}
var camera: Camera3D
var env: Environment


func _ready() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--"):
			var kv := a.substr(2).split("=", true, 1)
			args[kv[0]] = kv[1] if kv.size() > 1 else "1"
	_base_environment()
	match args.get("view", "furnace"):
		"furnace":
			_build_furnace()
		"sphere_light":
			_build_sphere_light()
		"terminator":
			_build_terminator()
		"materials":
			_build_materials()
		"perf":
			_build_perf()
		"tonemap":
			_build_tonemap()
		"exposure":
			_build_exposure()
		"specocc":
			_build_specocc()
		"atmosphere":
			_build_atmosphere()
		"contact":
			_build_contact()
		_:
			push_error("unknown view")
			get_tree().quit(1)
			return
	_run.call_deferred()


func _base_environment() -> void:
	env = Environment.new()
	env.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	env.tonemap_exposure = 1.0
	env.glow_enabled = false
	env.ssao_enabled = false
	env.ssil_enabled = false
	env.ssr_enabled = false
	env.sdfgi_enabled = false
	env.fog_enabled = false
	env.volumetric_fog_enabled = false
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	camera = Camera3D.new()
	add_child(camera)
	camera.current = true


func _uniform_sky(radiance: float) -> void:
	var sh := Shader.new()
	sh.code = "shader_type sky;\nuniform float radiance = 1.0;\nvoid sky() { COLOR = vec3(radiance); }\n"
	var mat := ShaderMaterial.new()
	mat.shader = sh
	mat.set_shader_parameter("radiance", radiance)
	var sky := Sky.new()
	sky.sky_material = mat
	sky.radiance_size = Sky.RADIANCE_SIZE_256
	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.ambient_light_sky_contribution = 1.0
	env.ambient_light_energy = 1.0
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY


func _black_world() -> void:
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0, 0, 0)
	env.ambient_light_energy = 0.0
	env.reflected_light_source = Environment.REFLECTION_SOURCE_DISABLED


func _sphere(pos: Vector3, radius: float, mat: Material) -> MeshInstance3D:
	var m := SphereMesh.new()
	m.radius = radius
	m.height = radius * 2.0
	m.radial_segments = 128
	m.rings = 64
	var mi := MeshInstance3D.new()
	mi.mesh = m
	mi.material_override = mat
	mi.position = pos
	add_child(mi)
	return mi


func _mat(albedo: Color, metallic: float, roughness: float, specular := 0.5, lambert := false) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = albedo
	m.metallic = metallic
	m.roughness = roughness
	m.metallic_specular = specular
	if lambert:
		m.diffuse_mode = BaseMaterial3D.DIFFUSE_LAMBERT
	return m


# --- furnace -----------------------------------------------------------------
# Spheres under a uniform sky of radiance S. A white, lossless surface reflects
# at most S in every direction; more than S means the material creates energy.
const FURNACE_ROUGH := [0.0, 0.25, 0.5, 0.75, 1.0]
var furnace_spheres := []  # [name, world_pos, radius]


func _build_furnace() -> void:
	_uniform_sky(float(args.get("sky", "1.0")))
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.size = 7.5  # height in world units; 4:3 window -> 10 wide
	camera.position = Vector3(0, 0, 10)
	for i in FURNACE_ROUGH.size():
		var r: float = FURNACE_ROUGH[i]
		var x := -4.0 + 2.0 * i
		var pd := Vector3(x, 1.2, 0)
		var pm := Vector3(x, -1.2, 0)
		_sphere(pd, 0.8, _mat(Color(1, 1, 1), 0.0, r))
		_sphere(pm, 0.8, _mat(Color(1, 1, 1), 1.0, r))
		furnace_spheres.append(["diel_r%.2f" % r, pd, 0.8])
		furnace_spheres.append(["metal_r%.2f" % r, pm, 0.8])
	# Lambert, no specular: the diffuse alone must integrate to S.
	var pl := Vector3(0, 3.0, 0)
	_sphere(pl, 0.5, _mat(Color(1, 1, 1), 0.0, 1.0, 0.0, true))
	furnace_spheres.append(["lambert_nospec", pl, 0.5])


func _measure_furnace(img: Image) -> void:
	var w := img.get_width()
	var h := img.get_height()
	var px_per_unit := h / camera.size
	_metric("background", _lum(img.get_pixel(5, 5)))
	for s in furnace_spheres:
		var c: Vector3 = s[1]
		var cx := w * 0.5 + c.x * px_per_unit
		var cy := h * 0.5 - c.y * px_per_unit
		var rp: float = s[2] * px_per_unit
		var sums := [0.0, 0.0, 0.0]
		var counts := [0, 0, 0]
		var mx := 0.0
		for y in range(int(cy - rp), int(cy + rp) + 1):
			for x in range(int(cx - rp), int(cx + rp) + 1):
				var d := Vector2(x + 0.5 - cx, y + 0.5 - cy).length() / rp
				if d > 0.97:
					continue
				var v := _lum(img.get_pixel(x, y))
				mx = maxf(mx, v)
				sums[0] += v
				counts[0] += 1
				if d < 0.3:
					sums[1] += v
					counts[1] += 1
				elif d > 0.85:
					sums[2] += v
					counts[2] += 1
		_metric(s[0] + "_mean", sums[0] / maxi(counts[0], 1))
		_metric(s[0] + "_center", sums[1] / maxi(counts[1], 1))
		_metric(s[0] + "_rim", sums[2] / maxi(counts[2], 1))
		_metric(s[0] + "_max", mx)


# --- sphere light --------------------------------------------------------------
# One omni light of radius `size` above an infinite floor, nothing else in the
# world. A sphere light emits the same power as a point light of equal energy:
# the irradiance straight below must not change with size (the sphere is fully
# above the horizon there), and the reflected specular energy must stay about
# the same while its peak spreads out.
var light_point := Vector3.ZERO


func _build_sphere_light() -> void:
	_black_world()
	var height := float(args.get("height", "2.0"))
	var floor_kind: String = args.get("floor", "diffuse")
	var rough := float(args.get("rough", "0.3"))
	var plane := PlaneMesh.new()
	plane.size = Vector2(200, 200)
	var fl := MeshInstance3D.new()
	fl.mesh = plane
	match floor_kind:
		"diffuse":
			fl.material_override = _mat(Color(1, 1, 1), 0.0, 1.0, 0.0, true)
		"metal":
			fl.material_override = _mat(Color(1, 1, 1), 1.0, rough)
		"dielectric":
			fl.material_override = _mat(Color(0.18, 0.18, 0.18), 0.0, rough)
	add_child(fl)
	var omni := OmniLight3D.new()
	omni.position = Vector3(0, height, 0)
	omni.omni_range = 4096.0
	omni.omni_attenuation = 2.0  # inverse square
	omni.light_energy = 1.0
	omni.light_size = float(args.get("size", "0.0"))
	omni.shadow_enabled = false
	add_child(omni)
	camera.fov = 60.0
	camera.position = Vector3(0, height, 2.0 * height)
	camera.look_at(Vector3(0, 0, 0))
	light_point = Vector3(0, 0, 0)


func _measure_whole(img: Image) -> void:
	var w := img.get_width()
	var h := img.get_height()
	var total := 0.0
	var mx := 0.0
	for y in h:
		for x in w:
			var v := _lum(img.get_pixel(x, y))
			total += v
			mx = maxf(mx, v)
	_metric("image_mean", total / float(w * h))
	_metric("image_max", mx)
	var p := camera.unproject_position(light_point)
	_metric("below_light", _lum(img.get_pixel(int(p.x), int(p.y))))


# --- terminator ------------------------------------------------------------------
# A white Lambert sphere lit from the side by one omni light. Prints radiance
# along the equator, from the lit pole to the far side, so the light that wraps
# past the geometric terminator can be compared with the analytic sphere-light
# irradiance (docs/rendering/VALIDATION.md).
func _build_terminator() -> void:
	_black_world()
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.size = 3.0
	camera.position = Vector3(0, 0, 10)
	_sphere(Vector3.ZERO, 1.0, _mat(Color(1, 1, 1), 0.0, 1.0, 0.0, true))
	var omni := OmniLight3D.new()
	omni.position = Vector3(-3.0, 0, 0)
	omni.omni_range = 4096.0
	omni.omni_attenuation = 2.0
	omni.light_size = float(args.get("size", "0.0"))
	omni.shadow_enabled = false
	add_child(omni)


func _measure_terminator(img: Image) -> void:
	var w := img.get_width()
	var h := img.get_height()
	var px_per_unit := h / camera.size
	# Sample the equator at angles measured from the direction to the light.
	for deg in [0, 30, 60, 80, 90, 100, 110, 120, 135]:
		var a := deg_to_rad(float(deg))
		var x := -cos(a) * 0.999
		var y := 0.0
		# Front hemisphere point on the equator plane z>0 only exists for |x|<=1.
		var cx := w * 0.5 + x * px_per_unit
		var cy := h * 0.5 - y * px_per_unit
		_metric("theta_%03d" % deg, _lum(img.get_pixel(int(cx), int(cy))))


# --- materials -------------------------------------------------------------------
func _build_materials() -> void:
	env.tonemap_mode = TONEMAPPERS[args.get("tonemap", "agx")]
	env.tonemap_exposure = float(args.get("exposure", "1.0"))
	var sky := Sky.new()
	var psm := ProceduralSkyMaterial.new()
	sky.sky_material = psm
	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-35, -40, 0)
	sun.shadow_enabled = true
	sun.light_angular_distance = 0.5
	add_child(sun)
	var plane := PlaneMesh.new()
	plane.size = Vector2(40, 40)
	var fl := MeshInstance3D.new()
	fl.mesh = plane
	fl.material_override = _mat(Color(0.18, 0.18, 0.18), 0.0, 0.8)
	fl.position.y = -0.5
	add_child(fl)
	var gold := Color(1.0, 0.766, 0.336)
	var colors := [Color(0.8, 0.1, 0.1), Color(0.1, 0.6, 0.15), Color(0.1, 0.2, 0.8), Color(0.9, 0.8, 0.1), Color(0.05, 0.05, 0.05)]
	for i in 5:
		var r := i / 4.0
		_sphere(Vector3(-4 + 2 * i, 0, -2), 0.5, _mat(Color(0.8, 0.8, 0.8), 0.0, r))
		_sphere(Vector3(-4 + 2 * i, 0, 0), 0.5, _mat(gold, 1.0, r))
		_sphere(Vector3(-4 + 2 * i, 0, 2), 0.5, _mat(colors[i], 0.0, 0.4))
	# Back row: material features with their own light paths (clearcoat, anisotropy,
	# toon, Lambert wrap, rim), so every shader variant the light code has is compiled and seen.
	var cc := _mat(Color(0.5, 0.02, 0.02), 0.0, 0.6)
	cc.clearcoat_enabled = true
	cc.clearcoat = 1.0
	cc.clearcoat_roughness = 0.1
	var aniso := _mat(Color(0.9, 0.9, 0.9), 1.0, 0.4)
	aniso.anisotropy_enabled = true
	aniso.anisotropy = 0.8
	var toon := _mat(Color(0.2, 0.5, 0.9), 0.0, 0.4)
	toon.diffuse_mode = BaseMaterial3D.DIFFUSE_TOON
	toon.specular_mode = BaseMaterial3D.SPECULAR_TOON
	var wrap := _mat(Color(0.8, 0.8, 0.8), 0.0, 0.5)
	wrap.diffuse_mode = BaseMaterial3D.DIFFUSE_LAMBERT_WRAP
	var rim := _mat(Color(0.3, 0.3, 0.3), 0.0, 0.5)
	rim.rim_enabled = true
	rim.rim = 1.0
	var back := [cc, aniso, toon, wrap, rim]
	for i in 5:
		_sphere(Vector3(-4 + 2 * i, 0, -4), 0.5, back[i])
	camera.position = Vector3(0, 3.5, 8.5)
	camera.look_at(Vector3(0, -0.3, 0))
	var omni := OmniLight3D.new()
	omni.position = Vector3(3, 1.2, 3.2)
	omni.light_color = Color(1.0, 0.6, 0.3)
	omni.light_energy = 2.0
	omni.light_size = 0.25
	omni.omni_range = 6.0
	add_child(omni)


# --- perf --------------------------------------------------------------------------
var perf_lights: Array[OmniLight3D] = []


func _build_perf() -> void:
	_black_world()
	var plane := PlaneMesh.new()
	plane.size = Vector2(20, 20)
	var fl := MeshInstance3D.new()
	fl.mesh = plane
	fl.material_override = _mat(Color(0.5, 0.5, 0.5), 0.0, 0.5)
	add_child(fl)
	for x in 8:
		for z in 8:
			var m := _mat(Color(0.8, 0.6, 0.4), float((x + z) % 2), 0.2 + 0.1 * (x % 4))
			_sphere(Vector3(-7 + 2 * x, 0.5, -7 + 2 * z), 0.5, m)
	var n := int(args.get("lights", "64"))
	var side := int(ceil(sqrt(float(n))))
	for i in n:
		var o := OmniLight3D.new()
		o.position = Vector3(-8 + 16.0 * (i % side + 0.5) / side, 1.5, -8 + 16.0 * (i / side + 0.5) / side)
		o.omni_range = 5.0
		o.light_energy = 1.0
		o.shadow_enabled = false
		add_child(o)
		perf_lights.append(o)
	camera.fov = 60.0
	camera.position = Vector3(0, 13, 9)
	camera.look_at(Vector3(0, 0, 0))


func _run_perf() -> void:
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	var vp := get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(vp, true)
	var size := float(args.get("size", "0.25"))
	var rounds := int(args.get("rounds", "10"))
	var block := int(args.get("block", "60"))
	var states := ["point", "sized", "point_again"]
	var medians := {"point": [], "sized": [], "point_again": []}
	for i in 60:  # warm up: pipelines, clusters, clocks
		await RenderingServer.frame_post_draw
	for r in rounds:
		for k in 3:
			var state: String = states[(r + k) % 3]  # rotate the order every round
			for l in perf_lights:
				l.light_size = size if state == "sized" else 0.0
			var t := []
			for f in block:
				await RenderingServer.frame_post_draw
				if f >= 10:  # skip the frames still in flight from the previous state
					t.append(RenderingServer.viewport_get_measured_render_time_gpu(vp))
			t.sort()
			medians[state].append(t[t.size() / 2])
	for state in states:
		var m: Array = medians[state]
		m.sort()
		_metric("gpu_ms_" + state, m[m.size() / 2])
		_metric("gpu_ms_" + state + "_spread", m[m.size() - 1] - m[0])



func _run_tonemap_perf() -> void:
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	var vp := get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(vp, true)
	var rounds := int(args.get("rounds", "10"))
	var block := int(args.get("block", "60"))
	# "aces_again" is an A/A pair: its difference to "aces" is the noise floor.
	var states := ["linear", "aces", "agx", "aces_reference", "piecewise", "aces_again"]
	var modes := TONEMAPPERS.duplicate()
	modes["aces_again"] = Environment.TONE_MAPPER_ACES
	var medians := {}
	for st in states:
		medians[st] = []
	for i in 60:
		await RenderingServer.frame_post_draw
	_metric("render_megapixels", get_viewport().get_visible_rect().size.x * get_viewport().get_visible_rect().size.y / 1e6)
	for r in rounds:
		for k in states.size():
			var state: String = states[(r + k) % states.size()]
			env.tonemap_mode = modes[state]
			var t := []
			for f in block:
				await RenderingServer.frame_post_draw
				if f >= 10:
					t.append(RenderingServer.viewport_get_measured_render_time_gpu(vp))
			t.sort()
			medians[state].append(t[t.size() / 2])
	for state in states:
		var m: Array = medians[state]
		m.sort()
		_metric("gpu_ms_" + state, m[m.size() / 2])
		_metric("gpu_ms_" + state + "_spread", m[m.size() - 1] - m[0])


# Auto exposure cost: off, average and histogram metering, in rotating blocks.
func _run_exposure_perf() -> void:
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	var vp := get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(vp, true)
	var rounds := int(args.get("rounds", "10"))
	var block := int(args.get("block", "60"))
	var attr: CameraAttributes = camera.attributes
	# "histogram_again" is an A/A pair for the noise floor.
	var states := ["off", "average", "histogram", "histogram_again"]
	var medians := {}
	for st in states:
		medians[st] = []
	for i in 60:
		await RenderingServer.frame_post_draw
	_metric("render_megapixels", get_viewport().get_visible_rect().size.x * get_viewport().get_visible_rect().size.y / 1e6)
	for r in rounds:
		for k in states.size():
			var state: String = states[(r + k) % states.size()]
			attr.auto_exposure_enabled = state != "off"
			attr.set("auto_exposure_metering", 0 if state == "average" else 1)
			var t := []
			for f in block:
				await RenderingServer.frame_post_draw
				if f >= 10:
					t.append(RenderingServer.viewport_get_measured_render_time_gpu(vp))
			t.sort()
			medians[state].append(t[t.size() / 2])
	for state in states:
		var m: Array = medians[state]
		m.sort()
		_metric("gpu_ms_" + state, m[m.size() / 2])
		_metric("gpu_ms_" + state + "_spread", m[m.size() - 1] - m[0])


const SPECOCC_NV := [0.2, 0.4, 0.6, 0.8, 1.0]
const SPECOCC_AO := [0.2, 0.4, 0.6, 0.8, 1.0]
var specocc_cells := {}


func _build_specocc() -> void:
	_uniform_sky(1.0)
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.size = 7.5
	camera.position = Vector3(0, 0, 10)
	var sh := Shader.new()
	sh.code = "shader_type spatial;\nrender_mode cull_disabled;\nuniform float ao_value = 1.0;\nuniform float rough = 0.3;\nvoid fragment() { ALBEDO = vec3(1.0); METALLIC = 1.0; ROUGHNESS = rough; AO = ao_value; AO_LIGHT_AFFECT = 0.0; }\n"
	for i in SPECOCC_NV.size():
		var nv: float = SPECOCC_NV[i]
		for j in SPECOCC_AO.size():
			var mat := ShaderMaterial.new()
			mat.shader = sh
			mat.set_shader_parameter("ao_value", SPECOCC_AO[j])
			mat.set_shader_parameter("rough", float(args.get("rough", "0.3")))
			var quad := QuadMesh.new()
			quad.size = Vector2(1.6, 1.0 / nv)  # projected height 1 at every tilt
			var mi := MeshInstance3D.new()
			mi.mesh = quad
			mi.material_override = mat
			var pos := Vector3(-4.0 + 2.0 * i, -3.0 + 1.5 * j, 0)
			mi.position = pos
			mi.rotation.x = -acos(nv)  # normal tilts toward +y; N.V = nv for the ortho view
			add_child(mi)
			specocc_cells[Vector2i(i, j)] = pos


func _measure_specocc(img: Image) -> void:
	for i in SPECOCC_NV.size():
		var ref_px := camera.unproject_position(specocc_cells[Vector2i(i, SPECOCC_AO.size() - 1)])
		var ref := img.get_pixelv(Vector2i(ref_px)).r
		for j in SPECOCC_AO.size():
			var px := camera.unproject_position(specocc_cells[Vector2i(i, j)])
			var c := img.get_pixelv(Vector2i(px))
			# The shader's view vector points at the camera position even for an
			# orthogonal camera, so report the N.V the quad's centre really has.
			var t := acos(float(SPECOCC_NV[i]))
			var n := Vector3(0, sin(t), cos(t))
			var nv := n.dot((camera.position - specocc_cells[Vector2i(i, j)]).normalized())
			print("SO %.4f %.2f %.5f" % [nv, SPECOCC_AO[j], c.r / max(ref, 1e-9)])
		_metric("ref_nv%.1f" % SPECOCC_NV[i], ref)


var exposure_background: ShaderMaterial


func _unshaded_quad(size: Vector2, pos: Vector3, radiance: float) -> ShaderMaterial:
	var sh := Shader.new()
	sh.code = "shader_type spatial;\nrender_mode unshaded, fog_disabled, cull_disabled;\nuniform float radiance = 1.0;\nvoid fragment() { ALBEDO = vec3(radiance); }\n"
	var mat := ShaderMaterial.new()
	mat.shader = sh
	mat.set_shader_parameter("radiance", radiance)
	var quad := QuadMesh.new()
	quad.size = size
	var mi := MeshInstance3D.new()
	mi.mesh = quad
	mi.material_override = mat
	mi.position = pos
	add_child(mi)
	return mat


func _build_exposure() -> void:
	_black_world()
	var attr := CameraAttributesPractical.new()
	attr.auto_exposure_enabled = true
	attr.auto_exposure_scale = 1.0
	attr.auto_exposure_min_sensitivity = 0.1  # 1.25e-4 scene luminance at ISO 100
	attr.auto_exposure_max_sensitivity = 800000.0  # 1000
	attr.auto_exposure_speed = float(args.get("speed", "0.5"))
	# set() so the stock baseline binary, which lacks these, still runs (average only).
	attr.set("auto_exposure_metering", 0 if args.get("metering", "histogram") == "average" else 1)
	attr.set("auto_exposure_low_percent", float(args.get("low", "10")))
	attr.set("auto_exposure_high_percent", float(args.get("high", "90")))
	attr.set("auto_exposure_darker_speed", float(args.get("darker_speed", "0.5")))
	camera.attributes = attr
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.size = 7.5
	camera.position = Vector3(0, 0, 10)
	exposure_background = _unshaded_quad(Vector2(20, 15), Vector3.ZERO, float(args.get("lum", "1.0")))
	var spot := float(args.get("spot", "0.0"))
	if spot > 0.0:
		var k := sqrt(spot)
		_unshaded_quad(Vector2(10, 7.5) * k, Vector3(0, 0, 0.1), float(args.get("lum", "1.0")) * float(args.get("spot_gain", "1000")))


func _run_exposure() -> void:
	var lum := float(args.get("lum", "1.0"))
	var frames := int(args.get("frames", "240"))
	var step_frame := int(args.get("step_frame", "60"))
	var adapted := 0.0
	for f in frames:
		if args.has("step_to") and f == step_frame:
			lum = float(args["step_to"])
			exposure_background.set_shader_parameter("radiance", lum)
		await RenderingServer.frame_post_draw
		var img := get_viewport().get_texture().get_image()
		img.convert(Image.FORMAT_RGBAF)
		# A corner of the background, away from the spot.
		var c := img.get_pixel(img.get_width() / 10, img.get_height() / 10)
		adapted = lum / max(c.r, 1e-9)
		print("EXPO %d %s" % [f, String.num_scientific(adapted)])
	_metric("adapted", adapted)


# --- atmosphere --------------------------------------------------------------------
# Sky and aerial perspective of the physically based atmosphere, sampled with a
# narrow camera so each sample is one direction. Fork-only properties are set
# by name.
const ATMOSPHERE_ELEVATIONS := [-10.0, -2.0, 0.5, 2.0, 5.0, 10.0, 20.0, 45.0, 89.0]
const ATMOSPHERE_AZIMUTHS := [0.0, 90.0, 180.0]
var atmosphere_sun: DirectionalLight3D
var atmosphere_quad_material: StandardMaterial3D


func _direction(elev_deg: float, az_deg: float) -> Vector3:
	var e := deg_to_rad(elev_deg)
	var a := deg_to_rad(az_deg)
	return Vector3(cos(e) * sin(a), sin(e), -cos(e) * cos(a))


func _look(node: Node3D, dir: Vector3) -> void:
	var up := Vector3.UP if absf(dir.y) < 0.99 else Vector3.FORWARD
	node.basis = Basis.looking_at(dir, up)


func _build_atmosphere() -> void:
	_uniform_sky(0.0)
	env.set("atmosphere_enabled", true)
	atmosphere_sun = DirectionalLight3D.new()
	atmosphere_sun.light_energy = float(args.get("sun_energy", "1"))
	atmosphere_sun.light_angular_distance = float(args.get("sun_size", "0.5"))
	atmosphere_sun.shadow_enabled = false
	add_child(atmosphere_sun)
	# The light shines along its -Z: away from the direction toward it.
	_look(atmosphere_sun, -_direction(float(args.get("sun_elev", "20")), float(args.get("sun_az", "0"))))
	camera.fov = float(args.get("fov", "1"))
	camera.near = 0.05
	camera.far = 200000.0
	camera.position = Vector3(0, float(args.get("height", "2")), 0)
	atmosphere_quad_material = StandardMaterial3D.new()
	atmosphere_quad_material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	atmosphere_quad_material.cull_mode = BaseMaterial3D.CULL_DISABLED


func _atmosphere_scenery() -> void:
	# Ground and rows of pillars out to 20 km, for pictures and timing.
	var ground := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(60000, 60000)
	ground.mesh = plane
	ground.material_override = _mat(Color(0.3, 0.3, 0.3), 0.0, 0.8)
	add_child(ground)
	var box := BoxMesh.new()
	var mat := _mat(Color(0.7, 0.7, 0.7), 0.0, 0.6)
	for i in 12:
		var d := 50.0 * pow(1.8, i)
		for side in [-1.0, 1.0]:
			var mi := MeshInstance3D.new()
			mi.mesh = box
			mi.material_override = mat
			mi.scale = Vector3(d * 0.05, d * 0.15, d * 0.05)
			mi.position = Vector3(side * d * 0.25, d * 0.075, d)
			add_child(mi)


func _center(img: Image) -> Color:
	var c := Color(0, 0, 0)
	for y in 3:
		for x in 3:
			c += img.get_pixel(img.get_width() / 2 - 1 + x, img.get_height() / 2 - 1 + y)
	return c / 9.0


func _grab() -> Image:
	for i in 4:
		await RenderingServer.frame_post_draw
	var img := get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGBAF)
	return img


func _rgb(c: Color) -> String:
	return "%s %s %s" % [String.num_scientific(c.r), String.num_scientific(c.g), String.num_scientific(c.b)]


func _run_atmosphere() -> void:
	if args.has("shot"):
		# --shot=elev,az --out=path: one picture instead of the samples
		# (--scenery=1 adds ground and pillars along +Z).
		if args.has("scenery"):
			_atmosphere_scenery()
		var v: PackedStringArray = String(args["shot"]).split(",")
		_look(camera, _direction(float(v[0]), float(v[1])))
		var img := await _grab()
		var out: String = args.get("out", "atmosphere.exr")
		var err := img.save_exr(out) if out.ends_with(".exr") else _save_png(img, out)
		if err != OK:
			push_error("save failed: %s" % out)
		return
	for e: float in ATMOSPHERE_ELEVATIONS:
		for a: float in ATMOSPHERE_AZIMUTHS:
			_look(camera, _direction(e, a))
			print("SKY %s %s %s" % [e, a, _rgb(_center(await _grab()))])
	_look(camera, atmosphere_sun.basis.z)
	print("SUN %s" % _rgb(_center(await _grab())))
	# Unshaded quads straight ahead at the horizon, away from the sun.
	_look(camera, _direction(0.0, 180.0 + float(args.get("sun_az", "0"))))
	var quad := MeshInstance3D.new()
	var mesh := QuadMesh.new()
	quad.mesh = mesh
	quad.material_override = atmosphere_quad_material
	add_child(quad)
	for d_str: String in String(args.get("ap_dists", "100,1000,10000,50000")).split(","):
		var d := float(d_str)
		mesh.size = Vector2(d * 0.1, d * 0.1)
		quad.basis = camera.basis
		quad.position = camera.position - camera.basis.z * d
		atmosphere_quad_material.albedo_color = Color(0, 0, 0)
		var black := _center(await _grab())
		atmosphere_quad_material.albedo_color = Color(1, 1, 1)
		var white := _center(await _grab())
		print("AP %s %s %s" % [d, _rgb(black), _rgb(white)])


func _run_atmosphere_perf() -> void:
	# A view with sky, ground and distant geometry; the atmosphere toggled in blocks.
	_look(camera, _direction(5.0, 180.0))
	camera.fov = 75.0
	_atmosphere_scenery()
	var rounds := int(args.get("rounds", "10"))
	var block := int(args.get("block", "60"))
	var vp := get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(vp, true)
	var times := {false: [], true: []}
	for r in rounds:
		for on: bool in [false, true]:
			env.set("atmosphere_enabled", on)
			for i in 10:
				await RenderingServer.frame_post_draw
			var sum := 0.0
			for i in block:
				await RenderingServer.frame_post_draw
				sum += RenderingServer.viewport_get_measured_render_time_gpu(vp)
			times[on].append(sum / block)
	for on: bool in [false, true]:
		var t: Array = times[on]
		t.sort()
		print("PERF atmosphere=%s median_ms=%.4f min_ms=%.4f" % [on, t[t.size() / 2], t[0]])


# --- runner ------------------------------------------------------------------------
func _run() -> void:
	if args.get("view") == "contact":
		await _run_contact_perf() if args.has("perf") else await _run_contact()
		print("DONE")
		get_tree().quit()
		return
	if args.get("view") == "atmosphere":
		await _run_atmosphere_perf() if args.has("perf") else await _run_atmosphere()
		print("DONE")
		get_tree().quit()
		return
	if args.get("view") == "exposure":
		await _run_exposure_perf() if args.has("perf") else await _run_exposure()
		print("DONE")
		get_tree().quit()
		return
	if args.get("view") == "perf" or (args.get("view") == "tonemap" and args.has("perf")):
		await _run_perf() if args.get("view") == "perf" else await _run_tonemap_perf()
		print("DONE")
		get_tree().quit()
		return
	var frames := int(args.get("frames", "30"))
	for i in frames:
		await RenderingServer.frame_post_draw
	var img := get_viewport().get_texture().get_image()
	if img.is_compressed():
		img.decompress()
	img.convert(Image.FORMAT_RGBAF)
	match args.get("view", "furnace"):
		"specocc":
			_measure_specocc(img)
		"furnace":
			_measure_furnace(img)
		"sphere_light":
			_measure_whole(img)
		"terminator":
			_measure_terminator(img)
		"materials":
			pass
		"tonemap":
			_measure_tonemap(img)
	if args.has("out"):
		var out: String = args["out"]
		var err := img.save_exr(out) if out.ends_with(".exr") else _save_png(img, out)
		if err != OK:
			push_error("save failed: %s" % out)
	print("DONE")
	get_tree().quit()


const TONEMAP_GRID := Vector2i(16, 16)
const TONEMAPPERS := {"linear": Environment.TONE_MAPPER_LINEAR, "reinhard": Environment.TONE_MAPPER_REINHARDT,
	"filmic": Environment.TONE_MAPPER_FILMIC, "aces": Environment.TONE_MAPPER_ACES,
	# ACES Reference is fork-only: a literal, so the stock baseline binary still parses this script.
	"agx": Environment.TONE_MAPPER_AGX, "aces_reference": 5, "piecewise": 6}
const PIECEWISE_ARGS := ["toe_strength", "toe_length", "shoulder_strength", "shoulder_length", "shoulder_angle"]
var tonemap_colors: Array[Vector3] = []


func _build_tonemap() -> void:
	env.tonemap_mode = TONEMAPPERS[args.get("tonemap", "aces_reference")]
	# Piecewise curve settings, fork-only: set by name.
	for key: String in PIECEWISE_ARGS:
		if args.has(key):
			env.set("tonemap_" + key, float(args[key]))
	_black_world()
	# Neutral ramp 2^-12 .. 2^8 (64 steps), primaries and secondaries at five
	# levels (30), then log-uniform random colors 1e-4 .. 200 (fixed seed).
	for i in 64:
		var v := pow(2.0, -12.0 + 20.0 * i / 63.0)
		tonemap_colors.append(Vector3(v, v, v))
	var hues := [Vector3(1, 0, 0), Vector3(0, 1, 0), Vector3(0, 0, 1), Vector3(1, 1, 0), Vector3(0, 1, 1), Vector3(1, 0, 1)]
	for h: Vector3 in hues:
		for level in [0.01, 0.18, 1.0, 4.0, 32.0]:
			tonemap_colors.append(h * level)
	var rng := RandomNumberGenerator.new()
	rng.seed = 12345
	while tonemap_colors.size() < TONEMAP_GRID.x * TONEMAP_GRID.y:
		tonemap_colors.append(Vector3(exp(rng.randf_range(log(1e-4), log(200.0))),
				exp(rng.randf_range(log(1e-4), log(200.0))), exp(rng.randf_range(log(1e-4), log(200.0)))))
	var sh := Shader.new()
	sh.code = """shader_type spatial;
render_mode unshaded, fog_disabled, cull_disabled;
uniform sampler2D colors : filter_nearest, repeat_disable;
void fragment() {
	ivec2 cell = clamp(ivec2(UV * vec2(16.0)), ivec2(0), ivec2(15));
	ALBEDO = texelFetch(colors, cell, 0).rgb;
}
"""
	var mat := ShaderMaterial.new()
	mat.shader = sh
	# A float texture rather than a uniform array: the Compatibility renderer
	# does not pass a 256-entry vec3 array through intact.
	var data := Image.create_empty(TONEMAP_GRID.x, TONEMAP_GRID.y, false, Image.FORMAT_RGBF)
	for i in tonemap_colors.size():
		var v := tonemap_colors[i]
		data.set_pixel(i % TONEMAP_GRID.x, i / TONEMAP_GRID.x, Color(v.x, v.y, v.z))
	mat.set_shader_parameter("colors", ImageTexture.create_from_image(data))
	var quad := QuadMesh.new()
	quad.size = Vector2(10, 7.5)
	var mi := MeshInstance3D.new()
	mi.mesh = quad
	mi.material_override = mat
	add_child(mi)
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.size = 7.5
	camera.position = Vector3(0, 0, 10)


func _measure_tonemap(img: Image) -> void:
	var cw := img.get_width() / TONEMAP_GRID.x
	var ch := img.get_height() / TONEMAP_GRID.y
	for i in tonemap_colors.size():
		# The quad's UV origin is top left, as is the image's.
		var c := img.get_pixel((i % TONEMAP_GRID.x) * cw + cw / 2, (i / TONEMAP_GRID.x) * ch + ch / 2)
		var v := tonemap_colors[i]
		print("PATCH %d %s %s %s %s %s %s" % [i, String.num_scientific(v.x), String.num_scientific(v.y), String.num_scientific(v.z),
				String.num_scientific(c.r), String.num_scientific(c.g), String.num_scientific(c.b)])


func _save_png(img: Image, path: String) -> Error:
	var copy := img.duplicate()
	copy.convert(Image.FORMAT_RGBAH)  # linear_to_srgb() takes 8-bit or half float images only
	copy.linear_to_srgb()
	copy.convert(Image.FORMAT_RGB8)
	return copy.save_png(path)


func _lum(c: Color) -> float:
	return c.r * 0.2126 + c.g * 0.7152 + c.b * 0.0722


func _metric(name: String, value: float) -> void:
	print("METRIC %s %.5f" % [name, value])


# --- contact shadows -----------------------------------------------------------
# Thin pillars on a floor. The pillars' shadow-map shadow is the reference for
# where a contact shadow may fall; contact shadows reach only a short way from
# the pillar's foot, so precision is the measure and recall shows the reach.
var contact_pillars: Array[MeshInstance3D] = []
var contact_lights: Array[Light3D] = []  # One per channel in multi; else one.


func _contact_setting(enabled: bool) -> void:
	ProjectSettings.set_setting("rendering/lights_and_shadows/contact_shadow/enabled", enabled)


func _contact_light(type: String, color: Color) -> Light3D:
	var l: Light3D
	match type:
		"omni":
			var o := OmniLight3D.new()
			o.omni_range = float(args.get("range", "6"))
			o.omni_attenuation = 0.0
			o.position = Vector3(0, 0.9, 0)
			l = o
		"spot":
			var sp := SpotLight3D.new()
			sp.spot_range = float(args.get("range", "6"))
			sp.spot_angle = 70.0
			sp.spot_attenuation = 0.0
			sp.position = Vector3(0, 1.2, 0)
			sp.rotation = Vector3(-PI / 2.0, 0, 0)
			l = sp
		"area":
			var a := AreaLight3D.new()
			a.area_range = float(args.get("range", "6"))
			a.area_size = Vector2(0.1, 0.1)
			a.position = Vector3(0, 1.0, 0)
			a.rotation = Vector3(-PI / 2.0, 0, 0)
			l = a
		_:
			var d := DirectionalLight3D.new()
			d.directional_shadow_mode = DirectionalLight3D.SHADOW_ORTHOGONAL
			d.directional_shadow_max_distance = 8.0
			_look(d, -_direction(40.0, 30.0))
			l = d
	l.light_color = color
	l.shadow_enabled = true
	if not args.has("default_bias"):
		l.shadow_bias = 0.02
		l.shadow_normal_bias = 0.3
	l.shadow_contact_shadows_blur = 0.0
	# Contact shadows are hard (rays to the light's center), so the reference
	# is the hard shadow-map shadow.
	l.light_size = float(args.get("light_size", "0"))
	add_child(l)
	return l


func _build_contact() -> void:
	_black_world()
	_contact_setting(false)
	ProjectSettings.set_setting("rendering/lights_and_shadows/contact_shadow/shadow_length", int(args.get("length", "2")))
	get_viewport().positional_shadow_atlas_size = 8192
	var floor_mesh := PlaneMesh.new()
	floor_mesh.size = Vector2(20, 20)
	# Area lights render paraboloid shadow maps, which bend only vertices: a
	# coarse floor gets wrong depths there (see docs/rendering/CONTACT_SHADOWS.md).
	floor_mesh.subdivide_width = int(args.get("floor_subdiv", "200"))
	floor_mesh.subdivide_depth = int(args.get("floor_subdiv", "200"))
	var fl := MeshInstance3D.new()
	fl.mesh = floor_mesh
	fl.material_override = _mat(Color(0.8, 0.8, 0.8), 0.0, 1.0, 0.0, true)
	add_child(fl)
	var pillar := BoxMesh.new()
	pillar.size = Vector3(0.05, 0.4, 0.05)
	var pillar_mat := _mat(Color(0.8, 0.8, 0.8), 0.0, 1.0, 0.0, true)
	for i in 5:
		var a := TAU * (float(i) + 0.25) / 5.0
		var mi := MeshInstance3D.new()
		mi.mesh = pillar
		mi.material_override = pillar_mat
		mi.position = Vector3(0.6 * cos(a), 0.2, 0.6 * sin(a))
		add_child(mi)
		contact_pillars.append(mi)
	camera.position = Vector3(0, 2.0, 1.8)
	camera.look_at(Vector3(0, 0, 0.1))
	camera.fov = 50.0
	if args.has("perf"):
		_build_contact_perf()
		return
	var type: String = args.get("light", "omni")
	if type == "multi":
		var omni := _contact_light("omni", Color(1, 0, 0))
		omni.position = Vector3(-0.3, 0.9, 0.2)
		var spot := _contact_light("spot", Color(0, 1, 0))
		spot.position = Vector3(0.4, 1.2, -0.1)
		contact_lights = [omni, spot, _contact_light("directional", Color(0, 0, 1))]
	else:
		contact_lights = [_contact_light(type, Color(1, 1, 1))]


func _contact_state(pillars_visible: bool, cast: bool, contact: bool) -> Image:
	for p in contact_pillars:
		p.visible = pillars_visible
		p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if cast else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_contact_setting(contact)
	for i in 8:
		await RenderingServer.frame_post_draw
	return await _grab()


func _run_contact() -> void:
	# Analysis is in tools/contact_check.py: GDScript pixel loops are too slow.
	var out: String = args.get("out", "user://contact")
	_save_raw(await _contact_state(false, false, false), out + "_bare.raw")
	_save_raw(await _contact_state(true, false, false), out + "_lit.raw")
	_save_raw(await _contact_state(true, true, false), out + "_ref.raw")
	_save_raw(await _contact_state(true, false, true), out + "_cs.raw")
	for l in contact_lights:
		l.shadow_contact_shadows_allow = false
	_save_raw(await _contact_state(true, false, true), out + "_cs_off.raw")
	print("LIGHTS %d" % contact_lights.size())


# Width and height as uint32, then RGBA float32 rows, top row first.
func _save_raw(img: Image, path: String) -> void:
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_32(img.get_width())
	f.store_32(img.get_height())
	f.store_buffer(img.get_data())


func _build_contact_perf() -> void:
	if args.get("light") == "directional":
		_contact_light("directional", Color(1, 1, 1))
		return
	var n := int(args.get("lights", "8"))
	for i in n:
		var a := TAU * float(i) / float(n)
		var o := _contact_light("omni", Color(1, 1, 1))
		o.light_energy = 1.0 / float(n)
		o.omni_range = float(args.get("range", "6"))
		var spread := float(args.get("spread", "0.25"))
		o.position = Vector3(spread * cos(a), 0.9, spread * sin(a))


func _run_contact_perf() -> void:
	RenderingServer.viewport_set_measure_render_time(get_viewport().get_viewport_rid(), true)
	var rounds := int(args.get("rounds", "10"))
	var block := int(args.get("block", "60"))
	var times := {false: [], true: []}
	for r in rounds:
		for on in [false, true]:
			_contact_setting(on)
			for i in 20:
				await RenderingServer.frame_post_draw
			var sum := 0.0
			for i in block:
				await RenderingServer.frame_post_draw
				sum += RenderingServer.viewport_get_measured_render_time_gpu(get_viewport().get_viewport_rid())
			times[on].append(sum / block)
	for on in [false, true]:
		var t: Array = times[on]
		t.sort()
		_metric("gpu_ms_contact_" + ("on" if on else "off"), t[t.size() / 2])
