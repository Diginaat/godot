# OSC-GI implementation status

Last updated 2026-11-30. Branch `dev-scgi`, started from `dev` at
`04212e1898`.

OSC-GI renders nothing yet. What exists is the CPU foundation and the
renderer hook the GPU passes will use.

| Area | State | Where | Tested |
| --- | --- | --- | --- |
| Module skeleton, builds with the engine | Built | `config.py`, `SCsub`, `register_types.*` | Editor build; `module_osc_gi_enabled=no` build (Phase 1b) |
| Project settings and presets | Built, read per view by the provider | `core/osc_gi_settings.*` | Unit test |
| Capability check (ray query, buffer device address) | Built, run on first enabled view | `core/osc_gi_capabilities.*` | On/off run (TESTING.md) |
| Reference constants of the paper | Built | `core/osc_gi_types.h` | - |
| Equal-area 8 x 8 hemisphere mapping, tangent frames | Built | `core/radiance_hemisphere.h` | Unit tests |
| SH projection and irradiance (exact texel integrals) | Built | `core/radiance_hemisphere.h` | Unit tests |
| Block pool, generations, eviction, keys, directory (CPU model) | Built | `cache/cache_block_pool.*` | Unit tests |
| Surface islands, triangle ID grid (mip bias -2), both mappings | Built | `geometry/surface_islands.*` | Unit tests |
| Renderer hook (`RenderGIProviderRD`), asked before DDGI | Built (Phase 1b) | `servers/rendering/renderer_rd/render_gi_provider_rd.*`, `render_forward_clustered.cpp` | On/off run |
| `Environment.osc_gi_enabled` through RenderingServer | Built (Phase 1b) | `scene/resources/environment.*`, server layers | On/off run |
| Provider: per-view state created when on, freed when off; never takes the view yet | Built (Phase 1b) | `rendering/osc_gi_renderer.*` | On/off run |
| Editor UI beyond the Environment property | Planned | - | - |
| Island cache on worker threads, serialization | Planned, Phase 2 | - | - |
| GPU hash table, allocation, eviction | Planned, Phase 3 | - | - |
| Visibility, primary and secondary updates | Planned, Phase 4 | - | - |
| Multi-bounce, temporal and spatial filters | Planned, Phase 5 | - | - |
| ReSTIR DI, emissive sampling | Planned, Phase 6 | - | - |
| Reflections | Planned, Phase 7 | - | - |
| World-space fallback | Proposed (D5) | DESIGN_DECISIONS.md | - |
| Dynamic geometry, streaming, foliage | Planned, Phase 8 | - | - |
| Software tracing | Phase 10, only if justified | - | - |

No performance or image-quality numbers exist yet: BENCHMARKS.md lists
what will be measured.

Next step: Phase 2, the island cache per mesh on worker threads and the
island and triangle ID debug views.
