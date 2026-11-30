# OSC-GI benchmarks

## 2026-11-30, first version (Phase 5 build)

RTX 5070, Vulkan, DDGI test project, commit after 5131347686 (bilinear
resolve and cache-space filter added), Medium settings, one run each.

| Measure | OSC-GI | DDGI (Medium) |
| --- | --- | --- |
| Interior 1080p, mean_linear | 0.0125 | 0.0124 |
| Interior 1080p, flicker_std (600 + 60 frames) | 0.064 | 0.028 |
| Room 1080p, total GPU ms | 1.836 | 1.451 (DDGI passes 0.562) |
| Room 1080p, OSC-GI passes (estimate: total minus non-GI work) | about 0.95 ms | - |
| VRAM (process) | 449.8 MB | 303.0 MB |

Brightness matches DDGI; flicker is 2.3x DDGI's; cost about 1.7x DDGI's
passes. One run only: repeat before relying on it.

Earlier: no results. Results go here with their conditions: GPU, driver,
resolution, commit, scene, settings, frames, runs.

Baseline to record before Phase 4 (same scenes, same cameras): GI off,
SDFGI, DDGI Low/Medium/High, and the path tracer reference, using the
DDGI test project (`misc/ddgi_test_project`) views `room` and `interior`.
