---
type: Reference
title: GI-1.0, AMD's two-level radiance cache
description: Screen probes on visible surfaces over a hash-grid world cache, a shadow-preserving biased hysteresis, a world light grid with world-space reservoirs.
tags: [research, gi, screen-probes, radiance-cache, light-sampling]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
sources:
  - id: gi10
    resource: https://arxiv.org/abs/2310.19855
    title: Boissé et al., GI-1.0 - A Fast Scalable Two-Level Radiance Caching Scheme for Real-Time Global Illumination, AMD technical report 22-10-9831 (2022)
  - id: capsaicin
    resource: https://github.com/GPUOpen-LibrariesAndSDKs/Capsaicin
    title: AMD Capsaicin framework (reference implementation)
---

# Summary

Direct and indirect light at a quarter sample per pixel, 1.9-3.1 ms at
1080p on an RX 6900 XT.[^gi10] Implemented in Capsaicin; FidelityFX
Brixelizer GI is a simplified version.

**Screen cache** (incoming radiance on primary hits):

- One 8x8 octahedral hemisphere probe per 8x8 tile, on a Halton-jittered
  pixel; temporal upscale fills a quarter of the tiles per frame.
- Probes are reprojected each frame. Reuse is allowed when the plane
  distance is below an adaptive `cell_size` (about 8 projected pixels)
  and normals agree (dot > 0.95). Rays freed from reused tiles move to
  empty (disoccluded) tiles, so the ray count stays constant.
- Rays are importance sampled from the reprojected radiance (parallax
  corrected with the stored hit distance). Cells that got no ray take the
  average of the traced cells, against darkening.
- **Biased temporal hysteresis**: the blend weight comes from the
  normalized luminance difference, `alpha = clamp(max(l1 - l2 - min(l1, l2), 0) / max(l1, l2), 0, 0.95)^2`.
  It keeps shadows and drops bright single-ray hits on small emitters:
  the authors call it essential for scenes with many emissive surfaces.
- Separable 7x7 sparse blur in probe space with the `cell_size` plane test
  and an angle error test (hit point seen from the neighbour within
  pi/50). An LRU side cache keeps probes that thin geometry evicts.
- Interpolation per pixel from 4 neighbour probes, projected to SH L2;
  when every weight fails, equal weights and a flag for the denoiser.
  Short-range horizon GI and AO add detail below the probe spacing.

**World cache** (outgoing radiance at secondary hits):

- Spatial hash of quantized position + direction, cell size growing with
  camera distance; a decay counter frees unused cells. Hash also
  includes `ray_length < cell_size` to stop leaks through thin walls.
- Cells grouped in 8x8 2D tiles (projected along the main axis) with MIP
  levels for prefiltering; the screen cache hides the seams between tiles.
- Hits that reproject into the last frame reuse its filtered lighting
  ("temporal radiance feedback", multiple bounces for free).

**Light sampling at secondary hits**:

- A world-space light grid over the hit bounds keeps the most important
  lights per cell (light luminance at the cell corners, trilinear).
- Candidates from the grid go into reservoirs (RIS) stored in a hash grid
  with the normal for bilateral reuse; one temporal reuse pass and **one
  shadow ray after resampling**. Less noise, so the world cache can keep a
  shorter history and respond faster to light changes.

# For this fork

- The biased hysteresis is a cheap candidate for our blend
  (`ddgi_update.glsl`) where single rays hit a small bright emitter. Our
  firefly clamp keeps the hue; this one keeps shadows. Measure with
  `flicker_std` and the `--emissive_step` test; it darkens by design.
- The light grid + reservoir idea is the many-light answer for probe-ray
  hits, where we pick one light by unshadowed weight. Worth it only with
  many lights or emissive meshes; the gain is less noise, which allows a
  lower hysteresis.
- Screen probes over our probes are
  [screen-space probes](/ddgi/improvements/screen-space-probes.md); this
  paper is the most complete public recipe (reprojection rules, ray
  rebalancing, LRU cache, filtering).

[^gi10]: Boissé et al. 2022, sections 2.1-2.4 and table 1
