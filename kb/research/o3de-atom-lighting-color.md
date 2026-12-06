---
type: Reference
title: O3DE Atom lighting, materials and color - read in source
description: How Atom shades and displays a pixel, verified in source at commit b0c6bb95e3e7 - ACEScg working space, diffuseResponse split, Karis sphere specular, LTC area lights, IBL, PCF/ESM shadows, EV100 eye adaptation, ACES RRT+ODT display mapper, Hillaire sky without the multiple-scattering LUT.
tags: [research, o3de, lighting, color, aces, brdf, area-lights, exposure, atmosphere]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
sources:
  - id: o3de
    resource: https://github.com/o3de/o3de
    title: O3DE development branch, commit b0c6bb95e3e7 (2026-12-05), Apache-2.0 OR MIT
---

# Summary

Full comparison with CRYENGINE and the choices for this fork are in
[docs/rendering/RESEARCH.md](../../docs/rendering/RESEARCH.md). Key points,
paths under `Gems/Atom/Feature/Common/`[^o3de]:

- **Working space ACEScg.** `BaseColorInput.azsli` converts albedo from
  linear sRGB ("our intermediate working space"); light colors are
  converted on the CPU in every light feature processor.
- **Diffuse/specular split.** `diffuseResponse = 1 - FresnelSchlickWithRoughness(N.V, F0, roughness)`
  for direct and IBL diffuse. This fork uses the same idea with the exact
  DFG integral.
- **Sphere lights.** Karis representative point with
  `saturate(a + r/(3d))` normalization squared (`LightTypesCommon.azsli`).
  Measured here as 1.5 to 3x too bright at roughness 0.1 to 0.3, see
  [sized light shading](/project/sized-light-ltc-sphere.md). The sun bends
  the direction toward R, clamped to its angular radius, without
  normalization. Rect, disk, polygon lights use LTC.
- **Occlusion.** `FinalizeLighting` multiplies all specular by
  specularOcclusion and all diffuse by diffuseAmbientOcclusion (material
  inputs), direct light included.
- **IBL.** Prefiltered cubemap x (F0*brdf.x + brdf.y) x multi-scatter;
  probes with OBB parallax and inner/outer blend.
- **Shadows.** PCF (bicubic 4/9/16 tap), ESM, ESM+PCF. No blocker search.
- **Exposure.** EV100 (K = 12.5); eye adaptation in log2 space with separate
  up/down speeds; histogram pass available.
- **Display.** ACES reference RRT + ODT with segmented splines, the default
  (`AcesDisplayMapperFeatureProcessor.cpp`). Grading in ACEScc.
- **Sky.** `Gems/SkyAtmosphere`: Hillaire's model from the MIT reference
  code (transmittance, sky-view, aerial-perspective LUTs) but no
  multiple-scattering LUT, and the sun light color is not taken from
  transmittance.

# For this fork

The look comes mostly from the ACES output transform, the energy split and
probe-only ambient. Adopted: energy split, better sized lights. Planned:
ACES reference output transform, exposure metering, specular occlusion,
Hillaire atmosphere with multiple scattering. Not adopted: ACEScg working
space (cost of auditing every color source in the engine).
