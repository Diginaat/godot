# Performance

## Method

`misc/lighting_test_project`, view `perf`:

```
godot --path misc/lighting_test_project -- --view=perf --lights=64 --size=0.25 --rounds=10 --block=60
```

- Scene: 20×20 floor, 8×8 spheres (metal and dielectric, roughness 0.2 to
  0.5), N omni lights on a grid at 1.5 m, range 5, no shadows. About 20
  lights touch each pixel with 64 lights.
- GPU time from `RenderingServer.viewport_get_measured_render_time_gpu`,
  vsync off.
- States (point lights, sized lights, point lights again) alternate in one
  process with rotated order each round, so clock drift hits all states
  equally. The first 10 frames of each 60-frame block are skipped. Result:
  median of block medians, with the spread.
- Shader disk cache off (`__GL_SHADER_DISK_CACHE=0`) for clean compiles.

## Results

RTX 3060, 1920×1080, 64 omni lights, Linux, NVIDIA proprietary driver.
Absolute times move between sessions (clocks, driver state), so compare
builds only within one session. Each table below is one session.

After the point-light fix (in-session A/B, two runs per build):

| Build | Point lights | Sized lights (size 0.25) |
| --- | --- | --- |
| Baseline (stock shading) | 1.347 to 1.354 ms | 1.46 to 1.47 ms (wrap term) |
| Before the fix | 1.420 to 1.432 ms | 2.68 to 2.73 ms |
| Current (`use_light_size` specialization constant) | 1.357 to 1.360 ms | 2.70 to 2.71 ms |

First session, before the fix:

| Build | Point lights | Sized lights (size 0.25) |
| --- | --- | --- |
| Baseline (stock shading) | 2.04 to 2.05 ms | 2.21 ms (wrap term) |
| LTC sphere | 2.18 ms | 4.20 ms |
| First LTC version (before the numerics work) | 2.16 ms | 4.63 ms |

- Sized lights cost about 0.06 ms more per light-pixel layer than point
  lights at this density (about 20 lights per pixel). The LTC stage profile
  before optimization: LUT fetch 0.33 ms, matrix and eigen setup 0.86 ms,
  cubic and form factor 0.9 ms.
- A per-pixel cache of the LTC LUT fetch was tried: point lights went from
  2.17 to 2.27 ms (register pressure) and it was reverted.

## Point-light regression

Point lights were 5% slower than baseline although they never run the
sized-light code. Bisected with builds that compile code out (same
session):

| Variant | Point lights |
| --- | --- |
| Baseline | 1.352 ms |
| `diffuse_response` applied once after the light loops instead of per light | 1.423 ms (no change) |
| LTC specular branch compiled out | 1.373 to 1.383 ms |
| All sized-light code compiled out (`sin_sigma_sq = 0`) | 1.355 ms |

The cost is the sized-light code being in the light loop, not its work:
the larger code raises the shader's register count and lowers occupancy for
every pixel, whichever path a light takes. (An earlier note here said the
LTC code was not the cause; that was a single noisy measurement and was
wrong.)

Fix: the sized-light shading is behind a specialization constant,
`use_light_size` (Forward+ `ShaderSpecialization::packed_1` bit 11,
`sc_use_light_size()` in GLSL). `LightStorage::update_light_buffers()` sets
`has_sized_lights()` when a directional, omni or spot light in the frame has
a size; `RenderForwardClustered` copies it into the base specialization next
to `cluster_has_area_light`. Frames without sized lights compile the light
loop with point-light code only.

- When the first sized light enters the frame, the pipelines for the other
  specialization compile in the background; the ubershader draws meanwhile,
  with the same result (it reads the constant from push constants).
- Mobile always compiles the sized-light code in (`sc_use_light_size()`
  returns true there).
- Keeping `diffuse_response` out of the loop had no measurable effect but
  carries less state through the loop, so it stayed.

## Tonemapping

`--view=tonemap --perf=1`: a full-screen unshaded quad, so the tonemap pass
is most of the frame. Linear, ACES (Hill), AgX, ACES Reference, Piecewise
and ACES again (A/A) alternate in one process with rotated order, 8 rounds of 60
frames. RTX 3060; the window was clamped to 1.95 megapixels.

| Tonemapper | Forward+ | Mobile |
| --- | --- | --- |
| Linear | 0.287 ms | 0.105 ms |
| ACES (Hill) | 0.287 ms | 0.105 ms |
| AgX | 0.288 ms | 0.105 ms |
| ACES Reference | 0.315 ms | 0.149 ms |
| Piecewise | 0.288 ms | 0.106 ms |
| ACES again (A/A) | 0.287 ms | 0.105 ms |

ACES Reference costs +0.028 ms on Forward+ (15 µs per megapixel, about
0.12 ms at 4K) and +0.044 ms on Mobile. The other tonemappers did not get
slower: against the baseline binary in the same session (two runs each,
the same project with the new mode number written as an integer), Linear,
ACES and AgX moved by 0.001 to 0.002 ms, the timer's resolution.

Piecewise costs +0.002 ms on Forward+ and +0.001 ms on Mobile (two runs on
Forward+, one on Mobile), at the noise floor. The larger push constant
did not change the other tonemappers: their outputs are bit-identical to
the previous build and their times match the table above.

## Specular occlusion

`--view=perf --lights=64`, the current build against the previous one
(the exposure build), two runs each, interleaved. RTX 3060, 1.95
megapixels.

| Build | Point lights | Sized lights |
| --- | --- | --- |
| Previous | 2.059 / 2.039 ms | 4.380 / 4.333 ms |
| Specular occlusion | 2.059 / 2.044 ms | 4.345 / 4.344 ms |

No measurable difference: one trilinear fetch from a 32 KB texture
replaces a few multiplies per pixel.

## Auto exposure

`--view=exposure --perf=1 --spot=0.03`: a full-screen unshaded background
with a small bright square. Auto exposure off, average metering and
histogram metering (twice, A/A) alternate in one process with rotated
order, 10 rounds of 60 frames. RTX 3060, 1.95 megapixels. A uniform
background puts almost every pixel in one bin, the worst case for the
shared-memory atomics.

| State | Fork | Baseline binary |
| --- | --- | --- |
| Off | 0.305 ms | 0.303 ms |
| Average | 0.460 ms | 0.457 ms |
| Histogram | 0.367 ms | n/a (runs average) |
| Histogram again (A/A) | 0.367 ms | n/a |

Histogram metering costs 0.062 ms over off; average metering costs
0.155 ms, unchanged against the baseline. The histogram reads the frame
once with one dispatch; the average path runs a chain of 8×8 reductions.

## Atmosphere

`--view=atmosphere --perf=1`: atmosphere off and on alternate in one
process over a ground plane, 12 rounds of 60 frames. RTX 3060, 2560 ×
1440.

| State | Median GPU time |
| --- | --- |
| Off | 0.571 ms |
| On | 0.666 ms |

0.095 ms per frame: the sky-view and aerial-perspective tables, the sky
composite and one lookup per pixel. With the atmosphere off,
`--view=perf` against the piecewise build, four runs each, alternated:
point lights 2.056–2.068 ms vs 2.044–2.057 ms, sized lights 4.22–4.35 ms
vs 4.35–4.46 ms. Opposite signs, build-layout noise. Details in
[ATMOSPHERE.md](ATMOSPHERE.md#cost).

## Contact shadows

`--view=contact --perf=1`: contact shadows off and on alternate in one
process, 12 rounds of 60 frames, `shadow_length` Medium. RTX 3060, 2560 ×
1440.

| Case | Added GPU time |
| --- | --- |
| 1 directional light (stock path) | 0.45 ms |
| 1 omni light covering the screen | 0.48 ms |
| 8 omni lights covering the screen | 3.48 ms |
| 8 omni lights, range 0.5 m | 1.14 ms |

A positional pass costs about what a directional pass costs, less when the
light covers less of the screen (dispatch clipped to its range). With
contact shadows off, `--view=perf` against the atmosphere build: point
lights 2.057 vs 2.050 ms, sized lights 4.155 vs 4.155 ms. Details in
[CONTACT_SHADOWS.md](CONTACT_SHADOWS.md#cost).

## Cost model

- Frames without sized lights: the original point-light path
  (specialization constant off).
- Point lights in a frame with sized lights: the sized code is compiled in,
  so point lights pay the 5% register cost there.
- Sized lights: one LUT fetch, one `acos` approximation, one `atan` and two
  `cos` per light and pixel, plus the matrix and ellipse arithmetic.
- No new passes, buffers or textures. Clustering cost is unchanged.

## Not yet measured

- GTX 1060 / 1660, AMD, Intel. The fork's test machine has an RTX 3060
  only.
- Scenes with shadows on (the size does not change shadow cost).
- Mobile renderer.
