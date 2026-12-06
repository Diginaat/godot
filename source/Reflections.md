# Reflections

The fork improves reflections in three ways: better **reflection probes**, exact **planar reflections** for mirrors and
floors, and **automatic reflections** when you use a [[DDGI Global Illumination|DDGIVolume]]. All of it is Forward+ only.
It does not need ray tracing hardware or a specific GPU vendor.

## Reflection probes (improved)

Use `ReflectionProbe` nodes as usual. What changed:

- **Update budget.** Probes are captured face by face, a few faces per frame in total
  (`probe_update_faces_per_frame`, default 2). A probe appears once all six faces are done. No more single-frame hitches
  when a probe is created.
- **Smart priority.** New, moved and changed probes go first.
- **On-demand memory.** The reflection atlas starts small and grows only when needed.
- **DDGI normalization.** With DDGI, a probe's reflection is scaled by the current DDGI light at the pixel, so reflections
  follow light changes even when the probe was captured only once.

## PlanarReflector3D: mirrors and glossy floors

A `PlanarReflector3D` gives an **exact** mirror image of the screen across a flat rectangle, by projecting pixels. It is
the right tool for mirrors, polished floors and calm water.

**How to use.** Add the node on a flat reflective surface. Its X and Z axes span the rectangle. Its Y axis points to the
reflected side (rotate 90 degrees around X for a wall mirror). The surface material decides how reflective it is.

| Property | Default | Meaning |
| --- | --- | --- |
| `size` | 10 x 10 m | The rectangle |
| `intensity` | 1.0 | How strongly it replaces probes, SSR and sky |
| `roughness_cutoff` | 0.4 | Rougher surfaces keep the probe or sky reflection |
| `normal_distortion` | 0.0 | How much normal maps and waves bend the reflection (water: 0.2 to 0.5) |
| `thickness` | 0.05 m | How far from the plane still counts as the surface (for waves) |
| `layers` | 1 | Render layers it applies to |

### The mirror pass

A mirror faces the camera, so it must show what is **behind** the camera, which is off screen. The **mirror pass**
(`planar_mirror_render`, on by default) renders the scene again from the reflected camera for the mirror that covers most of
the screen. A mirror seen up close shows the room behind you, live, with shadows.

Other mirrors use probes. With a `DDGIVolume`, `auto_mirror_probes` can place a probe in front of each one.

## Automatic reflections with DDGIVolume

With a `DDGIVolume`, reflections need no setup. `auto_reflections` (on by default) creates them for you. Nothing is added
to the scene file.

| Property | Default | What it does |
| --- | --- | --- |
| `auto_reflection_probe` | on | One box-projected probe for the whole volume |
| `auto_reflection_probe_realtime` | off | Recapture continuously (about 0.8 ms at 1080p), so moving objects show up |
| `auto_planar_reflections` | on | Planar reflectors on large flat, glossy surfaces |
| `auto_planar_max_roughness` | 0.3 | Floors and water up to this roughness get a reflector. Raise it for wet floors |
| `auto_planar_mirror_max_roughness` | 0.02 | Only near-perfect upright mirrors get one |
| `auto_planar_min_area` | 2 m2 | Ignore smaller surfaces |
| `auto_mirror_probes` | off | A probe in front of each upright mirror |
| `auto_reflection_resolution` | project setting | Probe resolution (128 to 2048) |

## Every reflection setting

Under `rendering/global_illumination/reflections/`:

| Setting | Default | What it does |
| --- | --- | --- |
| `probes_enabled` | on | Off stops all probe updates and use (cheap for weak GPUs). Surfaces get the sky and screen-space or planar reflections only |
| `probe_update_faces_per_frame` | 2 | The most cubemap faces rendered per frame for all probes together |
| `probe_capture_ddgi` | on | Probe captures are lit by DDGI's indirect light |
| `probe_ddgi_normalization` | 1.0 | Strength of the DDGI brightness correction of probe reflections (0 to 1) |
| `probe_normalization_max` | 4.0 | The most that correction may brighten a probe's reflection (1 to 16) |
| `ddgi_overrides_probe_ambient` | on | Where DDGI covers a surface, it keeps DDGI's light inside a probe set to Environment ambient, instead of the probe's blurred cubemap |
| `planar_enabled` | on | Planar reflectors work. About 0.35 ms at 1080p on an RTX 3060, with no second scene render |
| `planar_max_reflectors` | 4 | The most planar reflectors used per view (1 to 8): the nearest ones facing the camera |
| `planar_max_distance` | 0 (no limit) | Reflectors farther than this use probes and sky instead |
| `planar_resolution` | Full | Full is sharp (mirrors). Half costs about a third and uses a quarter of the memory (water, wet floors) |
| `planar_mirror_render` | All Reflectors | Renders the scene again from the reflected camera for the mirror that needs it most. Options: Disabled, Upright Reflectors (mirrors and walls only), All Reflectors |
| `planar_mirror_scale` | 0.5 | Resolution of the mirror render relative to the 3D resolution (0.25 to 1.0) |
| `planar_mirror_max_distance` | 0 (no limit) | Objects lying farther behind the mirror than this are left out of the mirror render |

## Project settings

Under `rendering/global_illumination/reflections/`: `probes_enabled`, `probe_update_faces_per_frame`,
`probe_ddgi_normalization`, `planar_enabled`, `planar_max_distance`, `planar_mirror_max_distance`, `planar_mirror_render`,
`planar_resolution`, `planar_max_reflectors`.

## Which one should I use?

| Situation | Use |
| --- | --- |
| Mirror in a bathroom | `PlanarReflector3D` (mirror pass handles the room behind you) |
| Polished floor | `PlanarReflector3D`, or automatic reflections with DDGI |
| Pond or lake | `PlanarReflector3D` with `normal_distortion` 0.2 to 0.5 and a transparent material |
| Shiny metal objects, general ambient reflections | `ReflectionProbe` |
| You already use DDGI | Leave automatic reflections on |
