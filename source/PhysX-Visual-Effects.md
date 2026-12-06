# PhysX: Camera, Sky and Lighting Effects

The module also ships a set of **screen effects and lighting tools**. They need the Forward+ or Mobile renderer unless noted.

| Node | What it does | Cost (1080p) |
| --- | --- | --- |
| `PhysXLensDirt3D` | Dust and smudges on the lens that light up near bright light | about 0.05 ms |
| `PhysXLensFlare3D` | Ghosts and a halo from bright parts of the frame | about 0.05 ms |
| `PhysXLightShafts3D` | Sun shafts ("god rays") as a post effect | about 0.1 ms |
| `PhysXSkyAtmosphere3D` | A physically based sky, day and night, clouds | see below |
| `PhysXMirror3D` | A flat mirror drawn by a second camera | one extra scene render |
| `PXTGI3D` (**experimental**) | Real-time bounce light with nothing to bake | about 0.5 to 0.8 ms in demo rooms |

## Lens dirt

Add the node and give it a dirt texture (bright on black, at the screen's aspect ratio). The frame's bright light, spread wide as a real lens scatters it, multiplies
the texture and is added on top. Any bright light lights it: sun, fire, headlights, Flow flames. Set `threshold` near 1 to keep the dirt to the brightest sources.
Unlike `Environment.glow_map`, it only adds light.

## Lens flare

Add the node and that is all. Every bright part of the frame is reflected back as a row of soft tinted ghosts through the screen's center, plus a faint halo. It is image-based,
so no light needs tagging, and a covered light stops flaring. Save a `PhysXLensFlareSettings` resource to reuse a look: ghost colors and scales (up to 8), chroma split, halo
width, threshold, tint. It is drawn before lens dirt, so the flare lights a dirty lens too.

## Light shafts

Add `PhysXLightShafts3D` as a child of the `DirectionalLight3D`. The sun streams outward through gaps in whatever stands in front, and the open air darkens along the rays it
blocks. It works on the rendered frame, so no fog is needed and the cost is the same at any distance.

- `mode`: bloom, occlusion or both. `ray_length`, `edge_fade` and `shaft_bloom_threshold` shape it.
- Geometry and screen-space fluid block the light. Flow smoke does (by how much it darkens), flames do not.
- On **Mobile**, where Godot has no volumetric fog, this is the way to get sun shafts.
- Nothing is drawn with the sun behind the camera. One node per frame.

## PhysXSkyAtmosphere3D: sky and day/night

Set its `sun` to your `DirectionalLight3D` and the sky comes from light scattered in an Earth-like atmosphere (Hillaire 2020, like Unreal's SkyAtmosphere). Blue noon, white
horizon haze, orange sunsets, twilight and night all follow from the sun's position. It goes into your `WorldEnvironment`, so ambient light and reflections come from it.
The saved `Environment` is not changed.

- `drive_sun_color` sets the sun light's color and energy from the air it shines through, and hides it below the horizon.
- `drive_sun_direction` places the sun from `time_of_day`, `day_of_year`, `latitude` and `north_heading`. `day_length` runs the clock in game.
- An optional **`moon`** with `moon_phase`, and **stars** at dusk. For a night with no day, set only `moon`.
- **Clouds:** `clouds_enabled` is a cheap noise layer. `volumetric_clouds` ray marches real clouds (weather map, 3D noise, shadow rays, multiple scattering), about 0.9 ms
  (0.45 ms at `volumetric_resolution` 0.25). `cloud_type` picks cumulus, stratocumulus, stratus, altocumulus, altostratus or cumulonimbus. `cloud_shadows` adds their shadows.
  `cirrus_coverage` adds high wispy cloud.
- **Aerial perspective** makes distant mountains blue and pale. On by default. `aerial_perspective_distance_scale` thickens or thins it.

The engine also has its own atmosphere for `Environment`, see [[Atmosphere and Sky]]. Choose one sky system per scene.

## PhysXMirror3D

A flat mirror drawn by a second camera that renders the world into a texture. It shows the **real render** (textures, normal maps, lights, shadows, characters as drawn) at the cost of
rendering what the mirror sees again. It only renders while the glass is in view, at `resolution_scale` of the camera's height, every `update_interval` frames. `gi` lets
PXTGI light the capture. A `ShaderMaterial` on the glass gets the capture as `mirror_texture`.

| | PXTGI traced reflection | `PhysXMirror3D` |
| --- | --- | --- |
| Looks | The character's LOD, lit by PXTGI | The real render |
| Surfaces | Any smooth surface, any number | One flat rectangle |
| Costs | Rays that reach the character | Drawing the mirror's view again |

In the demo mirror room (RTX 5070, 720p): PXTGI traced 1.3 to 1.4 ms, `PhysXMirror3D` 2.2 to 2.4 ms (1.55 ms at quarter resolution). Both can share a scene. Compare with the
reflection tools in [[Reflections]].

## PXTGI3D: bounce light with nothing to bake (experimental)

> **Experimental.** Behavior, settings and cost may still change.

Add the node anywhere. Light from the sun, omni and spot lights and emissive surfaces bounces off what it reaches every frame, and moving bodies take part. Hide the node to turn it off.

**How it works.** Rays from visible surfaces first follow what is on screen. Where they leave it, they continue against the scene's **collision shapes**, which stand in for the geometry.
Light that reaches off-screen surfaces is kept in a radiance cache, which gives multiple bounces.

- **Only bodies with collision shapes bounce light off screen** (box, sphere, capsule, cylinder, convex, concave and heightmap). `Area3D` shapes take no part. Emissive meshes without
  a body count as their bounding box.
- **Materials:** it reads a `StandardMaterial3D`'s albedo color but not its texture colors, and cannot read a `ShaderMaterial`. Give those a `pxtgi_albedo` and `pxtgi_emission`
  Color in their metadata. The **Measure Materials** button on the node finds the ones it cannot read, measures them by drawing them, and writes the tags (undoable).
- **`PXTGIEmissionMeter`** is the class that does the measuring. It draws each material with no light to read its true glow, then under an even white light to read how much light it reflects. A glow that changes over time is tagged with its mean. A material inside an imported file cannot be tagged (it would be lost on reimport), so make it unique or save it to a file first. Measure again after changing a material's textures or glow.
- **Reflections:** surfaces at or below `reflection_roughness_cutoff` (0.5) reflect the traced light. Give a character's skinned mesh `pxtgi_traced = true` to see it in
  mirrors and glossy floors.
- **Reflection probes** override PXTGI inside their box, as they do SDFGI.
- Tuning: `rays_per_texel` and `world_ray_distance` trade quality for speed. `emissive_candidates` (default 6) steadies the light from emissives. `debug_view` shows what it traces.
- **Needs Forward+.** It uses SDFGI as its switch.
- **Not in VR yet.** It is computed once with the combined camera, so it is wrong in a headset.

Compare with the engine's own ray traced options: [[DDGI Global Illumination]] and [[OSC-GI]].

## Deep dive: PXTGI3D

### How the light is found
- **On screen first.** Rays from visible surfaces follow what is already on screen. Where a ray leaves the screen it continues against the scene's **collision shapes**, and light reaching off-screen surfaces is stored in a **radiance cache**, which also gives multiple bounces.
- **The sun** is the brightest visible `DirectionalLight3D` that lights surfaces. Of omni and spot lights, the **8 of each nearest the camera** are used, chosen every frame. Added or removed nodes are picked up within a few frames from the scene tree's signals.
- **Light units:** with physical light units on, lights and emission are taken at the strength Godot renders them (lumens, lux, `emission_intensity`, the camera's exposure).
- **Reflections:** surfaces at or below `reflection_roughness_cutoff` (0.5) get traced reflections, rougher ones keep Godot's. Raising the cutoff into common material roughness costs a lot.
- **Reflection probes win inside their box.** A probe's cubemap replaces traced reflections (any `intensity` above 0), and its ambient replaces bounce light (any `ambient_mode` except Disabled). PXTGI skips tracing what a probe replaces, so probe-lit areas are cheap. A probe with ambient Disabled keeps PXTGI's bounce light and only adds reflections. `intensity` 0 keeps the traced reflections.

### What counts as geometry
A body's look comes from the mesh under it, or the mesh it sits under (a model with its collision body as a child), or the first mesh beside it in a small group of up to 8 children. Its albedo is the average of its surfaces' colors weighted by area. Its glow comes from its brightest surface and is given off only where that surface sits on the shape, so a pot's thin light strip glows as a band, not the whole pot.

PXTGI reads a `StandardMaterial3D`'s albedo **color** but not its albedo **texture**, and it cannot read a `ShaderMaterial` at all. Give those materials tags in their metadata (or on the `MeshInstance3D` or the physics body):

| Tag | Meaning |
| --- | --- |
| `pxtgi_albedo` | A `Color`: the share of light the surface bounces |
| `pxtgi_emission` | A `Color`: how bright the surface really glows. Read as sRGB, like an albedo color. For a glow of strength `L`, use `Color(L, L, L).linear_to_srgb()` |

The tags are read only by PXTGI. They do not change how the material draws. A `pxtgi_emission` must match how bright the material actually draws, because probes and reflections see what the shader draws. If they disagree (for example a converted material whose shader scales its emission by a hidden factor), a probe may capture lamps far brighter than the tag says and blow out what it lights.

**Measure Materials** (a button on the `PXTGI3D` inspector) does the tagging for a whole scene: it lists the materials PXTGI cannot fully read, measures each by drawing it (first with no light for its true glow, then under even white light for its albedo), and **Tag Selected** writes the tags (undoable) and saves materials kept in their own files. Double-click a row to jump to a mesh using it. A glow that changes over time is tagged with its mean. A material inside an imported file cannot be tagged, because the tag would be lost on reimport, so make it unique or save it to a file first. Nothing is measured at run time, so the tags cost nothing in a game. Measure again after changing a material's textures or glow.

A material's `AO` output above 1 multiplies all its indirect light instead of darkening it. Keep it within 0 to 1. Converted materials can carry intensities far above 1 that their source engine clamped.

### Characters
- **By default** PXTGI sees a character off screen only through its **collision shapes**. For a character with physical bones (a ragdoll) that means the bones' capsules, following the animation while it is not limp, in neutral gray. They shadow and block bounce light roughly. A character without physical bones is not seen at all.
- **To trace the character as itself,** give its skinned `MeshInstance3D` a `pxtgi_traced` metadata of `true` (Inspector > Metadata; on a mesh inside an imported model, turn on Editable Children first). PXTGI then traces that mesh's own triangles, skinned to the current pose every frame, and leaves out the capsules of that skeleton (the physics still uses them). Each triangle has its surface's color, so a mirror shows the character's shape and colors, not fine texture detail or normal maps.
- **Which triangles:** the mesh's own **LODs**, as Godot's importer generates them (Import dock > Generate LODs, on by default for glTF, FBX and similar). PXTGI never simplifies meshes itself. For each surface it takes the coarsest LOD that still fits that surface's share of a triangle budget: about 3,000 for `true`, or the number you give as `pxtgi_traced` (for example `1500`). A mesh with no LODs is traced at full detail, which is correct but costs more. The demo mannequin has 13,744 triangles, and a budget of 1,000 lands on a 1,716-triangle LOD with about the same shape in a mirror.
- **Cost:** the mesh is read once (a GPU readback, so a brief hitch when first tagged). Each frame its vertices are skinned on the CPU and only its part of the geometry is uploaded. On an RTX 5070 it adds about 0.3 ms over its capsules with the character filling a large mirror.
- If reflections use traced plus probes, static surfaces in a mirror take their color from probe captures, which do not have the moving character where it is now. Leave moving characters out of a probe's `cull_mask`.

### Requirements and behavior
- **Forward+ only.** PXTGI uses **SDFGI as its switch**: while visible it turns SDFGI on in the scene's `Environment` at its cheapest settings and replaces its light. Hidden or removed, your own SDFGI settings come back. The scene needs an `Environment`. While PXTGI is visible, SDFGI is replaced in every world, so another `World3D` cannot use SDFGI at the same time (VoxelGI alone is fine). Each viewport keeps its own history.
- **Temporal smoothing:** light is averaged over about 20 frames with a still camera and about 6 while it moves. Light from off screen fades through the radiance cache over a second or two. At a camera cut or teleport call `reset_history()` (or `reset_history(true)` to empty the cache too).
- **Cost** (RTX 5070, 1080p): about 0.5 to 0.8 ms in the demo rooms, about 2 ms in a playground with 2,000 boxes blowing apart at `rays_per_texel` 2. `rays_per_texel` and `world_ray_distance` trade quality for speed. `emissive_candidates` (default 6) steadies light from emissives: each point weighs that many and traces one. More is steadier and costs a little more.
- **Debugging:** `debug_view` draws the rays of the surface point at `debug_point`, colored by how each ended (on screen, a collision shape, the sky, out of reach), or the radiance cache's cells. `get_debug_stats()` returns the frame's counters. These read GPU results back every frame, so use them only for debugging.
- Demos: `gi_courtyard`, `gi_courtyard_night`, `gi_cornell_box`, `physx_playground_gi` (key G) and `gi_mirror_character` in the example project.

## Deep dive: PhysXSkyAtmosphere3D

- **Atmosphere values** (Rayleigh, Mie, ozone, planet size) default to Earth's, in kilometers, and can be changed for other planets. `sky_intensity` sets the sky's brightness against the sunlight. Physically the sky is a few percent of sunlit ground, and the default of 4 matches Godot's usual look without physical light units.
- **Aerial perspective** is on by default with or without clouds. `aerial_perspective_distance_scale` thickens or thins it (0 turns it off) and `aerial_perspective_start_depth` (0.1 km) keeps nearby geometry exact. Turn the `Environment`'s distance fog off so the distance is not hazed twice. Godot's fog and volumetric fog still work on top for ground and local fog.
- **Cost** (RTX 5070, 1080p, sun moving every frame): about 0.13 ms over no sky, the same as `PhysicalSkyMaterial`. The cloud layer adds about 0.05 ms. Forward+ and Mobile, not Compatibility.
- **Limits:** with several 3D views open in the editor, volumetric clouds are traced for the last one used (the others show them misplaced). Cloud shadows fade out while the sun or moon is low. Volumetric clouds and their shadows have not been checked in VR. The passes over geometry (aerial perspective, cloud shadows, `cloud_depth_aware`) run before the transparent pass, so transparent objects get none of them. On Mobile with MSAA compositor effects get no depth, so those passes draw nothing.
- **Demos** in the example project's `sky/` folder: a cheap cloud layer, a courtyard by day, a courtyard by night (moon only), a full day and night cycle, and a flight through clouds past mountains.

<!-- physx-reference:start -->

## Full reference

Every property, method, signal and constant of the classes on this page, condensed from the PhysX module's own class reference (press F1 in the editor and search a class name for the complete text). The module and its class reference are by Wild Ox Studios (MIT license). Defaults are shown as the editor shows them.

### `PhysXLensDirt3D`

Inherits `Node3D`. Lens dirt lit by the frame's bright light, provided by the PhysX module.

Dust, smudges and droplet marks on the camera lens that light up where bright light reaches it: the frame's bright light, spread wide the way a lens scatters it, multiplies `dirt_texture` and is added on top -- the way other engines' bloom dirt masks work. Any bright light does it (the sky, the sun, fire, headlights, `PhysXLightShafts3D`'s rays, `PhysXLensFlare3D`'s ghosts, `PhysXFlow3D` flames); where the texture is black, or nothing in that part of the screen is bright, the frame is untouched. Add the node anywhere in the scene and give it a texture. Not the same as `Environment.glow_map`, which *multiplies* Godot's glow by a texture (dimming the glow where the texture is dark) rather than adding light where the texture has dirt. The texture is stretched over the screen: author it at the screen's aspect ratio (typically 16:9), with the dirt bright on black.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `dirt_texture` | `Texture2D` |  | The dirt on the lens: bright where there's dirt, black where the glass is clean. Stretched over the screen. Nothing is drawn without one. |
| `intensity` | `float` | `3.0` | How bright the lit dirt is. |
| `threshold` | `float` | `0.0` | How bright (linear HDR luminance) a part of the frame must be before it lights the dirt. At `0` all light counts, more where it's brighter -- a dirty lens shows against a bright sky as well as around the sun. |
| `tint` | `Color` | `Color(1, 1, 1, 1)` | Multiplies the lit dirt's color. |

### `PhysXLensFlare3D`

Inherits `Node3D`. A camera lens flare from the frame's bright light, provided by the PhysX module.

The light a real lens reflects between its glass elements: every bright part of the frame (the sun, fire, headlights, `PhysXFlow3D` flames) is copied back over the screen as a row of soft, tinted ghosts along the line through the screen's center, plus a faint halo ring. The flare follows the light as it moves on screen and fades as the light leaves the frame or is covered. It is image-based: no light needs to be tagged, and it works the same for every bright light. How it looks is a `PhysXLensFlareSettings` resource in `settings`: save one with the Inspector to reuse a look across scenes. Without one the node draws `PhysXLensFlareSettings`'s defaults (a warm eight-ghost flare). The flare is drawn after `PhysXLightShafts3D` and before `PhysXLensDirt3D`, so a lens with dirt on it lights up under the flare too.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `settings` | `PhysXLensFlareSettings` |  | How the flare looks. Edits to it show the next frame. When `null`, the default look is drawn. |

### `PhysXLensFlareSettings`

Inherits `Resource`. How a `PhysXLensFlare3D` looks, provided by the PhysX module.

A `PhysXLensFlare3D`'s look, as a resource, so it can be saved as a preset and shared between scenes. The defaults are a warm, eight-ghost camera flare. Each ghost is a copy of the frame's bright light reflected about the screen's center, given by a color in `ghost_colors` and a scale at the same index in `ghost_scales`. A light at some distance from the center shows up at that distance divided by the scale, drawn `1 / \|scale\|` times its size: `-1` mirrors it through the center at its own size, `2` draws it half as large, halfway to the center on the same side, `-0.5` twice as large and twice as far out on the opposite side (a ghost drawn larger spreads the same light thinner, so it's dimmer). Up to 8 ghosts.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `ghost_chroma_shift` | `float` | `0.015` | The colored fringe on each ghost: its red, green and blue are drawn slightly apart, by this fraction of the ghost's distance from the screen's center. Around `0.01`-`0.03` gives the thin fringe of a real lens; |
| `ghost_colors` | `PackedColorArray` | `PackedColorArray(1, 0.8, 0.4, 1, 1, 1, 0.6, 1, 0.8, 0.8, 1, 1, 0.5, 1, 0.4, 1, 0.5, 0.8, 1, 1, 0.9, 1, 0.8, 1, 1, 0.8, 0.4, 1, 0.9, 0.7, 0.7, 1)` | Each ghost's color; its alpha scales that ghost's brightness (alpha `0` hides it). Entry *n* here and entry *n* of `ghost_scales` make ghost *n*: only as many ghosts are drawn as both arrays have entries, 8 at most. |
| `ghost_intensity` | `float` | `1.0` | How bright all the ghosts are. Set it to `0` to tune the halo on its own. |
| `ghost_scales` | `PackedFloat32Array` | `PackedFloat32Array(-1.5, 2.5, -5, 10, 0.7, -0.4, -0.2, -0.1)` | Where each ghost sits and how big it is; entry *n* pairs with entry *n* of `ghost_colors`. Ghosts line up along the line from the light through the screen's center: - **Negative**: on the opposite side of the center from the light (`-1` is... |
| `halo_chroma_shift` | `float` | `0.015` | The halo's rainbow edge: how far apart its red, green and blue rings are drawn. Small values give a thin colored rim; larger ones a broad rainbow band. Negative reverses the order of the colors. |
| `halo_compression` | `float` | `0.65` | Bends the screen like a fisheye before the ring is drawn, so the ring stays round and closer to the light near the screen's edges. `0` for a plain ring. |
| `halo_intensity` | `float` | `1.0` | How bright the halo is. The halo is a ring around the screen's center that a bright light lights up as an arc on the far side of the ring; it moves as the light moves. Set `ghost_intensity` to `0` to see it on its own. |
| `halo_mask` | `float` | `0.5` | How much of the ring toward the screen's center is faded out: at `0.5` it fades in from the center to the screen's edge; nearer `1` only the outermost part shows. |
| `halo_width` | `float` | `0.6` | The ring's diameter, as a fraction of the screen's height. |
| `intensity` | `float` | `1.0` | How bright the whole flare is. `0` draws nothing. |
| `threshold` | `float` | `0.8` | How bright (linear HDR luminance) a part of the frame must be before it flares. Every bright part flares, not only lights: a sunlit surface or the glow around the sun makes its own ghosts too. |
| `threshold_range` | `float` | `0.5` | How far above `threshold` a light must be to flare fully; it eases in over this range, so lights crossing the threshold don't pop. |
| `tint` | `Color` | `Color(1, 0.85, 0.7, 1)` | Multiplies the whole flare's color. |

### `PhysXLightShafts3D`

Inherits `Node3D`. Screen-space light shafts (god rays) from a `DirectionalLight3D`, provided by the PhysX module.

Screen-space light shafts, as other engines offer them as a post effect (light shaft bloom and light shaft occlusion): where the sky shows near the sun, its light streams outward in rays (**bloom**); where something blocks the sun, the open air on the way to it (the sky, distant haze) is darkened along the same rays (**occlusion**); the blocking things themselves aren't, so a wall hiding the sun is no darker for it. Add it as a child of the `DirectionalLight3D` (or point `light` at one); nothing else needs setting up. Not the same as `Environment.glow_enabled` (Godot's bloom): glow blurs every bright pixel evenly in all directions into a halo, wherever it is. Shaft bloom only takes the unblocked sky around the sun and smears it outward along lines from the sun, so the gaps in what blocks the sun become streaks of light. The two stack (glow runs after the shafts).

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `edge_fade` | `float` | `0.3` | How far off screen (in screen widths / heights) the sun can be before the rays have faded out completely. `0` cuts them off as soon as the sun leaves the screen. |
| `light` | `NodePath` | `NodePath("")` | The `DirectionalLight3D` the shafts come from. Empty: the parent node, which must then be a `DirectionalLight3D`. |
| `mode` | `PhysXLightShafts3D.ShaftMode` | `0` | Which shafts are drawn. |
| `ray_length` | `float` | `0.6` | How far the rays reach from the sun, as a fraction of the screen. |
| `shaft_bloom_max_brightness` | `float` | `8.0` | The most any pixel adds to the rays, after `shaft_bloom_threshold` (keeps a very bright sun disk from blowing the rays out). |
| `shaft_bloom_scale` | `float` | `4.0` | How bright the rays are. |
| `shaft_bloom_threshold` | `float` | `0.75` | How bright a pixel of unblocked sky must be before it adds to the rays, as a fraction of the light's `Light3D.light_energy` (the sun's disk in the sky is about that bright): at the default, the sun and the sky right around it stream,... |
| `shaft_bloom_tint` | `Color` | `Color(1, 1, 1, 1)` | Multiplies the rays' color. |
| `shaft_occlusion_depth_range` | `float` | `1000.0` | Geometry blocks the sun less the further away it is, not at all from this distance (meters) on: distant terrain and buildings don't darken the frame like nearby ones do. |
| `shaft_occlusion_strength` | `float` | `0.6` | How much the frame is darkened where the way to the sun is blocked (`1`: to black, near the sun). |

| Constant | Value | Meaning |
| --- | --- | --- |
| `SHAFTS_BLOOM_AND_OCCLUSION` | 0 | Bright rays from the sky and darkening where the sun is blocked (the default). |
| `SHAFTS_BLOOM` | 1 | Only the bright rays. |
| `SHAFTS_OCCLUSION` | 2 | Only the darkening. |

### `PhysXSkyAtmosphere3D`

Inherits `Node3D`. A physically based sky with a day and night cycle, a moon, stars and a cheap cloud layer.

Draws the sky from the light scattered in an Earth-like atmosphere, the method of Hillaire 2020 (the one Unreal's SkyAtmosphere uses): small lookup tables are computed on the GPU (the atmosphere's transmittance and multiple scattering when its properties change, the whole sky around the viewer when the sun moves), and a sky shader samples them. Blue noon skies, white haze at the horizon, orange and red sunsets, twilight and a dark night all follow from where the sun is. The sky goes into the scene's `WorldEnvironment` (the only one, or the one `environment` points at), so Godot's ambient light and reflections come from it too. It is put there on the rendering side only: the `Environment` resource saved with the scene keeps its own `Sky`. Leave the environment's background mode on Sky for the sky to be drawn. `sun` is the `DirectionalLight3D` the sky follows.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `aerial_perspective_distance_scale` | `float` | `1.0` | The air between the camera and what it sees (aerial perspective, as Unreal's sky atmosphere): opaque geometry and the `volumetric_clouds` sink into the same air the sky is drawn from, by their distance, so distant mountains turn blue and... |
| `aerial_perspective_start_depth` | `float` | `0.1` | Distance from the camera, in kilometers, before which there's no `aerial_perspective_distance_scale` air: nearby geometry keeps its exact colors. |
| `atmosphere_height` | `float` | `60.0` | Height of the top of the atmosphere above the ground, in kilometers. |
| `cirrus_altitude` | `float` | `9.0` | Height of the cirrus layer above the ground, in kilometers. |
| `cirrus_coverage` | `float` | `0.0` | Cirrus: thin, wispy ice cloud high above everything else, a cheap layer in the sky shader (too thin and fine for the volumetric clouds), drawn in patches (shaped by `cirrus_type`) and lit by the sun (pink at sunset) and at night by the... |
| `cirrus_halo` | `float` | `1.0` | Strength of the 22 degree halo that `CIRRUS_TYPE_CIRROSTRATUS` draws around the sun and the `moon`. 0: none. Only where the veil is, so it also follows `cirrus_coverage` and `cirrus_opacity`. |
| `cirrus_opacity` | `float` | `1.0` | How much the cirrus hides the sky behind it: lower is fainter and more see-through, without changing how much of the sky it covers (`cirrus_coverage`). |
| `cirrus_scale` | `float` | `1.0` | Size of the cirrus' features (streaks, puffs, patches): above 1 larger, below 1 finer. |
| `cirrus_type` | `PhysXSkyAtmosphere3D.CirrusType` | `0` | The look of the high cheap layer drawn by `cirrus_coverage`: streaks, small puffs or a thin veil. Each costs under 0.1 ms on an RTX 5070 at 1080p; the veil is the cheapest. |
| `cloud_altitude` | `float` | `2.0` | Height of the cloud layer above the ground, in kilometers. |
| `cloud_anvil` | `float` | `0.0` | How much the tops of the `volumetric_clouds` spread out where the rest narrows: the anvil of a cumulonimbus. |
| `cloud_bottom_density` | `float` | `0.0` | How much denser the `volumetric_clouds` are toward their bottom: dark bases (stratus, storm clouds). 0: even. |
| `cloud_bottom_softness` | `float` | `0.08` | How gradually the `volumetric_clouds` rise from the bottom of the layer, as a fraction of its thickness: small values give flat, sharp bases (cumulus), larger ones soft bottoms. |
| `cloud_color` | `Color` | `Color(1, 1, 1, 1)` | Tint of the clouds, multiplied with their lighting: the cheap layer, the volumetric clouds and the cirrus. |
| `cloud_coverage` | `float` | `0.45` | How much of the sky the clouds cover: 0 clear, 1 overcast. |
| `cloud_depth_aware` | `bool` | `false` | If `true`, the `volumetric_clouds` are also drawn in front of the scene's geometry: a mountain reaching into the cloud layer disappears into it, an aircraft flying into a cloud is hidden by it, and from above the layer the clouds cover the... |
| `cloud_density` | `float` | `1.0` | How dense the `volumetric_clouds` are: higher values give darker undersides and sharper edges. |
| `cloud_erosion` | `float` | `0.35` | How much fine detail eats into the `volumetric_clouds`' edges: wisps at the bottom, billows at the top. Low values give smooth sheets. |
| `cloud_fade_distance` | `float` | `40.0` | Distance, in kilometers, over which the cheap cloud layer (`clouds_enabled`) fades out toward the horizon. The `volumetric_clouds` sink into the air by `aerial_perspective_distance_scale` instead. |
| `cloud_multiple_scattering` | `float` | `0.25` | How much sunlight the `volumetric_clouds` scatter more than once inside them. Low values keep thick clouds dark inside and give them dark bases from below; |
| `cloud_opacity` | `float` | `1.0` | How opaque the thickest clouds are. |
| `cloud_scale` | `float` | `6.0` | Size of the cloud pattern, in kilometers: larger values give bigger, broader clouds. |
| `cloud_shadow_strength` | `float` | `0.65` | How much a thick cloud blocks the sun (or moon) for `cloud_shadows`: 1 takes all its direct light away from the ground under it (the sky's light remains), lower values leave some (a cloud scatters much of the sunlight on toward the ground:... |
| `cloud_shadows` | `bool` | `false` | The `volumetric_clouds` shadow the scene. Each frame a shadow map of the clouds' depth toward the sun (the `moon` by night) is made for a 20 km square around where the camera's way to that light meets the clouds, and a pass before the... |
| `cloud_shape_scale` | `float` | `1.0` | Size of the `volumetric_clouds`' shapes against the layer's thickness: below 1 smaller puffs (altocumulus), above 1 broader masses. |
| `cloud_stretch` | `float` | `1.0` | Stretches the `volumetric_clouds`' shapes along X, for rolls and sheets drawn out by the wind. 1: none. |
| `cloud_thickness` | `float` | `2.5` | Depth of the `volumetric_clouds` layer above `cloud_altitude`, in kilometers: how tall the clouds can grow. |
| `cloud_top_roundness` | `float` | `0.55` | Where, as a fraction of the layer's thickness, the `volumetric_clouds` start narrowing toward their tops: lower values give rounder, more pointed tops. |
| `cloud_type` | `PhysXSkyAtmosphere3D.CloudType` | `0` | A kind of cloud for the `volumetric_clouds`: picking one sets `cloud_altitude`, `cloud_thickness`, `cloud_coverage`, `cloud_density`, `cloud_scale` and the shape properties to match. They stay editable afterwards; |
| `clouds_enabled` | `bool` | `false` | Draws a cheap cloud layer in the sky shader: a single layer of noise at `cloud_altitude`, lit by the sun through the atmosphere (orange at sunset) with a self-shadow and a bright rim toward the sun, by the `moon` at night, and by the sky... |
| `day_length` | `float` | `0.0` | With `drive_sun_direction`, how many real minutes a full day takes while the game runs; `time_of_day` advances by itself. 0 keeps the clock still. The clock doesn't run in the editor. |
| `day_of_year` | `int` | `172` | Day of the year (1 to 365) for `drive_sun_direction`: it sets how high the sun climbs. 172 is the June solstice, 355 the December one. |
| `drive_sun_color` | `bool` | `true` | Sets the `sun` light's color and energy from the atmosphere it shines through, and the `moon` light's likewise. The light's own energy and color are its full strength and tint (or `sun_energy` if set); |
| `drive_sun_direction` | `bool` | `false` | Places the `sun` light (and the `moon` light) from `time_of_day`, `day_of_year`, `latitude` and `north_heading`, and turns the stars with them. |
| `environment` | `NodePath` | `NodePath("")` | The `WorldEnvironment` to draw the sky in. Empty: the scene's only one. |
| `ground_albedo` | `Color` | `Color(0.4, 0.4, 0.4, 1)` | The planet ground's color: what the sky shows below the horizon where no scene geometry covers it (lit by the sun and the sky, hazed with distance), and how much light it reflects back into the atmosphere (it brightens the multiple... |
| `latitude` | `float` | `45.0` | Latitude in degrees for `drive_sun_direction`: positive north. Near 0 the sun passes overhead; toward the poles it stays low. |
| `mie_absorption_color` | `Color` | `Color(1, 1, 1, 1)` | Color of the light the aerosols absorb, times `mie_absorption_scale`. |
| `mie_absorption_scale` | `float` | `0.000444` | Absorption by aerosols (dust, smoke) at the ground, per kilometer. |
| `mie_anisotropy` | `float` | `0.8` | How much aerosols scatter forward: higher values give a tighter, brighter glow around the sun. |
| `mie_color` | `Color` | `Color(1, 1, 1, 1)` | Color of the light aerosols scatter, times `mie_scale`. |
| `mie_scale` | `float` | `0.003996` | Scattering by aerosols at the ground, per kilometer: higher values give a hazier, whiter sky and a bigger glow around the sun. |
| `mie_scale_height` | `float` | `1.2` | Height in kilometers over which the aerosols thin out by a factor of e. |
| `moon` | `NodePath` | `NodePath("")` | An optional `DirectionalLight3D` for moonlight. The node points it at the moon (opposite the sun, or by the time of day with `drive_sun_direction`) and, with `drive_sun_color`, sets its color and energy from `moon_energy`, the moon's phase... |
| `moon_disk_intensity` | `float` | `1.0` | Brightness of the moon's disk in the sky. At 1 it's about three times the `moon_energy` (as Godot's sun disk is against its light), but never too dim to see: brighter than its light, it would feed glow, lens effects and light shafts far... |
| `moon_disk_size` | `float` | `0.52` | Apparent diameter of the moon, in degrees (the real moon's is about 0.52; games often draw it two to four times larger, which shows its face better). |
| `moon_energy` | `float` | `0.08` | Energy of the `moon` light at full moon, high in the sky. |
| `moon_glow` | `float` | `1.0` | Strength of the moon's aureole: moonlight scattered forward by the haze, a tight glow at the disk's edge and a faint skirt out to ten degrees or so. |
| `moon_phase` | `float` | `0.5` | The moon's phase: 0 new, 0.25 first quarter, 0.5 full, 0.75 last quarter. With `drive_sun_direction` it also sets where the moon is (it trails the sun by this fraction of a day). |
| `moon_texture` | `Texture2D` |  | An optional face for the moon: an equirectangular (longitude-latitude) map whose center faces the viewer, as albedo. Empty: a procedural face (dark maria over bright highlands, with craters). |
| `moon_tint` | `Color` | `Color(0.7, 0.8, 1, 1)` | Tint of the `moon` light: moonlight looks bluish to eyes used to the dark. |
| `multi_scattering` | `float` | `1.0` | Scales the light scattered more than once. 1 is physical; lower values give a darker, more saturated sky. |
| `night_sky_color` | `Color` | `Color(0.0008, 0.0012, 0.003, 1)` | The night sky's own faint glow (starlight, airglow, moonlit air), coming up as the sun sinks past twilight. It also keeps the ambient light from going fully black at night. |
| `north_heading` | `float` | `0.0` | Where north is for `drive_sun_direction`, in degrees: north is -Z turned this much about +Y (east is then +X turned the same). |
| `ozone_color` | `Color` | `Color(0.345561, 1, 0.045189, 1)` | Color of the light ozone absorbs, times `ozone_scale`. Ozone keeps the twilight sky blue. |
| `ozone_scale` | `float` | `0.001881` | Absorption by ozone at its densest (about 25 km up), per kilometer. |
| `planet_radius` | `float` | `6360.0` | Radius of the planet, in kilometers. |
| `rayleigh_color` | `Color` | `Color(0.175287, 0.409607, 1, 1)` | Color of the light air molecules scatter, times `rayleigh_scale`: Earth's makes the sky blue and sunsets red. |
| `rayleigh_scale` | `float` | `0.0331` | Scattering by air molecules at the ground, per kilometer. |
| `rayleigh_scale_height` | `float` | `8.0` | Height in kilometers over which the air thins out by a factor of e. |
| `sky_intensity` | `float` | `4.0` | Brightness of the sky against the sunlight. Physically the sky is only a few percent as bright as sunlit ground, which a real camera's exposure makes up for; 4 matches Godot's usual look without physical light units. |
| `star_intensity` | `float` | `1.0` | Brightness of the stars. They come out as the sun sinks past -2 to -12 degrees and turn with the sky. |
| `sun` | `NodePath` | `NodePath("")` | The `DirectionalLight3D` the sky follows (and, with `drive_sun_color` and `drive_sun_direction`, the one it drives). |
| `sun_disk_intensity` | `float` | `1.0` | Brightness of the sun's disk in the sky. At 1 it's about as bright as Godot's own sky's sun: a bright white on screen, but not so bright that glow, `PhysXLensFlare3D` or `PhysXLightShafts3D` smear it over the sky. |
| `sun_disk_size` | `float` | `0.545` | Apparent diameter of the sun, in degrees, used when the `sun` light has no angular size of its own: with its `Light3D.light_angular_distance` above 0 (which also softens its shadows), the disk is that size. |
| `sun_energy` | `float` | `-1.0` | With `drive_sun_color`, the `sun` light's energy outside the atmosphere; what reaches the ground is less, the lower the sun. |
| `sun_halo_curve` | `float` | `0.15` | How the `sun_halo_size` halo falls off from the disk, as `ProceduralSkyMaterial.sun_curve`: lower keeps it tighter around the disk, higher spreads it out. |
| `sun_halo_intensity` | `float` | `1.0` | How bright the halo is next to the disk: `1` is the sun's color at about the brightness Godot's `ProceduralSkyMaterial` gives its sun (a light energy of 1), the sky blending into it at the disk's edge and back out over `sun_halo_size`; |
| `sun_halo_size` | `float` | `20.0` | How far from the sun's center its halo reaches, in degrees: the glow a camera shows around something as bright as the sun, painted into the sky as `ProceduralSkyMaterial.sun_angle_max` paints it. |
| `time_of_day` | `float` | `12.0` | Hour of the day (solar time, 12 is noon) for `drive_sun_direction`. |
| `volumetric_clouds` | `bool` | `false` | Ray marched clouds with real volume, as Unreal's VolumetricCloud: a layer from `cloud_altitude` up `cloud_thickness`, shaped by a weather map (`cloud_coverage`, `cloud_scale`) and 3D noise, lit by the sun through the atmosphere with shadow... |
| `volumetric_resolution` | `float` | `0.5` | Resolution the `volumetric_clouds` are traced at, as a fraction of the view's each way. 0.25 costs about half as much as 0.5 and is softer. |
| `wind` | `Vector2` | `Vector2(10, 4)` | Wind that drifts the cloud layer while the game runs, in meters per second along X and Z. |

| Method | What it does |
| --- | --- |
| `get_sky() -> Sky` | The `Sky` this node draws (its material is the atmosphere's sky shader). It is already in the environment; use it to change `Sky.radiance_size` or `Sky.process_mode`. |
| `get_sun_direction() -> Vector3` | The direction toward the sun: from the time of day with `drive_sun_direction`, else the `sun` light's (it shines along its -Z, so this is its +Z). |
| `get_sun_transmittance(to_sun: Vector3, altitude_km: float = 0.0) -> Color` | The fraction of sunlight, per channel, that reaches a point `altitude_km` above the ground from the direction `to_sun` through this atmosphere; black when the planet is in the way. Worked out on the CPU (it's what `drive_sun_color` uses). |

| Constant | Value | Meaning |
| --- | --- | --- |
| `CLOUD_TYPE_CUSTOM` | 0 | The cloud properties as set. |
| `CLOUD_TYPE_CUMULUS` | 1 | Fair-weather heaps: flat bases about 1.5 km up, rounded tops, half the sky. |
| `CLOUD_TYPE_STRATOCUMULUS` | 2 | A low (about 1 km), thin layer of lumpy rolls covering most of the sky, with breaks of blue. |
| `CLOUD_TYPE_STRATUS` | 3 | A low, smooth gray sheet: an overcast day. |
| `CLOUD_TYPE_ALTOCUMULUS` | 4 | A thin mid-level (about 4 km) layer of small puffs. |
| `CLOUD_TYPE_ALTOSTRATUS` | 5 | A thin mid-level sheet, streaky and nearly unbroken. |
| `CLOUD_TYPE_CUMULONIMBUS` | 6 | Storm towers about 9 km tall with dark bases and spreading anvil tops. The tallest clouds cost the most to trace. |
| `CLOUD_TYPE_MAX` | 7 | The number of cloud types. |
| `CIRRUS_TYPE_CIRRUS` | 0 | Thin streaks stretched along the `wind`. |
| `CIRRUS_TYPE_CIRROCUMULUS` | 1 | Small puffs lined up in rows across the wind (a mackerel sky). Far off they blend into a thin, even layer. |
| `CIRRUS_TYPE_CIRROSTRATUS` | 2 | A thin, even veil with faint fibers that whitens the sky, with the 22 degree halo around the sun and the `moon`. |

### `PhysXMirror3D`

Inherits `Node3D`. A flat mirror drawn by a scene capture, provided by the PhysX module.

A mirror as Unreal's SceneCaptureComponent2D draws one: a second camera renders the world into a texture, and the mirror's glass shows it. It shows the real render, textures, normal maps, Godot's lights and shadows and everything drawn, characters included, at the cost of rendering what the mirror sees again. For reflections on curved or many smooth surfaces, or a cheaper view of a character in a mirror, see `PXTGI3D`'s traced reflections and its `pxtgi_traced` tag. The glass is a rectangle of `size` in the node's local XY plane, facing its +Z; the node draws it. Place the node on the mirror's surface (or a little in front of the mesh it replaces).

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `cull_mask` | `int` | `1048575` | The render layers the mirror shows (the glass's own layers are always left out). Leave a layer out to keep what's on it out of the mirror. |
| `far` | `float` | `0.0` | How far the mirror shows, in meters from the mirrored eye. `0` takes the viewing camera's `Camera3D.far`. A shorter distance draws less. |
| `gi` | `bool` | `true` | With a `PXTGI3D` in the scene, the capture is lit by PXTGI as the room is (bounce light, emissive light). Off, it has direct light only and PXTGI doesn't run for it: much cheaper, but what the room's bounce light lights reads dark in the... |
| `glass_layers` | `int` | `524288` | The render layers the glass is drawn on. The capture leaves them out (it would see itself), so keep other things off them. |
| `lod_threshold` | `float` | `1.0` | The capture's `Viewport.mesh_lod_threshold`: higher draws coarser mesh LODs in the mirror, for less cost. |
| `material` | `Material` |  | The glass's material, instead of the default (the capture, unshaded). A `ShaderMaterial` is given the capture as its `mirror_texture` sampler uniform: sample it at `vec2(1.0 - UV.x, UV.y)` (see `get_mirror_texture`). |
| `max_resolution` | `int` | `1024` | The most pixels high the capture is, whatever `resolution_scale` gives. |
| `resolution_scale` | `float` | `0.5` | The capture's height as a share of the viewing camera's viewport height (its width follows the glass's shape). `1` is about as sharp as the screen for a mirror that fills the view; smaller ones look the same at lower values. |
| `size` | `Vector2` | `Vector2(2, 2)` | The glass's width and height, in the node's local units. |
| `update_interval` | `int` | `1` | Render the capture every this many frames (between them the glass keeps the last one): cheaper, but what moves in the mirror lags. `1`: every frame. |
| `update_mode` | `PhysXMirror3D.UpdateMode` | `0` | When the capture renders. |

| Method | What it does |
| --- | --- |
| `get_mirror_texture() -> ViewportTexture` | The capture's texture (linear HDR), as the glass shows it: the mirror view seen from behind the glass, so flipped left to right relative to the glass's UV (`vec2(1.0 - UV.x, UV.y)`). `null` in the editor. |

| Constant | Value | Meaning |
| --- | --- | --- |
| `UPDATE_WHEN_VISIBLE` | 0 | Only while the glass is in the viewing camera's frustum and seen from its front. |
| `UPDATE_ALWAYS` | 1 | Whenever the glass is seen from its front, in the frustum or not (for a texture used elsewhere too, see `get_mirror_texture`). |

### `PXTGI3D`

Inherits `Node3D`. Real-time global illumination traced against the physics shapes (PXTGI), provided by the PhysX module.

Adds bounce light to the whole scene, every frame, with nothing to bake: light from the sun, `OmniLight3D`s, `SpotLight3D`s and emissive surfaces bounces off what it reaches and colors what is around it, and moving objects take part as they move. Add one node to a scene; where it sits does not matter. Each visible surface sends rays out. A ray first follows what is on screen; where it leaves the screen or passes behind what the screen shows, it continues against the scene's collision shapes (`CollisionShape3D`s of every physics body, static ones included), which stand in for the geometry. So walls, floors and objects only bounce light off-screen if they have collision shapes; a body's colour is taken from its `MeshInstance3D`'s material.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `debug` | `int` | `0` | Shows one stage of the work instead of the lit scene, to see what each adds. `0` is off (the normal result). |
| `debug_point` | `Vector2` | `Vector2(0.5, 0.5)` | Where on the screen the `debug_view`'s rays are drawn from, as a fraction of its width and height (`Vector2(0.5, 0.5)`: its center). |
| `debug_view` | `int` | `0` | Draws what PXTGI traces over the view (walls included), to see where its light comes from: on the screen in a running game, as lines in the scene in the editor. `0` is off. |
| `emissive_candidates` | `int` | `6` | How many emissives (and points on them) each traced point weighs, from `1` to `16`, before spending its one shadow ray on the one likely to light it most. |
| `intensity` | `float` | `1.0` | How strong the bounce light is: `1.0` is physically based; higher brightens it artistically. |
| `max_distance` | `float` | `8.0` | How far, in meters, rays follow what is on screen before continuing against the collision shapes. |
| `multi_bounce` | `bool` | `true` | If `true`, light bounces more than once: surfaces lit by bounce light pass some of it on, filling dark corners and enclosed spaces. If `false`, one bounce only, which is darker. |
| `rays_per_texel` | `int` | `4` | Rays each traced point sends per frame, from `1` to `4`. More rays settle faster and flicker less when the camera or the lights move, at about proportional cost. `2` suits most daylight scenes; |
| `reflection_mode` | `int` | `2` | Reflections on surfaces smoother than `reflection_roughness_cutoff`: `0` leaves them to Godot (reflection probes, sky, screen-space reflection); `1` traces them on screen; |
| `reflection_roughness_cutoff` | `float` | `0.5` | Surfaces below this roughness get traced reflections (`reflection_mode`); rougher ones keep Godot's own reflection (reflection probes, sky). |
| `world_ray_distance` | `float` | `30.0` | How far, in meters, rays go against the collision shapes. Shorter is cheaper in large, cluttered scenes, but light from surfaces further than this is not bounced (it falls back to the environment's ambient light). |

| Method | What it does |
| --- | --- |
| `get_debug_rays() -> Dictionary[]` | With `debug_view` on Rays, the latest frame's rays of the surface point at `debug_point`, each a `Dictionary`: `from` and `to` (world positions), `kind` (how it ended: `0` a surface on screen, `1` a collision shape, `2` it left the scene,... |
| `get_debug_stats() -> Dictionary` | With `debug_view` on Stats, the latest frame's counters over the whole view: `rays` and `ray_hit_fraction` (this frame's rays and the share that hit something), `nan_texels` (texels whose result was discarded), `texels`,... |
| `reset_history(cache: bool = false) -> void` | Drops what PXTGI has accumulated over past frames on every view, as at a camera cut or a teleport: the next frames start over from their own rays (noisy for a moment) instead of carrying light from where the camera was. |

### `PXTGIEmissionMeter`

Inherits `RefCounted`. Measures how brightly materials glow and what share of light they reflect, for `PXTGI3D`'s `pxtgi_emission` and `pxtgi_albedo` tags.

`PXTGI3D` can't read a `ShaderMaterial`'s glow or colors, nor the colors of a `BaseMaterial3D`'s albedo texture: such a material needs a `pxtgi_emission` and / or `pxtgi_albedo` `Color` in its metadata for the light it gives off and bounces off screen. This measures what a material actually draws: each material on a tile of one HDR viewport, first with no lights and no environment light, at a known exposure, then under an even white ambient light, then in a white sky's reflections. The results include everything the shader does (textures, tints, any multiplier it hides), so they're the values the tags should have. The editor's **Measure Materials** tool, on the `PXTGI3D` inspector, uses it. Each material's glow is read several times over about half a second: it's the mean of those readings, and one that changes over time (animated by `TIME`) is flagged.

| Method | What it does |
| --- | --- |
| `static albedo_tag(albedo: Color) -> Color` | The `pxtgi_albedo` `Color` that stands for a measured (linear) `albedo`: sRGB encoded, as `PXTGI3D` reads it. |
| `static emission_tag(glow: Color) -> Color` | The `pxtgi_emission` `Color` that stands for a measured (linear) `glow`: sRGB encoded, as `PXTGI3D` reads it. |
| `static find_untagged(root: Node) -> Dictionary` | The `ShaderMaterial`s used under `root` (itself included) that `PXTGI3D` can't read a glow from: with no `pxtgi_emission` on the material or on the `MeshInstance3D` using it. Each maps to an `Array` of the `MeshInstance3D`s using it. |
| `static find_untagged_albedo(root: Node) -> Dictionary` | The materials used under `root` (itself included) whose albedo `PXTGI3D` can't read in full and that have no `pxtgi_albedo`: `ShaderMaterial`s, and `BaseMaterial3D`s with an albedo texture (PXTGI reads their color, not the texture's). |
| `is_measuring() -> bool` | Whether a `measure` is still running. |
| `measure(materials: Material[]) -> int` | Starts measuring `materials` (any kind of `Material`); `finished` gives the results. Needs a running `SceneTree`, with a window: it draws. Returns `ERR_BUSY` while a measuring is running. |

| Signal | When it fires |
| --- | --- |
| `finished(results: Array)` | The measurements, one `Dictionary` for each material in the order given: `material`, `glow` (a linear `Color`), `luminance` (its brightness), `changes` (whether it changed while being read) and... |

<!-- physx-reference:end -->
