---
type: Success
title: Interleaved in-process A/B for shader cost
description: Alternate the states in one process with rotated order, skip warm-up frames per block, take the median of block medians; separated a 0.13 ms shader change from clock noise on one GPU.
tags: [success, measuring, gpu, shaders]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What

`misc/lighting_test_project`, view `perf`: point lights, sized lights and
point lights again in one process, order rotated each round, 60-frame
blocks with the first 10 skipped, GPU time from
`viewport_get_measured_render_time_gpu`, vsync off. The A/A pair shows
the noise floor.

# Why it worked

Clock and thermal drift hit all states equally, and the A/A spread tells
whether a difference is real. Separate process runs had shown a one-off
2.38 ms reading that repeat runs did not reproduce.

# Reuse

Any shader change that toggles at runtime (a light property, a material
parameter). See [docs/rendering/PERFORMANCE.md](../../docs/rendering/PERFORMANCE.md).
