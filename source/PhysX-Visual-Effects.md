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
