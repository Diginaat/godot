# OSC-GI testing

## Unit tests (CPU)

`modules/osc_gi/tests/test_osc_gi.h`, doctest, tagged `[OSCGI]`. Build the
isolated tests editor (does not touch the normal build's objects) and run:

```
python -m SCons platform=windows target=editor production=yes tests=yes object_prefix=t_ extra_suffix=tests
bin\godot.windows.editor.x86_64.tests.console.exe --test --test-case="*OSCGI*"
```

Covered: hemisphere round trip, texel identity, equal solid angle
(Monte Carlo, 5%), tangent frames, SH irradiance of uniform and
directional light, block pool (exclusivity, generations, full pool,
eviction across frame counter wrap, budgets), cache key packing,
directory (lookup, full, eviction), islands (cube: 6 islands, welded
split plane: 1 island, degenerate rejection, size split, sphere normal
cone), geometry-to-cache-to-geometry round trip within 1.5 entries,
bad input, presets and clamping.

Last run 2026-11-30: 17 test cases, 32,049 assertions, all passed
(tests build `object_prefix=t_ extra_suffix=tests`, Windows, MSVC).
The first run found that irradiance summed at texel centers was 3% too
high (3.24 instead of pi for uniform light); fixed with per-texel
integrals (`HemisphereTexelIntegrals`), now exact within 0.2%.

## Build checks

- Editor build with the module (default): passes; smoke tests
  (`devtools\test\smoke.ps1`) pass with it (2026-11-30).
- `module_osc_gi_enabled=no` must also build (the renderer hook will be
  optional): not run yet.

## Planned rendering tests

Scenes in a test project (Phase 4 on): empty, Cornell box, thin walls
(paper figures 4 and 5 artifacts: black ray origins), normal maps, an
interior with many lights, small and large emitters, roughness gradient,
mirror, moving objects, light switching, foliage, city block, streaming,
two cameras. Compared with GI off, SDFGI, DDGI and the path tracer
(`--pt=1`) at identical cameras and exposure; metrics: frame and GPU pass
times (mean, median, p95, p99), VRAM, convergence frames, flicker
(`flicker_std` as in the DDGI tests), PSNR, SSIM, FLIP.
