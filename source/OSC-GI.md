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

## Known limits (short list)

- Specular bounces inside the cache are not done yet.
- MultiMesh instances have no surface islands yet (stress scenes score lower).
- Island data is not saved between sessions.
- No software tracing; it needs hardware ray queries.

The module's own docs (`modules/osc_gi/docs/`) hold the full design, decisions, benchmarks and limits.
You can switch the whole module off at build time with `module_osc_gi_enabled=no`.
