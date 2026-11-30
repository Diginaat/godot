---
type: Finding
title: OSC-GI glossy reflections flickered until read from the filtered SH
description: The paper's stochastic pick of one cache entry per pixel flickers without a temporal filter after it; the GGX lobe applied to the spatially filtered SH is steady and closer to the path tracer.
tags: [osc-gi, reflections, flicker, pathtracer]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-11-30T00:00:00Z }
---

# What happened

Phase 7 added glossy reflections the way the paper describes them: a GGX
lobe over the primary entry's 64 direction texels, from one of the four
entries around the pixel picked at random each frame. Against the path
tracer the room lost 0.6 dB and its flicker went from 0.119 to 0.301.
Toggling only `glossy_reflections` (one change at a time) found it.

Blending the four entries by their bilinear weights cut the flicker
(0.184) but not the error: the texels themselves are noisy (one ray per
texel per update). The GGX lobe as a spherical Gaussian applied to the
entry's spatially filtered SH (band l scaled by
exp(-l (l + 1) alpha^2 / 4)) gave 0.130 and 30.2 dB, better than glossy
off (30.1 dB).

# How to apply

- A stochastic estimator in OSC-GI needs a filter after it; this renderer
  has none for OSC-GI's output, so read filtered data instead.
- Isolate a new feature against the path tracer with its own switch
  (`--osc_set=name:value`) before tuning.
- Numbers: modules/osc_gi/docs/BENCHMARKS.md, decision D12.
