---
type: Success
title: Independent numpy integration as the oracle for the atmosphere
description: A brute-force numpy integration of the same atmosphere model (fine transmittance, Psi from Fibonacci directions, 1024-step rays) compared against sky, sun and aerial perspective read back from the engine found a horizon bug, an undersized multiple-scattering table and a froxel blend error that pictures did not show.
tags: [success, testing, atmosphere, validation]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What worked

`misc/lighting_test_project` `--view=atmosphere` prints linear HDR sky
luminance at fixed directions, the sun disk, and aerial perspective in
front of black and white quads (luminance and transmittance separate).
`tools/atmosphere_check.py` integrates the model from the paper with no
shared code and many more samples, and prints per-row relative errors.

It found three problems in turn: the sky-view horizon (acos for asin),
13 % excess haze at 100 m (slice blend), and 30–100 % twilight errors.
For the last, rerunning the reference with the engine's table size
reproduced the engine, which proved the table size was the cause before
any engine rebuild.

# Reuse

For any precomputed-table renderer feature: write a slow reference with
converged sampling, compare per direction and per distance, and test
limiting cases (low sun, high altitude) as well as the default. When the
engine disagrees, degrade the reference to the engine's resolution to
locate the cause.
