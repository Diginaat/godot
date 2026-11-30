# OSC-GI: on-surface radiance cache global illumination

An optional global illumination module for this Godot fork, based on
"Radiance Caching with On-Surface Caches for Real-Time Global
Illumination" (Tatzgern et al. 2024, https://doi.org/10.1145/3675382):
two directional radiance caches stored on the surfaces of meshes, one for
light arriving at visible surfaces, one for light leaving surfaces that
rays hit. It aims at multi-bounce diffuse GI and glossy reflections
without the light leaks of probe grids and without screen-space
reprojection.

**State: in development, renders.** Multi-bounce diffuse GI, glossy
and sharp reflections, emissive surfaces as lights, moving objects, a
world-space fallback, textured and alpha-tested ray hits. Measured
against the path tracer (the quality target): 31 to 41 dB in the test
views, 0.9 to 1.5 ms at 1080p on an RTX 5070 (BENCHMARKS.md). See
[IMPLEMENTATION_STATUS.md](IMPLEMENTATION_STATUS.md) and
[LIMITATIONS.md](LIMITATIONS.md).

To use it: turn on Project Settings > Rendering > Global Illumination >
OSC GI > Enabled and the Environment's OSC GI > Enabled, with Forward+
on Vulkan and a GPU with ray tracing.

| Document | Content |
| --- | --- |
| [RESEARCH.md](RESEARCH.md) | Papers and systems studied, what is taken and why |
| [ARCHITECTURE.md](ARCHITECTURE.md) | Data model, renderer integration, frame pipeline |
| [ALGORITHMS.md](ALGORITHMS.md) | The math: mapping, SH, filters, sampling |
| [RENDER_PIPELINE.md](RENDER_PIPELINE.md) | Pass order and synchronization |
| [GPU_MEMORY_LAYOUT.md](GPU_MEMORY_LAYOUT.md) | Buffers and sizes |
| [DESIGN_DECISIONS.md](DESIGN_DECISIONS.md) | Decisions D1 to D17 |
| [ROADMAP.md](ROADMAP.md) | Phases |
| [IMPLEMENTATION_STATUS.md](IMPLEMENTATION_STATUS.md) | What exists |
| [PERFORMANCE.md](PERFORMANCE.md), [BENCHMARKS.md](BENCHMARKS.md) | Budgets and measurements |
| [TESTING.md](TESTING.md) | Tests and how to run them |
| [LIMITATIONS.md](LIMITATIONS.md) | Known limits |
| [LICENSE_NOTICES.md](LICENSE_NOTICES.md) | Licenses |
| [CHANGELOG.md](CHANGELOG.md), [RELEASE_NOTES.md](RELEASE_NOTES.md) | Changes, release notes |

Requirements: the Forward+ renderer on Vulkan with ray queries and
buffer device addresses. Elsewhere it stays off (WorldEnvironment shows
a configuration warning in the editor) and the other GI modes work as
before.

Settings: Project Settings > Rendering > Global Illumination > OSC GI
(`rendering/global_illumination/osc_gi/*`), off by default.
