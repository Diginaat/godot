---
type: Finding
title: Specular occlusion from a table of the exact GGX-lobe visibility (Forward+)
description: Forward+ derives specular occlusion from AO, N.V and roughness with a 32^3 R8 table of the exact GGX-lobe visibility under the cone visibility model; GPU vs exact integral mean 0.0016 (roughness 0.3); the Lagarde 2014 fit and cone-cone intersection measured 0.19 and 0.13 mean error; replaces stock Godot's ambient-luminance heuristic; no measurable cost.
tags: [lighting, ambient-occlusion, specular, forward-plus, lut]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
sources:
  - id: gtao
    title: Jimenez, Wu, Pesce, Jarabo, Practical Real-Time Strategies for Accurate Indirect Occlusion, SIGGRAPH 2016 course
    url: https://blog.selfshadow.com/publications/s2016-shading-course/activision/s2016_pbs_activision_occlusion.pdf
  - id: frostbite
    title: Lagarde and de Rousiers, Moving Frostbite to Physically Based Rendering, SIGGRAPH 2014
    url: https://seblagarde.wordpress.com/2015/07/14/siggraph-2014-moving-frostbite-to-physically-based-rendering/
  - id: vndf
    title: Heitz, Sampling the GGX Distribution of Visible Normals, JCGT 2018
    url: https://jcgt.org/published/0007/04/01/
---

# What

Branch `dev-lighting`. Details in
[docs/rendering/MATERIAL_RESPONSE.md](../../docs/rendering/MATERIAL_RESPONSE.md#specular-occlusion).

- Model: visible cone around the normal with `ao = sin^2(theta_v)`[^gtao];
  SO = GGX-weighted share of reflected directions inside the cone, VNDF
  sampling with G2/G1 weights[^vndf].
- Closed forms against that integral (60 points): Lagarde 2014 fit[^frostbite]
  mean 0.187, cone-cone 0.127, cone-cone with a fitted radius 0.15-0.18 at
  mid roughness, logistic with exact moments max 0.20. A 32^3 trilinear
  table: mean 0.0024, max 0.19 only in the one-texel band of the
  smooth-surface step.
- Table axes N.V, perceptual roughness, sqrt(1 - ao); generator
  `misc/lighting_test_project/tools/make_specular_occlusion_lut.py`,
  header `servers/rendering/storage/specular_occlusion_lut.h`, binding 21
  of the Forward+ scene set. Bent-normal path, Mobile and Compatibility
  unchanged.

# Numbers (RTX 3060)

- `specocc` view vs exact: mean 0.0016 / max 0.009 (roughness 0.3),
  0.0005 / 0.0024 (0.6). Stock heuristic: 0.45 mean (it returns 1 under a
  bright sky).
- Furnace identical; perf view with 64 lights unchanged within noise.

# Open

Stock's heuristic also hid sky reflections in dark interiors without
probes; reflection normalization by the GI-to-probe irradiance ratio is
the principled replacement (roadmap follow-up).
