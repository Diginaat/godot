---
type: Finding
title: ACES Reference tonemapper (RRT + Rec.709 100 nit dim ODT), evaluated per pixel
description: TONE_MAPPER_ACES_REFERENCE (value 5) evaluates the ACES 1.x RRT and Rec.709 ODT analytically on Forward+, Mobile and Compatibility; GPU vs OpenColorIO within 6.6e-4 on 256 colors (Forward+, Mobile), 0.18 gray to 0.104; +15 us per megapixel on an RTX 3060, other tonemappers unchanged.
tags: [color, tonemapping, aces, forward-plus, mobile]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
sources:
  - id: aces
    title: Academy ACES 1.x reference transforms (aces-dev, RRT and ODT CTL)
    url: https://github.com/ampas/aces-dev
  - id: ocio
    title: OpenColorIO 2.6 built-in transform ACES2065-1_to_CIE-XYZ-D65 - SDR-VIDEO_1.0
    url: https://opencolorio.org
---

# What

Branch `dev-lighting`. Details in
[docs/rendering/COLOR_SCIENCE.md](../../docs/rendering/COLOR_SCIENCE.md),
numbers in [VALIDATION.md](../../docs/rendering/VALIDATION.md#tonemapping)
and [PERFORMANCE.md](../../docs/rendering/PERFORMANCE.md#tonemapping).

- One shared include, `shaders/effects/tonemap_aces_reference_inc.glsl`,
  used by the Forward+ and Mobile tonemap passes and the GLES3 tonemap
  include. Written from the published algorithm[^aces]; no code copied.
- Exact simplifications: the RRT's AP1 to AP0 and the ODT's AP0 to AP1
  cancel; the dim-surround step is a scale of AP1 RGB by `Y^-0.0189`; the
  ODT's last four matrices fold into one (it equals Hill's `odt_to_rgb`).
- Analytic instead of the planned 3D LUT: +0.028 ms on Forward+ at 1.95
  megapixels (about 0.12 ms at 4K), +0.044 ms on Mobile, no bindings and no
  interpolation error.
- No exposure bias: 0.18 displays at 0.104. Godot's ACES (Hill) has a 1.8
  bias, so about +0.85 EV is needed to match its mid-gray. Glow's white is
  0.18 x 2^6.5 = 16.29.

# Validation

- Float64 reference vs OpenColorIO[^ocio]: max 1.7e-5 (two independent
  implementations agree).
- GPU (Forward+, Mobile) vs both: max 6.6e-4, the half-float readback step
  near 1.0. GLSL formulas emulated in float64: 1.2e-8.
- Compatibility: compiles and runs, not validated numerically; every
  tonemapper there differs from Forward+ the same way in this fixture.
- Script: `misc/lighting_test_project/tools/aces_check.py`.

[^aces]: Academy ACES 1.x RRT and Rec.709 100 nit dim ODT.
[^ocio]: Used as a test oracle only.
