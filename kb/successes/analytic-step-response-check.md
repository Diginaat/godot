---
type: Success
title: Checking temporal adaptation against its analytic step response at two frame rates
description: Auto exposure adaptation was verified by stepping the scene radiance and comparing the per-frame adapted value with the closed-form curve at --fixed-fps 30 and 120; frame-rate independence and the one-frame readback lag both showed directly.
tags: [success, testing, exposure, temporal]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What worked

The `exposure` view prints the adapted luminance every frame, inverted
from a background pixel of known radiance (linear tonemapper, scale 1).
Stepping the radiance at a fixed frame and running with `--fixed-fps 30`
and `--fixed-fps 120` gives two curves to compare with
`2^(L0 + (L1 - L0)(1 - exp(-speed t)))`. Both matched; the 30 fps one led
by exactly one frame, which identified readback latency rather than a
rate error.

# Rule

For any time-dependent effect (adaptation, temporal filters), test a step
input at two fixed frame rates against the closed form. One frame rate
cannot show frame-rate dependence, and steady-state checks cannot show the
rate at all.
