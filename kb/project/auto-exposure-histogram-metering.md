---
type: Finding
title: Auto exposure histogram metering with log2 adaptation (default metering)
description: CameraAttributes.auto_exposure_metering Histogram (default) meters a trimmed log2 average between the 10th and 90th luminance percentiles and adapts in log2 with 1 - exp(-speed dt) and a separate darker speed; a 3% spot at 1000x leaves exposure exact where stock average metering moved 39x; frame-rate independent; 0.062 ms at 1.95 MP vs 0.155 ms for average (RTX 3060).
tags: [color, exposure, auto-exposure, forward-plus]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
sources:
  - id: frostbite
    title: Lagarde and de Rousiers, Moving Frostbite to Physically Based Rendering, SIGGRAPH 2014 course notes
    url: https://seblagarde.wordpress.com/2015/07/14/siggraph-2014-moving-frostbite-to-physically-based-rendering/
  - id: atom
    title: O3DE Atom eye adaptation (Assets/Shaders/PostProcessing/EyeAdaptation.azsl in the Atom common feature gem)
    url: https://github.com/o3de/o3de
---

# What

Branch `dev-lighting`. Details in
[docs/rendering/COLOR_SCIENCE.md](../../docs/rendering/COLOR_SCIENCE.md),
numbers in [VALIDATION.md](../../docs/rendering/VALIDATION.md#auto-exposure)
and [PERFORMANCE.md](../../docs/rendering/PERFORMANCE.md#auto-exposure).

- `effects/luminance_histogram.glsl`: 128 bins over log2 -16..+16, shared
  memory per 16x16 group, plus the sum of in-bin positions rounded to 1/64
  so uniform scenes meter exactly. A one-group resolve takes the trimmed
  log average between the percentiles[^frostbite], clamps it, adapts in
  log2 with separate brighter and darker speeds[^atom], and clears the
  histogram.
- Writes the same 1x1 luminance texture as the stock path, so tonemap,
  glow and the debug draw are untouched. Stock metering stays as Average.
- Forward+ only; the raster (Mobile) path is gated off with
  `can_use_storage`.

# Numbers (RTX 3060)

- Uniform 0.001 to 500: exact (half-float readback step aside).
- 3 % of the screen at 1000x: histogram 1.000, average 39.2.
- Step 1 to 16 at speed 0.5: matches `2^(4 - 4 exp(-0.5 t))` at 30 and
  120 fps, the 30 fps run one frame ahead from readback latency.
- 0.062 ms over off at 1.95 MP, average 0.155 ms (unchanged vs baseline).

# Behaviour change

Projects with auto exposure on switch to histogram metering. The log
average is lower than the max-channel mean on contrasty scenes, so they
can come out brighter; Average restores the old result.
