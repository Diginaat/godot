---
type: Mistake
title: The path traced reference was the mean of tonemapped noisy frames
description: Averaging final (tonemapped, clipped) frames of a 16 spp path tracer made the reference about 6% too dark, so OSC-GI looked too bright and the raster's direct light looked 19% off.
tags: [mistake, measuring, pathtracer, osc-gi]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-11-30T00:00:00Z }
---

# What happened

OSC-GI was compared with path traced references made by `--measure=128
--mean` at 16 samples per pixel per frame. The path tracer does not
accumulate between frames, so each frame was noisy (flicker 21 levels),
and the tonemapper and the 8-bit clip are concave: the mean of the mapped
frames is darker than the mapped converged image. The room reference was
0.2293 (mean linear luminance); at 32, 64, 128 and 160 spp it was 0.2360,
0.2394, 0.2411 and 0.2416. The direct-light reference was 10% dark at 16
spp.

For a whole session OSC-GI looked 3 to 14% too bright and the raster's
direct light 19% too bright; tuning and decisions were judged against it.
With 128 spp references the room went from 28.9 to 32.8 dB and the
raster's direct light (Lambert) matches within 2% on lit surfaces.

# Why

A mean over frames looked like convergence, but it converges to the mean
of the mapped samples, not to the mapped mean.

# Rule

- Make references with enough samples per frame that one frame is nearly
  converged (128 spp here, flicker about 6 levels), or average in linear
  HDR before tonemapping.
- Check a reference by raising its spp: it must not get brighter.
- `--spp=256` gives a broken (dark, noisy) image in this path tracer;
  stay at 128 or below until that is understood.
