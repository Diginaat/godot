# DDGI Global Illumination

**DDGI** (dynamic diffuse global illumination) is ray traced **bounce light** for the normal Forward+ renderer.

Without GI, the sky lights every surface the same, even inside a closed house. With DDGI, light comes in through the
window, bounces off the sunlit floor, and a red wall tints the ceiling next to it.

It is the fast, game-friendly cousin of the [[Path Tracing and DLSS|path tracer]]: you get ray traced indirect light at a
fraction of the cost.

## Before and after

Same frames, rendered with no GI, with DDGI, and with DDGI plus DLSS Quality (Forward+, Vulkan, 1280x720, RTX 3060). Each row
shares one exposure.

| No GI | DDGI | DDGI + screen-space effects + DLSS Quality |
| --- | --- | --- |
| ![Street, no GI](images/ddgi/outdoor_off.jpg) | ![Street, DDGI](images/ddgi/outdoor_ddgi.jpg) | ![Street, DDGI and DLSS](images/ddgi/outdoor_ddgi_fx_dlss.jpg) |
| ![House lit by one window, no GI](images/ddgi/interior_off.jpg) | ![House lit by one window, DDGI](images/ddgi/interior_ddgi.jpg) | ![House, DDGI and DLSS](images/ddgi/interior_ddgi_fx_dlss.jpg) |
| ![Color bleeding room, no GI](images/ddgi/room_off.jpg) | ![Color bleeding room, DDGI](images/ddgi/room_ddgi.jpg) | ![Room, DDGI and DLSS](images/ddgi/room_ddgi_fx_dlss.jpg) |

Row 1 is a street in sun and sky. Row 2 is a closed house lit only through one window. Row 3 is the classic color bleeding test room:
the red and green walls tint the floor and ceiling.

An overgrown train station under an open roof: without GI the covered platforms are as bright as the sunlit tracks. With DDGI they
fall into shade.

| No GI | DDGI |
| --- | --- |
| ![Station, no GI](images/ddgi/station_off.jpg) | ![Station, DDGI](images/ddgi/station_ddgi.jpg) |

## How it works, in plain words

DDGI fills the scene with a grid of invisible **probes**. Each frame, a budget of probes shoots rays with hardware ray
tracing and remembers the light that arrives from every direction, plus how far the nearest wall is (so light does not
leak through walls). Surfaces then read the probes around them. Lights, emissive materials, sky and geometry can change
at runtime, and the probes follow within a few frames.

## When to use it

- Interiors, caves and tunnels that look flat or wrongly bright.
- Scenes with moving lights, day and night, or weather.
- Any time you want indirect light without baking lightmaps.

**Not needed** for tiny scenes that are fully lit by the sun, or if your target hardware has no ray tracing (use a
**baked** volume then, see below).

## Quick start

1. Use **Forward+** and **Vulkan**.
2. Add a `WorldEnvironment` with an `Environment`.
3. Add a **`DDGIVolume`** node (Add Node > DDGIVolume). Use one per scene.
4. Resize it with the box gizmo so it covers your play area. Or turn on `infinite_world` to follow the camera.
5. Pick a quality: Project Settings > Rendering > Global Illumination > DDGI > **Quality**
   (Low, Medium, High, Ultra, Custom).

That is all. Reflections are set up automatically too, see [[Reflections]].

## The `DDGIVolume` node

| Property | Default | What it does |
| --- | --- | --- |
| `enabled` | on | Turns DDGI on or off |
| `size` | 24 x 12 x 24 m | The box filled with probes |
| `probe_count` | 25 x 13 x 25 | Probes per axis in each cascade (2 to 64). Linked to `size` |
| `probe_spacing` | 1 m | Distance between probes in the finest grid |
| `cascades` | 3 | Nested grids, each with twice the spacing of the one before |
| `infinite_world` | off | The grids follow the camera, so any area works. Cannot be baked |
| `bounce_energy` | 1.0 | How strongly light carries from bounce to bounce (0 to 2). Above 1 brightens dark rooms |
| `realtime_updates` | off | Update every probe every frame. Smoother light changes, more GPU time |
| `bake_mode` | Dynamic | Dynamic, Baked, or Baked + Dynamic (see below) |
| `energy`, `normal_bias`, `view_bias`, `hysteresis` | | Brightness, leak control, temporal smoothing |
| `probe_relocation`, `probe_classification` | | Move probes out of walls; skip probes inside geometry |
| `debug_mode` | Disabled | Views for indirect light, probe data, update priority, cascades |

Rotation and scale are ignored (the grid always lines up with the world). A configuration warning tells you when the
renderer, driver or GPU cannot run DDGI. A `WorldEnvironment` is still required.

## Quality presets

| Preset | Rays per probe | Probes per frame | Use for |
| --- | --- | --- | --- |
| Low | 128 | 512 | Weak GPUs |
| Medium | 128 | 2048 | Default choice |
| High | 192 | 4096 | Good GPUs |
| Ultra | 256 | 8192 | Screenshots, strong GPUs |

You can change it at runtime with `ProjectSettings.set_setting()`. Set `gpu_time_budget_ms` to make DDGI lower its work
automatically to stay inside a time budget.

## All the DDGI project settings

Under `rendering/global_illumination/ddgi/`:

| Setting | Default | What it does |
| --- | --- | --- |
| `quality` | Medium | The preset: Low, Medium, High, Ultra or Custom |
| `custom_rays_per_probe`, `custom_probes_per_frame` | 128, 2048 | For Custom: rays per probe update and probes traced per frame (64 to 16,384). More probes per frame means faster reaction. Cost grows in a straight line |
| `custom_irradiance_texels`, `custom_distance_texels` | 6, 14 | For Custom: resolution of each probe's light map and distance (visibility) map. Higher distance gives sharper indirect shadows and fewer leaks |
| `apply_resolution` | 1/4 (4x4 blocks) | How often surfaces look up the probes: Full is per pixel, and the lower settings (1/2, 1/4, 1/8) do it once per 2x2, 4x4 or 8x8 block of pixels, which is cheaper |
| `brightness_clamp` | 0.1 | Limits how much one update may change a probe in a static scene, against flicker |
| `gpu_time_budget_ms` | 0 (off) | When above 0, DDGI lowers its probes per frame to stay within this GPU time |
| `adaptive_budget` | on | Stops spending the whole budget once the light has settled |
| `light_transition_time` | 0.2 s | How long surfaces take to fade to a probe's new light |
| `realtime_rays_per_probe` | 64 | Rays per probe per frame when `realtime_updates` is on |
| `emissive_lights` | on | Emissive surfaces light their surroundings directly, with a ray traced shadow |

**Debug views** (`debug_mode`): indirect light, probe irradiance, probe distance, probe states, probe update priority, and cascades.

## Baked probe data

`DDGIProbeData` is the resource a bake saves. It holds every probe's light and distance, their offsets and states, and the layout they were baked for (cascades, grid, spacing, center). It is only
used while it still fits the volume, so moving or resizing the volume, or changing spacing or cascades, needs a new bake. The map resolution comes from the quality setting at bake time.

## Baking: finished light with no ray tracing

Select the volume and press **Bake DDGI** in the 3D toolbar, or call `DDGIVolume.bake()`. The bake runs on the GPU and
usually takes a second or two. It produces a `DDGIProbeData` resource.

| Bake mode | At runtime | Use it for |
| --- | --- | --- |
| Dynamic | Ignores the bake and traces live | Changing lights |
| Baked | Samples only the baked probes. No rays, no noise, no cost | Static scenes, D3D12, GPUs without ray tracing |
| Baked + Dynamic | Starts from the bake, then keeps updating | No dark first seconds, plus live changes |

If you move or resize the volume, or change its spacing or cascades, the bake becomes invalid and you must bake again.
Changing `bounce_energy` also needs a re-bake.

## Good to know

- **Moving objects** are lit without smears or noise, for any shape.
- **Dark interiors**: caves and tunnels get no sky light or sky reflections.
- **Smooth light changes** (weather, day and night): `light_transition_time` (0.2 s) controls how fast surfaces fade to new
  light. `adaptive_budget` saves work once probes settle.
- **Emissive surfaces** light pixels directly (`emissive_lights`), with a ray traced shadow.
- **Volumetric fog** is lit by DDGI too.
- Works well together with SSAO, SSIL, SSR and DLSS.
- **Licensing:** this is an independent implementation written from the published papers. No NVIDIA RTXGI SDK code is used,
  so the fork stays MIT.

## Troubleshooting

| Symptom | Try |
| --- | --- |
| Nothing happens | Check the `DDGIVolume` configuration warnings: renderer, driver, GPU |
| Flicker or blotches | Raise quality; set `realtime_updates`; use a baked volume for static scenes |
| Light leaks through thin walls | Lower `probe_spacing`; raise `normal_bias` |
| Too dark indoors | Raise `bounce_energy`; check exposure ([[Color and Tonemapping]]) |
| Cost too high | Lower quality; set `gpu_time_budget_ms`; use Baked |

More: `DDGI.md` in the repository has the full design notes, measurements and findings log.
