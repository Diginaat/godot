# OSC-GI implementation status

Last updated 2026-11-30. Branch `dev-scgi`, started from `dev` at
`04212e1898`.

OSC-GI renders nothing yet. What exists is the CPU foundation the GPU
passes will be built on.

| Area | State | Where | Tested |
| --- | --- | --- | --- |
| Module skeleton, builds with the engine | Built | `config.py`, `SCsub`, `register_types.*` | Editor build |
| Project settings and presets | Built (not read by any renderer yet) | `core/osc_gi_settings.*` | Unit test |
| Capability check (ray query, buffer device address) | Built (not called yet) | `core/osc_gi_capabilities.*` | Not yet (needs a device) |
| Reference constants of the paper | Built | `core/osc_gi_types.h` | - |
| Equal-area 8 x 8 hemisphere mapping, tangent frames | Built | `core/radiance_hemisphere.h` | Unit tests |
| SH projection and irradiance | Built | `core/radiance_hemisphere.h` | Unit tests |
| Block pool, generations, eviction, keys, directory (CPU model) | Built | `cache/cache_block_pool.*` | Unit tests |
| Surface islands, triangle ID grid (mip bias -2), both mappings | Built | `geometry/surface_islands.*` | Unit tests |
| Renderer hook (GI provider) | Planned, Phase 1b | ARCHITECTURE.md | - |
| Environment toggle, editor UI | Planned | - | - |
| Island cache on worker threads, serialization | Planned, Phase 2 | - | - |
| GPU hash table, allocation, eviction | Planned, Phase 3 | - | - |
| Visibility, primary and secondary updates | Planned, Phase 4 | - | - |
| Multi-bounce, temporal and spatial filters | Planned, Phase 5 | - | - |
| ReSTIR DI, emissive sampling | Planned, Phase 6 | - | - |
| Reflections | Planned, Phase 7 | - | - |
| World-space fallback | Proposed (D5) | DESIGN_DECISIONS.md | - |
| Dynamic geometry, streaming, foliage | Planned, Phase 8 | - | - |
| Software tracing | Phase 10, only if justified | - | - |

Unit tests: 17 cases pass (TESTING.md). Smoke tests pass with the module
in the build. No performance or image-quality numbers exist yet:
BENCHMARKS.md lists what will be measured.

Next step: Phase 1b, the GI provider hook in Forward+ and the
Environment toggle, then Phase 2 (island cache on worker threads and the
island debug view).
