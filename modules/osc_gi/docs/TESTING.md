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

## On/off check (Phase 1b)

The DDGI test project turns OSC-GI on with `--osc=1` (project setting and
`Environment.osc_gi_enabled`) and off again after N frames with
`--osc_off=N`:

```
bin\godot.windows.editor.x86_64.console.exe --verbose --rendering-driver vulkan --path misc\ddgi_test_project -- --view=room --gi=ddgi --anim=0 --frames=150 --osc=1 --osc_off=60
```

Expected verbose lines, in order: `OSC-GI supported on <GPU>.`,
`OSC-GI: view state created.`, `OSC_OFF frame=...`,
`OSC-GI: view state freed.`; without `--osc` none of them. Result
2026-11-30 (RTX 5070, Vulkan): as expected, frame 59, no errors from the
engine. Smoke tests pass.

## Island cache check (Phase 2)

Same command as the on/off check with `--frames=420 --osc_off=300`. In
verbose output: `OSC-GI islands: N surfaces ready, ...` every 120 frames
while it changes, then `view state freed` and `island cache cleared`.
2026-11-30 (RTX 5070): room 12 surfaces, 86 islands, 4356 triangles,
601 KiB; interior 44 surfaces, 339 islands, 26546 triangles, 1.8 MiB;
nothing failed. 21 unit tests, 43,921 assertions pass; smoke tests pass.

## Debug views (Phase 3)

```
bin\godot.windows.editor.x86_64.console.exe --rendering-driver vulkan --path misc\ddgi_test_project -- --view=interior --gi=ddgi --anim=0 --res=1280x720 --frames=180 --osc=1 --osc_debug=2 --shot=entries.png
```

`--osc_debug` 1 islands, 2 mip 0 entries (checker), 3 triangles. Red
would mark pixels whose ray found nothing (raster and BLAS disagree),
magenta surfaces without islands, yellow rejected triangles. 2026-11-30
(RTX 5070): none of them in the room and interior views; the checker
lies flat and continuous on every island (docs/images).

## Path tracer comparison

The quality target is the path tracer, not DDGI. References:

```
bin\godot.windows.editor.x86_64.console.exe --rendering-driver vulkan --path misc\ddgi_test_project -- --view=room --gi=none --pt=1 --spp=16 --bounces=8 --diffuse_bounces=8 --anim=0 --res=960x540 --frames=120 --measure=128 --mean=pt8_ref_room.png
bin\godot.windows.editor.x86_64.console.exe --rendering-driver vulkan --path misc\ddgi_test_project -- --view=room --gi=none --osc=1 --anim=0 --res=960x540 --frames=600 --measure=32 --mean=osc_room.png
```

Then PSNR, mean error and brightness ratio (BENCHMARKS.md has the
results). Make references at `--spp=128` (with `--frames=60
--measure=64`): the path tracer does not accumulate between frames, and
a mean of tonemapped 16 spp frames is about 6% too dark. `--lambert`
gives the test materials Lambert diffuse (the path tracer's BRDF) and
`--nospec` turns their specular off, for direct light comparisons. `--diffuse_bounces=8` matters: the path tracer's default of 2
diffuse bounces is not converged GI. Debug views 3 (direct light only)
and 4 (single bounce) split the error into direct and indirect parts.

Moving objects (Phase 8): `--view=bleed --shape=box --anim=1
--anim_speed=4 --anim_stop=1 --frames=300 --measure=8` stops the box as
the measurement starts; the path tracer reference uses the same switches.
`--jitter --anim=0` marks the object as moving every frame while it stays
in place. `--verbose` prints the cache's live and failed blocks and the
moved instance surfaces every 120 frames.

Textures and alpha test: `--view=texture`, a closed room lit by the sun
through a roof opening under an alpha-scissor leaf canopy, with a
checker floor and a striped poster. Flat-colored views cannot show
whether ray hits see the material's textures and alpha (D16).

Foliage: `--view=forest` (400 trees with alpha-scissor leaf cards; only
built for that view, so other views' benchmarks keep their scene), with
`--osc_set=foliage_world_grid:1` for the policy.

Streaming: `--churn=N` frees the outdoor area and builds it again from
new meshes and materials every N frames, as a level streamer unloads
and loads cells. With `--verbose`, the island cache, the instance
surfaces and the live blocks must stay bounded.

## Planned rendering tests

Scenes in a test project (Phase 4 on): empty, Cornell box, thin walls
(paper figures 4 and 5 artifacts: black ray origins), normal maps, an
interior with many lights, small and large emitters, roughness gradient,
mirror, moving objects, light switching, foliage, city block, streaming,
two cameras. Compared with GI off, SDFGI, DDGI and the path tracer
(`--pt=1`) at identical cameras and exposure; metrics: frame and GPU pass
times (mean, median, p95, p99), VRAM, convergence frames, flicker
(`flicker_std` as in the DDGI tests), PSNR, SSIM, FLIP.
