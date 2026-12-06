# OSC-GI (experimental)

> **Experimental.** OSC-GI is still in development. It renders and is measured against the path tracer, but its
> settings, quality and performance may change, and it has known limits. Do not rely on it for a shipping game yet.
> For production use, pick [[DDGI Global Illumination]].

**OSC-GI** is "on-surface radiance cache" global illumination, based on the 2024 paper
*Radiance Caching with On-Surface Caches for Real-Time Global Illumination* (Tatzgern et al.).

## The idea

DDGI stores light in a grid of probes in the air. OSC-GI stores light **on the surfaces of meshes** instead. Two caches
work together:

- **Primary entries** store the light arriving at visible surfaces.
- **Secondary entries** store the light leaving surfaces that rays hit, so rays can bounce again cheaply.

The goal is multi-bounce diffuse light and glossy reflections **without the light leaks of probe grids** and without
screen-space tricks.

## What works today

- Multi-bounce diffuse GI.
- Sharp, glossy and rough reflections.
- Emissive surfaces as lights.
- Moving objects.
- A world-space fallback for places without surface data.
- Textured and alpha-tested ray hits.
- Adaptive quality with a GPU time budget.

Measured against the path tracer (128 samples per pixel): about 31 to 41 dB in the test views, at 0.9 to 1.5 ms at 1080p on
an RTX 5070.

## How to turn it on

Needs Forward+ on **Vulkan** with ray queries and buffer device addresses. Elsewhere it stays off and a
`WorldEnvironment` warning explains why.

1. Project Settings > Rendering > Global Illumination > **OSC GI** > **Enabled**.
2. In your `Environment`, turn on **OSC GI > Enabled** (`osc_gi_enabled`).

Both are **off by default**.

Main settings live under `rendering/global_illumination/osc_gi/`:

| Setting | Meaning |
| --- | --- |
| `quality` | Preset (with `custom_*` values for Custom) |
| `diffuse`, `glossy_reflections`, `sharp_reflections` | Choose which parts run |
| `emissive_lighting` | Emissive surfaces act as lights |
| `world_space_fallback` | Use a world grid where surfaces have no cache |
| `adaptive_quality`, `gpu_time_budget_ms` | Keep GPU time under a limit |
| `debug_view` | Inspect islands, entries and triangles |

## Every OSC-GI setting

Under `rendering/global_illumination/osc_gi/`. The `custom_*` values only apply when `quality` is **Custom**.

| Setting | Default | What it does |
| --- | --- | --- |
| `enabled` | off | Turns OSC-GI on where supported (Forward+ on Vulkan with ray queries) |
| `quality` | Medium | Low, Medium, High, Ultra or Custom. Higher presets use smaller cache entries, more rays and more memory, and reach farther |
| `diffuse` | on | Provide diffuse indirect light |
| `glossy_reflections` | on | Rough and moderately glossy surfaces take reflections from the cached light. Low quality turns this off |
| `sharp_reflections` | off | Smooth surfaces trace their own reflection rays. Used by High, Ultra and Custom |
| `emissive_lighting` | on | Emissive materials light their surroundings |
| `world_space_fallback` | on | A coarse world-space light cache fills in where no surface entry exists yet, beyond the GI distance, and on fine geometry like foliage |
| `foliage_world_grid` | off | Alpha-tested surfaces (leaves, grass cards, fences) take their light from the coarse world cache instead of their own entries |
| `gpu_time_budget_ms` | 0 (no target) | The GPU time per frame OSC-GI aims for |
| `adaptive_quality` | on | With a time budget above 0, OSC-GI lowers how many entries it updates per frame (down to a quarter) to stay inside it |
| `debug_view` | off | Shows the cache layout instead of the light: **Islands** colors each surface island, **Cache Entries** colors each entry (dark where none could be allocated) |
| `custom_gi_distance` | 100 m | How far from the camera entries are created |
| `custom_primary_mip_bias` | 2.5 | Entry size on visible surfaces: about 2 to this power pixels per side. Lower is sharper and costs more |
| `custom_secondary_surface_size` | 0.3 m | Side length of an entry on surfaces that rays hit |
| `custom_secondary_rays` | 32 | Rays per updated entry on surfaces that rays hit |
| `custom_diffuse_history` | 8 | Most frames of temporal accumulation for diffuse light. Lower reacts faster but is noisier |
| `custom_invalidation_sensitivity` | 1.0 | How strongly light and geometry changes shorten the history. 0 never shortens it |
| `custom_spatial_filter_radius` | 2 | Radius, in entries, of the filter that smooths each surface island |
| `custom_reflection_roughness_threshold` | 0.2 | Below this roughness reflections trace their own rays. Above it they use the cached light |
| `custom_cache_memory_budget_mib` | 192 | Upper bound of cache memory. When full, the least recently used blocks are freed |
| `custom_cache_lifetime_frames` | 64 | Frames an unused block lives before it is freed |

## Known limits (short list)

- Specular bounces inside the cache are not done yet.
- MultiMesh instances have no surface islands yet (stress scenes score lower).
- Island data is not saved between sessions.
- No software tracing; it needs hardware ray queries.

The module's own docs (`modules/osc_gi/docs/`) hold the full design, decisions, benchmarks and limits.
You can switch the whole module off at build time with `module_osc_gi_enabled=no`.
