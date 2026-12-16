# OSC-GI changelog

## 2026-12-17 (shader and world-grid layout repair)

- Repair the malformed reflection condition; compile all ten runtime variants.
- Keep the fixed world-space grid and separate total/indirect irradiance.
  Both grid writers now update both histories through one finite-checked helper.
- Supply the four-vec4 grid stride from `core/osc_gi_types.h` to the shader;
  allocation and budgeting use the same stride. Pixel metadata uses RGBA32F,
  preserving cell indices alongside bilinear weights and surface coverage.
- Remove obsolete high-bit grid pixel encoding and distance-scaled grid constants.
  Do not fade valid surface entries when world fallback is disabled.
- Seven-case Vulkan regression runner: `devtools/test/osc_gi_shaders.ps1`.
  Optional re-spirv forward-pointer warnings are separate from GLSL compilation.

## 2026-12-01 (denoising, D18)

- Low-discrepancy sampling (R2, golden ratio family) per cache entry,
  indexed by its own update count; animated R2 dither mask for sharp
  reflection rays.
- Guided primary rays (half by stored radiance) for settled entries.
- Noise-aware, unbiased temporal control; reliable change signals
  (unshadowed light at an anchor point, changed inputs over two
  generations) replace the history; young entries update every frame.
- Jittered secondary sample points; the spatial filter widens for young
  entries; new pixels take a matching world grid cell until their
  entries have light.
- `diffuse_history` 16 at Medium and High, 12 at Low.
- `--verbose` statistics count history resets.
- Flicker 3 to 4 times lower in dark views, spots down to the path
  tracer's noise level, light changes 90% in about 30 frames (108).

## 2026-11-30 (Phase 11: settings, editor, docs)

- Every setting works: `diffuse`, `emissive_lighting`,
  `custom_spatial_filter_radius` (Low 1, Medium and High 2, Ultra 3),
  `custom_invalidation_sensitivity` (change detection and moved
  instances), `adaptive_quality` with `gpu_time_budget_ms` (entry update
  rates 25 to 100% from OSC-GI's own GPU timestamps, with hysteresis).
  `custom_glossy_history` removed: glossy reflections come from the
  filtered SH (D12).
- WorldEnvironment shows a configuration warning when its Environment
  has OSC-GI on but it cannot run (project setting off, not Forward+,
  not Vulkan, module not built).
- `--verbose` statistics print the update rate and OSC-GI's GPU time.
- Docs describe the built state: README, ARCHITECTURE, ALGORITHMS,
  RENDER_PIPELINE, PERFORMANCE, GPU_MEMORY_LAYOUT, LIMITATIONS; presets
  measured against the path tracer (BENCHMARKS.md); RELEASE_NOTES.md.

## 2026-11-30 (foliage policy, D17; world_space_fallback)

- `foliage_world_grid` (off by default): alpha-tested surfaces take the
  world grid instead of own entries. Forest view: 104 to 30 MiB and 2.11
  to 1.15 ms, but 26.2 to 21.5 dB against the path tracer.
- `world_space_fallback` off now turns the world grid off.
- Test views `forest` (`--trees=N`, built only for that view) and the
  streaming switch `--churn=N` (the outdoor area freed and rebuilt).

## 2026-11-30 (textures and alpha test at ray hits, D16)

- Ray hits read the material's albedo, ORM and emission textures (the
  path tracer's bindless list, in OSC-GI's own compute set) at a mip
  that covers the entry, grid cell or reflection footprint; diffuse
  reflectance is base color times (1 - metallic), as the path tracer.
- Alpha test on every ray, shadow rays included: alpha scissor, alpha
  blend (stochastic), refraction. Rays stay opaque-flagged when the
  scene has no non-opaque instance.
- Sharp reflections see textures at the ray's footprint.
- Test view `texture`: 24.9 to 31.3 dB against the path tracer.

## 2026-11-30 (Phase 10: software tracing feasibility)

- Debug view 5, World Grid Hits: every ray hit is lit from the world grid
  instead of the surface caches, as a tracer without triangle hits would.
- Decision D15: no software tracing. Grid hits lose 0.2 to 6.4 dB against
  the path tracer (interior the most) before any tracer error.

## 2026-11-30 (Phase 9: profiling)

- GPU timestamps before each pass group (`OSC-GI Evict` to `OSC-GI
  Done`); the DDGI test project prints them with `--gpu-profile
  --bench` as `osc_*`.
- With reflections on, one pass resolves the ambient light and the
  reflection (MODE_REFLECT); MODE_RESOLVE only without reflections.
- BENCHMARKS.md has the GPU time per pass at 1080p: 0.5 to 1.45 ms in
  the test views, resolve and visibility the largest.

## 2026-11-30 (Phase 8, part 2: world grid)

- World-space fallback (D5, now built): a hash grid of irradiance, cells
  by position (size growing with distance, at least 64 pixels) and the
  dominant normal axis. Secondary entries feed their cell after each
  update; MODE_GRID updates cells no entry feeds (light, emissive and 4
  bounce samples, history 16). Medium: 131,072 cells, 6.5 MiB.
- Read only where no entry answers: ray hits on surfaces without islands
  (MultiMesh, procedural geometry, meshes never in view), beyond the GI
  distance, a full pool, and secondary entries before their first update;
  and pixels on surfaces without islands.
- Against the path tracer: stress view (4,000 MultiMesh cubes) 17.9 to
  23.7 dB; room indirect light error 17.2% to 12.6% (the room's front
  wall, never in view, had no islands and was black to rays); interior
  40.4 dB, outdoor 31.5 dB unchanged.

## 2026-11-30 (Phase 8, part 1)

- Moving objects: instances whose transform changed this frame are passed
  to OSC-GI (`GeometrySource::moved`, one bit per instance surface slot).
  Their entries keep their place on the islands (mesh space), their
  history is cut to 3 samples, and secondary entries take a new world
  sample point from the next ray hit (D13).
- Secondary entries cover at least 32 pixels at their distance from the
  camera (D14). Outdoor view: 8,466 live blocks instead of a full pool
  (55,371, with failed allocations); interior 19,581 instead of 36,682.
- `--verbose` prints the cache's live, free, new and failed blocks every
  120 frames, and the number of moved instance surfaces.
- Test project: `--anim_stop=1` (animation stops as the measurement
  starts), `--anim_speed=k`.

## 2026-11-30 (Phases 6 and 7)

- Emissive meshes as lights: secondary entries sample the emissive mesh
  list (`RT_EmissiveMeshData`) with shadow rays; bounce rays that hit an
  emissive light take its radiance without the emission, so it is not
  counted twice. Emission normalized by the view's exposure.
- Light sampling over all of the scene's lights (up to 64) by importance;
  no ReSTIR reservoirs (D11).
- Change detection: a clear change of a secondary entry's light part, or
  of a primary entry's mean radiance, shortens its history. Interior,
  sun halved: 90% of the change in 108 frames (134 before).
- Reflections (MODE_REFLECT): below the roughness threshold one GGX ray
  per pixel into the secondary cache (sharp); above it the GGX lobe
  applied to the four entries' filtered SH (glossy, D12); above roughness
  0.6 the environment's specular light scaled by OSC-GI (as DDGI).
- Against the path tracer with 8 diffuse bounces: room 30.3 dB,
  brightness 1.046; interior 40.4 dB, brightness 0.999.

## 2026-11-30 (path tracer comparison)

- Compared with the path tracer with 8 diffuse bounces: room 29.9 dB,
  brightness 1.035; interior 40.4 dB, brightness 1.006 (BENCHMARKS.md).
- The path tracer's diffuse bounce limit is a project setting,
  `rendering/pathtracing/max_diffuse_bounces` (default 2).
- OSC-GI marks covered pixels like DDGI (reflection alpha -1), so the
  scene shader occludes the open sky's specular light indoors.
- Ray tracing instances are gathered when OSC-GI is on (before, only for
  DDGI and the path tracer, so OSC-GI got no geometry without DDGI).
- Debug views Direct Light Only and Single Bounce; a race in the
  secondary pass (direct light and bounce sum shared one slot) fixed.

## 2026-11-30 (Phase 5, part 1)

- Bilinear resolve over the four entries around each pixel, and a
  cache-space SH filter (radius 2, skipping neighbors facing elsewhere).
- First measurements against DDGI (BENCHMARKS.md): same brightness,
  2.3x the flicker, about 0.95 ms on an RTX 5070 at 1080p.

## 2026-11-30 (Phase 3, part 2, and Phase 4)

- The radiance caches on the GPU (shaders/osc_gi_cache.glsl,
  rendering/osc_gi_cache.*): a block pool sized by the memory budget
  (Medium: 66,347 blocks, 265,388 entries, 192.5 MiB), a hash table
  rebuilt each frame from the live blocks, allocation from pixels
  (primary) and from ray hits (secondary), eviction after the lifetime,
  update lists with the paper's rotating quarter.
- Secondary entries: direct light with shadow rays, 32 cosine bounce rays
  into other secondary entries (multi-bounce over frames), material
  albedo and emission. Primary entries: one jittered ray per direction
  texel, temporal blend, SH with exact texel integrals. Resolve with the
  pixel's own normal. OSC-GI now takes the view's indirect light.
- Instance surface slots (lighting per instance), world scale for the
  entry size, the view's lights and sky passed by Forward+.
- Debug view setting reduced to islands and cache entries.

## 2026-11-30 (Phase 3, part 1)

- Geometry instances get a serial that is never reused; RenderRaytracing
  records which instance surface each TLAS geometry came from; Forward+
  builds the TLAS for the GI provider and passes it to `process_view()`
  (with a timestamp fence after it, as after DDGI); the provider frees its
  GPU resources from the renderer's destructor.
- Island data on the GPU and a visibility pass: a ray query from the
  camera to each pixel's depth finds the surface, triangle and island
  coordinate without touching the prepass.
- Debug views (`rendering/global_illumination/osc_gi/debug_view`):
  islands, mip 0 cache entries, triangles. DDGI test project: no ray
  misses, no surfaces without islands in the room and interior views.

## 2026-11-30 (Phase 2)

- Exact triangle lookup with per-cell triangle lists; memory follows the
  triangle count (D8). Islands too wide for the key start at a coarser mip
  (D9).
- Mesh buffer decoding and the island cache: async readback, background
  builds, invalidation and eviction (D10).
- 21 unit tests pass.

## 2026-11-30 (Phase 1b)

- `RenderGIProviderRD`: a module GI method plugs into Forward+'s GI slot,
  asked before DDGI.
- `Environment.osc_gi_enabled` and
  `RenderingServer.environment_set_osc_gi_enabled()`.
- `OSCGIRenderer`: per-view state where OSC-GI is on, freed where it is
  turned off; capability check on first use. Does not take the view's
  light yet.
- DDGI test project: `--osc=1` and `--osc_off=N`.

## 2026-11-30 (foundation)

- Module created on branch `dev-scgi` (from `dev` at `04212e1898`).
- Research (papers, GI-1.0, Lumen, SHaRC, Unity Surface Cache GI,
  world-space proxy) and architecture documents.
- Project settings and quality presets, capability check.
- Equal-area 8 x 8 hemisphere mapping, tangent frames, L2 SH irradiance.
- CPU model of the block pool, cache keys and directory.
- Surface island builder with triangle ID grids and both mappings.
- Unit tests for all of the above (17 cases pass). Irradiance and SH
  sums use exact per-texel integrals (texel centers were 3% too bright).
