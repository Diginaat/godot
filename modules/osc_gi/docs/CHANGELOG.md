# OSC-GI changelog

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
