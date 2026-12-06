---
type: Mistake
title: Sky-view horizon placed with acos instead of asin
description: The atmosphere's sky-view mapping put the horizon at -acos(rho/r), near the nadir, instead of -asin(rho/r); pictures looked plausible but the horizon was blurred over 2 degrees and errors near it were 20-140 %. Check angle formulas with a limiting case (camera on the ground: horizon at 0).
tags: [mistake, atmosphere, math]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What happened

`atmosphere_horizon_elevation()` returned `-acos(rho / r)`. On the ground
(rho → 0) that is −90°, so the sky-view table spent its finely spaced rows
around the nadir and stretched the real horizon across coarse rows. The
picture still looked like a sky; only the independent numpy reference
showed 20–140 % errors in the rows near the horizon.

# Rule

Check every angle formula at a limiting case before running it (here: a
camera on the surface must see the horizon at elevation 0). Do not judge
an atmosphere by eye; compare against an independent integration at
directions near the horizon.
