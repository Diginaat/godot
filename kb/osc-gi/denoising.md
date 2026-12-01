---
type: Decision
title: Denoising OSC-GI in cache space
description: What NVIDIA and AMD publish on real-time denoising and sampling, and what OSC-GI took from it: low-discrepancy sequences per cache entry, guided rays, noise-aware but unbiased history control, change propagation, jittered secondary sample points.
tags: [osc-gi, denoising, blue-noise, sampling, temporal, decision]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-01T00:00:00Z }
sources:
  - id: stbn
    title: Spatiotemporal Blue Noise Masks (Wolfe, Morrical, Akenine-Moller, Ramamoorthi; NVIDIA, EGSR 2022)
    url: https://research.nvidia.com/publication/2022-07_spatiotemporal-blue-noise-masks
  - id: stbn-blog
    title: Rendering in Real Time with Spatiotemporal Blue Noise Textures, Part 2 (NVIDIA developer blog)
    url: https://developer.nvidia.com/blog/rendering-in-real-time-with-spatiotemporal-blue-noise-textures-part-2
  - id: r2
    title: The Unreasonable Effectiveness of Quasirandom Sequences (Roberts 2018, R2)
    url: https://extremelearning.com.au/unreasonable-effectiveness-of-quasirandom-sequences/
  - id: golden
    title: Golden Ratio Sequences for Low-Discrepancy Sampling (RWTH Aachen)
    url: https://graphics.rwth-aachen.de/publication/032
  - id: svgf
    title: Spatiotemporal Variance-Guided Filtering (Schied et al., HPG 2017)
    url: https://research.nvidia.com/publication/2017-07_spatiotemporal-variance-guided-filtering-real-time-reconstruction-path-traced
  - id: nrd
    title: NVIDIA Real-Time Denoisers (ReBLUR, ReLAX)
    url: https://developer.nvidia.com/nrd
  - id: ffx
    title: AMD FidelityFX Denoiser
    url: https://gpuopen.com/manuals/fidelityfx_sdk/techniques/denoiser/
  - id: gi10
    title: "GI-1.0: A Fast Scalable Two-Level Radiance Caching Scheme (AMD, 2022)"
    url: https://gpuopen.com/download/GPUOpen2022_GI1_0.pdf
---

# Question

Is blue noise the way to remove OSC-GI's noise, and what do NVIDIA and
AMD publish on it?

# Findings

- Blue noise is a **sampling** improvement, not a denoiser. Per-frame
  blue noise masks behave like white noise over time; NVIDIA's
  spatiotemporal blue noise [stbn] fixes that, and golden-ratio
  animation [stbn-blog] is competitive at short accumulation. It applies
  to per-pixel sampling. OSC-GI samples per **cache entry** (object
  space), where the equivalent is a low-discrepancy sequence per entry
  over its updates (R2, the golden ratio's 2D generalization [r2],
  [golden]).
- The denoisers (SVGF [svgf], ReBLUR and ReLAX [nrd], AMD FidelityFX
  [ffx]) all combine temporal accumulation steered by temporal variance
  with spatial filtering that is wider where history is short, plus
  fast-history clamping against lag. AMD's GI-1.0 [gi10] is a two-level
  cache like OSC-GI's.

# What OSC-GI's noise was

Static views were already clean per pixel; the visible problem was
**spots**: entry-to-entry differences in dark areas lit by small bright
patches, spread by the spatial filter into 40 to 80 pixel blotches, and
slow drifts. Causes and fixes (D18):

| Cause | Fix |
| --- | --- |
| A small bright source caught by 0 to 2 of an entry's 64 rays | Guided rays: half by the stored radiance (settled entries only) |
| White-noise ray directions | R2 per entry, indexed by the entry's own update count |
| History reset by noise in dark entries | Noise-aware tests on earlier updates only (unbiased) |
| One fixed sample point decides a secondary entry under dappled light | Jittered sample points, fixed anchor for the change test |
| Slow reaction to light changes with a longer history | Exact light-change signal, propagated to the entries it lights |

Pitfalls met on the way are in
[the noise-correlated decisions mistake](/mistakes/noise-correlated-history-decisions.md)
and [the frame-indexed sequence mistake](/mistakes/low-discrepancy-index-by-frame.md).

# How to apply

Measure spots and drift, not only 32-frame means: band-pass energy of a
flat dark wall in single frames, 600-frame means over several runs, and
a light step (frames to 90%).
