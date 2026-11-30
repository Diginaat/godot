# OSC-GI changelog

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
