---
type: Proposal
title: Faster probe updates near moving emitters
description: Use the instances the engine knows are moving and emissive to give nearby probes a short history and update priority, instead of waiting for change detection.
tags: [ddgi, scheduling, hysteresis, emissive, dynamic-lights]
status: draft (first variant inconclusive, branch ddgi-moving-emitters)
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
sources:
  - id: adgi
    resource: https://arxiv.org/abs/2301.05125
    title: Datta et al., Adaptive Dynamic Global Illumination, HPG 2022 poster
  - id: acs
    resource: https://www.realtimerendering.com/advances/s2025/content/Advances%202025%20-%20Raytracing%20the%20world%20of%20Assassin's%20Creed%20Shadows.pdf
    title: Leblanc, Conte, Ray tracing the world of Assassin's Creed Shadows, SIGGRAPH 2025
---

# Problem

A moving emissive object's light trails behind it in the probes
([finding](/ddgi/findings/moving-light-trailing.md)). Each probe reacts
only after its own update has seen the change twice (confirmation rule),
and below a 10% gap the hysteresis closes only 5% per update.

Since step 26 the `emissive_lights` setting (on by default) lights pixels
from emitters directly in the apply pass; the probes carry only the
emitter's **bounce** light. The trailing finding predates that, so the
first step is to measure what is left.

# Idea

ADGI detects changing regions with pilot rays, then gives them a short
history (N_max 10 instead of 63) and deterministic rays.[^adgi] Here the
engine already knows which instances are moving and emissive, so no
detection is needed:

1. **Region**: each frame, upload the bounding spheres of moving emissive
   instances (the trace already has `FLAG_MOVING` and
   `FLAG_EMISSIVE_LIGHT` per geometry). A probe within the sphere's radius
   plus a reach of about 2 probe spacings is "near a moving emitter". Keep
   the mark for a few frames after the emitter stops, decaying (ADGI's
   temporal trigger), so the tail settles instead of freezing.
2. **Priority**: the scheduler gives marked probes a higher rate (like the
   sampled-probe 2x), so their turn comes sooner.
3. **Short history**: the blend caps a marked probe's hysteresis (for
   example at 0.8, about N 5) and skips the confirmation wait and the
   brightness clamp, as for confirmed changes. The display smoothing is
   left alone (the rejected fast-follow variant made probes step one by
   one in the weather test).

# Risks

- More updates and a shorter history mean more noise near the emitter
  (flicker). The 3x sampled-probe rate added flicker; keep the region
  small and measure `flicker_std` in a view with a moving emitter.
- The rejected "flag 6 neighbours" experiment made the storm level's
  settled GI vary between runs (cause not found). This version marks from
  scene data, not from noisy detection, which is the suspected cause.

# Test

- Baseline first, emissive lights on and off:
  `--view=interior --debug=1 --sun_step=0 --emissive_step=1 --frames=400 --measure=600`,
  `EMISSIVE_STEP` frames to 50 / 90 / 98%, 3 runs each.
- Then the variant with the same runs, static flicker (6 runs), and the
  weather test, per the [protocol](/tooling/ddgi-test-protocol.md).

[^adgi]: ADGI section 4.8-4.9; see [the summary](/research/adaptive-ddgi.md)

# First variant (2026-12-05, branch `ddgi-moving-emitters`, not merged)

Emitters with `TransformStatus::MOVED` add two spheres (where they are and
were) to the DDGI uniforms; the schedule pass keeps a per-probe `boost`
(1 at the sphere, 0 two spacings beyond it, x0.97 per frame); the rate
gets up to 4x, the hysteresis is capped at 1 - 0.2 boost, and the
brightness clamp is skipped. Emissive step test, Linux, mono editor,
`--fixed-fps 60`, emissive lights on:

| Build | 50% | 90% | 98% |
| --- | --- | --- | --- |
| Baseline (dev-perf) | 30, 31, 39 | 127, 134, 134 | 229, 235, 265 |
| Boost | 29, 42, 42 | 86, 123, 135 | 149, 210, 235 |

No clear gain: the spread of the variant covers the baseline. The baseline
is also slower than the step 22 numbers (90% after 63-72), so something
since then slowed the response; find that first. Open questions: how much
of the remaining error lies beyond two spacings (bounce reaching the whole
room), and how much is the display smoothing. Flicker and weather were not
run.
