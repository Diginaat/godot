# Contact shadows from all lights

Screen-space contact shadows catch the small shadows that shadow maps
miss: where objects touch the ground, in crevices, under thin parts. In
CRYENGINE, screen-space directional occlusion has this role, for all
lights. Stock Godot ran its contact shadow pass (Forward+ only) for
directional lights alone. This fork runs the same pass for omni, spot and
area lights too.

## Method

The pass is Godot's existing implementation of the Bend Studio
screen-space shadow algorithm (Graham Aldridge, "Bend Studio's screen
space shadows", SIGGRAPH 2023 Advances course). Wave groups walk depth
buffer lines toward the light's screen position, and each pixel tests the
depth samples between it and the light. The algorithm handles three
cases:

- parallel rays (a light direction in the screen plane);
- converging rays (a light in front of the camera);
- diverging rays (a light behind it).

Stock Godot used only directional lights: the light's view-space
direction is projected with `w = 0`. For a positional light the fork
projects its view-space position with `w = 1` instead. The rays then
converge on the light's pixel, or diverge from it when the light is
behind the camera. Area lights use their center.

No code was copied. The change is an extension of Godot's own pass.

## How it fits the renderer

- **Which lights.** Omni, spot and area lights that have shadows on and
  `Light3D.shadow_contact_shadows_allow` on qualify. Of these, the 8
  whose range is nearest the camera are used: they are ranked by distance
  to the light minus its range. Each light costs one pass, so the limit
  bounds the cost. The list is built in
  `RenderForwardClustered::_pre_opaque_render`.
- **Where the result goes.** The pass writes one R8 layer per light in
  the same texture array the directional lights use (`RB_SSCS`). The
  positional layers follow the directional ones. The light's layer goes
  into `LightData.sscs_index` (the old padding after `shadow_opacity`),
  or `0xFFFFFFFF` when the light has none. `LightStorage` records each
  light's layer with a pass counter, so a light from an earlier frame or
  another viewport never reads a stale layer.
- **Shading.** In `light_process_omni`, `light_process_spot` and
  `light_process_area`, the shadow becomes
  `min(shadow_map, mix(1, contact, shadow_opacity))`. This is the same
  rule directional lights use, scaled by the light's shadow opacity. The
  lookup is compiled only into the Forward+ scene shader
  (`USE_POSITIONAL_CONTACT_SHADOWS`); Mobile shares the light code but
  does not define it.
- **Clipping.** A positional light lights only pixels inside its range
  sphere. The CPU projects the corners of the sphere's bounding box to a
  screen rectangle; with a corner at or behind the camera plane, the
  rectangle is the whole screen. The dispatch then covers only the wave
  tiles that can write inside the rectangle, and groups whose 64-pixel
  run lies outside it exit at once. Every pixel the light can reach is
  still written.
- **Settings.** The existing ones: `contact_shadow/enabled`,
  `shadow_length` and `surface_thickness`, plus the light's
  `shadow_contact_shadows_blur`. The light properties are now shown for
  every light type.

## Validation

`misc/lighting_test_project`, `--view=contact`. The scene is five thin
pillars (5 × 40 × 5 cm) on a white floor. The view renders the floor in
four ways:

1. without the pillars;
2. with them, casting nothing;
3. casting shadow-map shadows only (the reference);
4. casting contact shadows only.

A fifth render disallows contact shadows on the lights.
`tools/contact_check.py` then classifies floor pixels darker than half
their unshadowed value, and prints three numbers:

- **precision:** the share of contact-shadowed pixels inside the
  shadow-map shadow;
- **recall:** the share of the shadow-map shadow they cover. Contact
  shadows reach only a short way from the pillar's foot, so recall
  measures reach, not error;
- **off:** contact-shadowed pixels with contact shadows disallowed.

Contact shadows are hard, because their rays run to the light's center.
So the reference uses hard shadows (`light_size = 0`).

```
godot --path misc/lighting_test_project -- --view=contact --light=omni --out=/path/prefix
python tools/contact_check.py /path/prefix          # add `multi` for --light=multi
```

| Light | Contact pixels | Precision | Recall | Disallowed |
| --- | --- | --- | --- | --- |
| Omni | 11 469 | 96.8 % | 63.7 % | 0 |
| Spot | 8 133 | 95.0 % | 85.1 % | 0 |
| Area | 9 899 | 96.4 % | 71.7 % | 0 |
| Directional (stock path) | 11 237 | 95.4 % | 74.4 % | 0 |
| Multi: red omni | 9 487 | 94.8 % | 58.9 % | 0 |
| Multi: green spot | 8 158 | 95.8 % | 67.1 % | 0 |
| Multi: blue directional | 11 237 | 95.4 % | 74.4 % | 0 |

- **Multi.** Multi lights the scene with a red omni, a green spot and a
  blue directional light at once, one light per color channel. Each
  channel shows that light's shadows only. If a light read another
  light's layer, its contact shadows would point the wrong way, and
  precision would collapse.
- **Precision.** The 3–5 % outside the reference sit at the pillars'
  feet, where the shadow map's bias shifts its shadow away from the
  pillar.
- **Directional.** The directional result matches the previous build
  except in 5 pixels. Two runs of the same build also differ in 5 pixels.
- **Range clip.** Range 1.6 (clip rectangle active) gives the same counts
  as range 6. Positional passes differ in about 580 pixels between runs
  of the same build; the clip changes no more than that.
- **Mobile.** Mobile builds and runs the scene, without contact shadows.

## Cost

RTX 3060, 2560 × 1440, `shadow_length` Medium, `--view=contact --perf=1`.
Contact shadows off and on alternate in one process, 12 rounds of 60
frames each.

| Case | Off | On | Per light |
| --- | --- | --- | --- |
| 1 directional light | 1.109 ms | 1.554 ms | 0.45 ms |
| 1 omni light, range covers the screen | 1.049 ms | 1.528 ms | 0.48 ms |
| 8 omni lights, range covers the screen | 3.218 ms | 6.695 ms | 0.43 ms |
| 8 omni lights, range 1.2 m | 1.279 ms | 3.680 ms | 0.30 ms |
| 8 omni lights, range 0.5 m | 0.799 ms | 1.938 ms | 0.14 ms |

A positional pass costs what a directional pass costs when the light
covers the screen. With smaller lights the cost falls with the area they
cover. What remains is the per-layer clear and the per-dispatch barrier.
With the Long length, one full-screen light costs about 0.65 ms. With
contact shadows off (the default), `--view=perf` against the atmosphere
build gave point lights 2.057 vs 2.050 ms and sized lights 4.155 vs
4.155 ms.

## Limits

- Forward+ only, as in stock Godot.
- At most 8 positional lights per view get contact shadows. The rest
  keep their shadow maps.
- The rays run to the light's center, so contact shadows stay hard for a
  large light. The shadow map gives the penumbra.
- Only what is in the depth buffer casts: geometry off screen or hidden
  behind other geometry does not.

## Found on the way: area-light shadows on coarse meshes

Area lights render their shadow map with a single paraboloid projection
straight from the vertices. Omni lights default to cube maps converted
afterwards. A paraboloid projection bends only the vertices: a large
triangle gets wrong depths in between. The test floor (two triangles,
20 m) then hid the pillars' shadows: only 275 shadowed pixels instead of
13 323. The cause is the soft-shadow blocker search, which takes the
floor's wrong depths for blockers. AreaLight3D's default `light_size`
(0.5) selects that soft path. The previous build behaves the same. A
floor subdivided 200 times fixes it, which shows the projection is the
cause. The test view subdivides its floor. Rendering area-light shadows
like omni cube shadows would fix it in the engine. That is an open item
in [IMPLEMENTATION_ROADMAP.md](IMPLEMENTATION_ROADMAP.md).
