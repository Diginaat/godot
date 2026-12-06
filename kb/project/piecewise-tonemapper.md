---
type: Finding
title: Piecewise tonemapper (Hable 2017 piecewise power curve) with toe and shoulder controls
description: TONE_MAPPER_PIECEWISE implements Hable's 2017 piecewise power curve with toe strength/length and shoulder strength/length/angle on all three renderers; the curve is folded into eight values (a second tonemap vec4, Forward+ push constant now 128 bytes); GPU matches a step-by-step reference evaluation within half-float readback (max 8e-4); +0.002 ms at 1.95 MP.
tags: [color, tonemapping, filmic, forward-plus, mobile]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
sources:
  - id: hable2017
    title: John Hable, Filmic Tonemapping with Piecewise Power Curves, 2017
    url: http://filmicworlds.com/blog/filmic-tonemapping-with-piecewise-power-curves/
  - id: fwpublic
    title: johnhable/fw-public FilmicCurve reference code (CC0 1.0)
    url: https://github.com/johnhable/fw-public
---

# What

Branch `dev-lighting`. Details in
[docs/rendering/COLOR_SCIENCE.md](../../docs/rendering/COLOR_SCIENCE.md#piecewise-tonemapper-implemented).

- Curve[^hable2017]: power toe, linear section, mirrored power shoulder,
  matching slopes. User-to-curve mapping as in the CC0 reference
  code[^fwpublic] (perceptual `toe_length^2.2`, floors); mid-section gamma
  fixed at 1. The blog's code and the repository differ (the blog applies
  2.2 to the direct parameters); the repository was followed.
- The CPU solves in `x / W` and folds the normalization into eight values
  (toe end, linear end, slope, offset, shoulder end, end value, two
  powers): float64 match to the reference evaluation 1e-14.
- Transport: `TonemapParameters` grew to 8 floats, a second vec4. The
  Forward+ tonemap push constant is now exactly 128 bytes; a further
  field must go to a uniform buffer.
- Defaults are the blog's except shoulder angle 0 (mid gray 0.126 instead
  of 0.067). `tonemap_white` hidden; W (4.05 by default) feeds glow.

# Numbers (RTX 3060)

- Forward+ and Mobile vs `tools/piecewise_check.py`: max 8.1e-4 (the
  half-float step near 1) over three settings including the extremes.
- Existing tonemappers bit-identical to the previous build.
- +0.002 ms Forward+, +0.001 ms Mobile at 1.95 MP.

# Open

Compatibility not validated (the fixture's readback path there is off for
every tonemapper). Per-channel hue shift in highlights is by design.
