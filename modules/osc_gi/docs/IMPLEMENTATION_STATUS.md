# OSC-GI implementation status

Last updated 2026-12-17 on `module/osc-gi`.

Shader/layout repair: all ten cache variants compile on Vulkan (RTX 3060).
`devtools/test/osc_gi_shaders.ps1` passes seven 180-frame runtime cases with API
validation: surface, grid-only, distance blend, fallback off, reflections off,
direct debug and single-bounce debug. Grid-only remains visibly cell-quantized;
this is not a temporal-stability or path-tracer quality acceptance result.

OSC-GI renders multi-bounce diffuse light (first version, 2026-11-30):
noisy, nearest-entry resolve, no spatial filter yet. See the table.

| Area | State | Where | Tested |
| --- | --- | --- | --- |
| Module skeleton, builds with the engine | Built | `config.py`, `SCsub`, `register_types.*` | Editor build; `module_osc_gi_enabled=no` build (Phase 1b) |
| Project settings and presets | Built, read per view by the provider | `core/osc_gi_settings.*` | Unit test |
| Capability check (ray query, buffer device address) | Built, run on first enabled view | `core/osc_gi_capabilities.*` | On/off run (TESTING.md) |
| Reference constants of the paper | Built | `core/osc_gi_types.h` | - |
| Equal-area 8 x 8 hemisphere mapping, tangent frames | Built | `core/radiance_hemisphere.h` | Unit tests |
| SH projection and irradiance (exact texel integrals) | Built | `core/radiance_hemisphere.h` | Unit tests |
| Block pool, generations, eviction, keys, directory (CPU model) | Built | `cache/cache_block_pool.*` | Unit tests |
| Surface islands, exact triangle lookup (per-cell lists, D8), min mip for huge triangles (D9), both mappings | Built | `geometry/surface_islands.*` | Unit tests |
| Mesh buffer decoding (float and compressed positions, 16/32-bit indices) | Built (Phase 2) | `geometry/mesh_surface_data.*` | Unit tests |
| Island cache: async readback, worker builds, invalidation, eviction, budgeted scan of visible meshes | Built (Phase 2) | `rendering/osc_gi_island_cache.*`, `rendering/osc_gi_renderer.cpp` | Test project runs (TESTING.md) |
| Renderer hook (`RenderGIProviderRD`), asked before DDGI | Built (Phase 1b) | `servers/rendering/renderer_rd/render_gi_provider_rd.*`, `render_forward_clustered.cpp` | On/off run |
| `Environment.osc_gi_enabled` through RenderingServer | Built (Phase 1b) | `scene/resources/environment.*`, server layers | On/off run |
| Provider: per-view state created when on, freed when off; never takes the view yet | Built (Phase 1b) | `rendering/osc_gi_renderer.*` | On/off run |
| Editor UI beyond the Environment property | Planned | - | - |
| Island serialization (import cache) | Planned | - | - |
| Island data on the GPU (surface and triangle records, per-frame geometry map) | Built (Phase 3) | `rendering/osc_gi_gpu_scene.*` | Debug views |
| Visibility by ray query (pixel -> surface, triangle, barycentrics, island coordinate) | Built (Phase 3) | `shaders/osc_gi_visibility.glsl` | Debug views |
| Debug views: islands, mip 0 entries, triangles (`osc_gi/debug_view`) | Built (Phase 3) | `rendering/osc_gi_renderer.cpp` | Screenshots in docs/images |
| Instance serials, TLAS geometry sources, RT scene handed to the provider | Built (Phase 3) | `renderer_geometry_instance.*`, `render_raytracing.*`, `render_forward_clustered_pt.cpp` | Debug views |
| GPU hash table (rebuilt each frame), block pool with free list, allocation from pixels and rays, eviction after the lifetime, update lists with the paper's rotating quarter | Built (Phase 3) | `shaders/osc_gi_cache.glsl` (EVICT, CLAMP, VISIBILITY), `rendering/osc_gi_cache.*` | Test project screenshots |
| Secondary entries: direct light from the scene's lights with shadow rays, cosine bounce rays into other secondary entries, emission and albedo from the material table (no textures yet), scratch + commit (no read-write race) | Built (Phase 4) | MODE_SECONDARY, MODE_COMMIT | Test project screenshots |
| Primary entries: one jittered ray per direction texel, radiance from secondary entries or the sky, temporal blend, SH with exact texel integrals | Built (Phase 4) | MODE_PRIMARY | Test project screenshots |
| Resolve: SH irradiance of the pixel's entry with its own normal | Built (Phase 4), nearest entry only | MODE_RESOLVE | Test project screenshots |
| Multi-bounce | Built (secondary entries sample each other) | MODE_SECONDARY | - |
| Bilinear resolve over the four nearest entries; cache-space SH filter (radius 2, normal check) | Built (Phase 5) | MODE_VISIBILITY, MODE_FILTER, MODE_RESOLVE | BENCHMARKS.md |
| Mip trilinear, parallax-corrected texel filter, angle error test | Planned | - | - |
| Light importance sampling (all lights, up to 64), emissive meshes as lights without double counting, exposure-normalized emission (no ReSTIR reservoirs, D11) | Built (Phase 6) | MODE_SECONDARY | BENCHMARKS.md |
| Change detection: history shortened when an entry's light or mean radiance changes clearly | Built (Phase 6) | MODE_SECONDARY, MODE_PRIMARY | Response test, BENCHMARKS.md |
| Reflections: sharp (GGX ray into the secondary cache), glossy (GGX lobe over filtered SH, D12), rough (environment specular scaled) | Built (Phase 7) | MODE_REFLECT | BENCHMARKS.md |
| World-space fallback: irradiance hash grid fed by secondary entries, MODE_GRID for the rest, read by rays and by pixels without islands (D5) | Built (Phase 8) | MODE_GRID, `osc_grid_*()` | BENCHMARKS.md |
| Moved instances: history cut, secondary sample points renewed (D13) | Built (Phase 8) | `osc_gi_gpu_scene.*`, MODE_EVICT | BENCHMARKS.md |
| Secondary entry size grows with distance (D14) | Built (Phase 8) | `osc_hit_key()` callers | BENCHMARKS.md |
| Cache statistics with `--verbose` (live, free, new, failed blocks) | Built (Phase 8) | `osc_gi_cache.cpp` | - |
| Streaming: instances freed and rebuilt, memory bounded (`--churn`) | Built (Phase 8) | `osc_gi_gpu_scene.*`, island cache eviction | BENCHMARKS.md |
| Foliage policy (D17, off by default); `world_space_fallback` wired | Built (Phase 8) | `osc_foliage()` | BENCHMARKS.md |
| All settings wired: diffuse, emissive lighting, filter radius, invalidation sensitivity, adaptive quality with a GPU time budget | Built (Phase 11) | `FrameParams::options`, `_update_adaptive_quality()` | BENCHMARKS.md (Presets) |
| WorldEnvironment configuration warning when OSC-GI cannot run | Built (Phase 11) | `scene/3d/world_environment.cpp` | - |
| Denoising in cache space: R2 sampling, guided rays, unbiased noise-aware history, change propagation, jittered secondary points (D18) | Built | `osc_gi_cache.glsl` (OscNoise, MODE_PRIMARY, MODE_SECONDARY) | BENCHMARKS.md (Denoising) |
| GPU timestamps per pass; resolve and reflections in one pass | Built (Phase 9) | `OSCGICache::process()` | BENCHMARKS.md |
| Ray hits with material textures (albedo, ORM, emission) and alpha test (D16) | Built | `osc_hit_surface()`, `osc_alpha_hit()` | BENCHMARKS.md |
| Software tracing | Not built (D15); debug view 5 measures it | `osc_secondary_radiance()` | BENCHMARKS.md |

BENCHMARKS.md has the image quality against the path tracer (128 spp
references) and the GPU time per pass.

All roadmap phases are done (RELEASE_NOTES.md). Open work, by expected
gain against the path tracer: the raster's Burley diffuse against the
path tracer's Lambert (about 8% in the room; a decision for the
renderer, not OSC-GI), specular bounces in the secondary cache, islands
for MultiMesh (the stress view's 24.7 dB), and island serialization. The largest remaining brightness difference against the path
tracer is the raster's Burley diffuse against the path tracer's Lambert
(BENCHMARKS.md).

| OSC-GI (first version) | DDGI |
| --- | --- |
| ![OSC-GI](images/room_osc.png) | ![DDGI](images/room_ddgi.png) |
