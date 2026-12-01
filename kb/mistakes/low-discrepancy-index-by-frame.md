---
type: Mistake
title: A low-discrepancy sequence indexed by frame number for items updated every 4th frame
description: OSC-GI cache entries update one frame in four; R2 points taken at every 4th or 128th index crept slowly, so ray patterns drifted for seconds and a dark room's brightness varied 0.89 to 1.28 between runs.
tags: [mistake, sampling, low-discrepancy, osc-gi]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-01T00:00:00Z }
---

# What happened

OSC-GI's bounce rays, primary jitter and grid rays used R2 points with
index `frame * rays + ray`. Settled cache entries update only one frame
in four, so an entry saw the sequence at a stride of 4 (primary jitter)
or 128 (bounce rays). R2's points at such strides are a Kronecker
sequence with step `frac(4 a)` or `frac(128 a)`: one coordinate moved by
0.02 or 0.06 per update, so the pattern swept slowly around the
hemisphere. A small bright patch drifted in and out of reach for
seconds: the dark texture view's 600-frame brightness varied 0.89 to
1.28 between runs.

# Rule

Index a low-discrepancy sequence by the item's own sample counter (one
step per update), not by a global clock, whenever items are updated at
irregular or strided times. A per-entry counter costs one float.
