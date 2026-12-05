---
type: Reference
title: Adaptive Dynamic Global Illumination (ADGI)
description: DDGI with pilot rays that detect change, Metropolis-sampled probe texels, a separate fast-history set for changing regions, and quantized ray directions there.
tags: [research, ddgi, scheduling, hysteresis, dynamic-lights]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
sources:
  - id: adgi
    resource: https://arxiv.org/abs/2301.05125
    title: Datta, Goli, Zhang, Adaptive Dynamic Global Illumination, HPG 2022 poster, arXiv 2301.05125
---

# Summary

The paper names two DDGI problems: rays are spent uniformly on every
probe, and probes don't update quickly enough for transient changes
(a door opening, a moving object).[^adgi]

- **Detection with pilot rays.** Each probe in an extended camera
  frustum traces 8 pilot rays, one per octant (stratified). Ray
  directions alternate in an AABBCC... pattern, so the temporal gradient
  of visibility and of radiance is measured between two frames with the
  same rays, not between different random rays. This halves the detection
  rate but keeps noise out of the gradient.
- **Temporal trigger.** A detected change becomes a pulse that decays
  linearly over a few frames, then a 5x5x5 spatial (3x3 angular)
  convolution spreads it. The spread is also a weak prediction of where
  a moving object will be next frame.
- **Guide.** Static importance = closeness to the camera x closeness of
  the probe to a surface (texels facing away from the surface count more).
  Dynamic importance = static x (visibility change + 2 x radiance change).
- **Sampling.** Probe texels are sampled with GPU Metropolis chains
  (4096 static, 1024 dynamic), so the ray count doesn't depend on the
  probe count. Results are written with atomic compare-exchange.
- **Two history lengths.** Texels keep a sample count N: a true moving
  average until N reaches N_max, then an exponential average with
  hysteresis (N_max - 1) / N_max. Static chains use N_max 63 (hysteresis
  about 0.98), dynamic chains N_max 10 (about 0.91). Probes in the band
  between the inner and outer frustum get N reset to 16.
- **Dynamic chains** work on 3x3x3 groups of probes (an octant's value is
  the max over the group). Each sample traces 64 rays through the
  **texel centers** of that octant for every probe in the group:
  deterministic rays, so a fast history doesn't pick up sampling noise.
- **Encoding.** `ln(15 v + 1) / 5` per channel in 9-9-8 bits with a 6-bit
  count (irradiance), 13-13 bits (visibility moments).
- Result: 15.6 ms against 26.8 ms for their tuned DDGI (Bistro, 2.3 M
  probes, RTX 2080 Ti, 1080p) and faster response to the gate test.
  Limits stated by the authors: detection gets weaker with distance from
  the probe, and fast motion outruns the chains.

# For this fork

- Our scheduler already does the "where" part with credit (in view,
  changing, young probes first) and noise-aware change detection. The
  missing parts are the **fast history in a known changing region** and
  the **deterministic rays there**.
- The engine knows which instances move and which are emissive
  (`FLAG_MOVING`, `FLAG_EMISSIVE_LIGHT`), so the detection can come from
  the scene instead of pilot rays. That is
  [moving emitter probe updates](/ddgi/improvements/moving-emitter-updates.md).
- The trigger-with-decay plus spatial spread is the answer to the rejected
  "flag the 6 neighbours" experiment in
  [moving light trailing](/ddgi/findings/moving-light-trailing.md): a
  region with a smooth fall-off instead of a one-frame flag.
- Logarithmic encoding is another form of the perceptual encoding listed
  in the [stability research](/ddgi/improvements/stability-research.md).

[^adgi]: Datta et al. 2022, sections 3-5
