---
type: Finding
title: Physically based atmosphere (Hillaire 2020) with per-channel aerial perspective and sun transmittance
description: Environment.atmosphere_* renders Hillaire's atmosphere on Forward+ (sky, reflections, aerial perspective) and Mobile (sky); within 2.5 % of an independent numpy reference by day and 9.8 % at twilight after widening the multiple-scattering table to 128 columns in mu; +0.095 ms at 2560x1440 (RTX 3060).
tags: [atmosphere, sky, aerial-perspective, forward-plus, mobile, validation]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
sources:
  - id: hillaire2020
    title: Sébastien Hillaire, A Scalable and Production Ready Sky and Atmosphere Rendering Technique, EGSR 2020
    url: https://doi.org/10.1111/cgf.14050
  - id: bruneton2008
    title: Eric Bruneton and Fabrice Neyret, Precomputed Atmospheric Scattering, EGSR 2008
    url: https://doi.org/10.1111/j.1467-8659.2008.01245.x
  - id: hillaire2015
    title: Sébastien Hillaire, Physically Based and Unified Volumetric Rendering in Frostbite, SIGGRAPH 2015 course
---

# What

Branch `dev-lighting`. Details, tables and limits in
[docs/rendering/ATMOSPHERE.md](../../docs/rendering/ATMOSPHERE.md).

- Model[^hillaire2020]: transmittance (Bruneton mapping[^bruneton2008]),
  multiple-scattering, sky-view and aerial-perspective tables, energy
  conserving segment integration[^hillaire2015]. Written from the papers.
- The background is space behind the atmosphere: dimmed by transmittance,
  scattering added in `sky.glsl` after the brightness multiply.
- Aerial perspective stores per-channel transmittance (the paper stores the
  mean) and is applied behind Godot's fog in the Forward+ scene shader.
- Directional lights in `SKY_MODE_LIGHT_AND_SKY` are tinted on the CPU by
  the transmittance from the camera, from the same medium, so the scene's
  sun and the sky's sun agree. Light units unchanged; energy is the
  illuminance at the top of the atmosphere.

# Measured

Against `tools/atmosphere_check.py` (numpy, no shared code), linear HDR
readback: sun 20° max 1.9 %, 60° 1.6 %, camera at 10 km 2.5 %, sun 2°
6.8 %, sun −4° 9.8 %. Cost +0.095 ms at 2560x1440 with it on; off, no
change beyond layout noise against the previous build (RTX 3060).

# Lessons

- Twilight needs a fine multiple-scattering table in the light's zenith
  cosine: 32 columns gave 30–100 % errors at −4°, and the reference moved
  identically when limited to 32. 128 columns: 9.8 %.
- Slices of a squared-distance froxel volume must be blended by distance
  near the camera (values are linear in distance there); blending by the
  slice coordinate gave 13 % too much haze at 100 m.
- See [the horizon mistake](/mistakes/horizon-acos-for-asin.md) and
  [the independent reference](/successes/independent-numeric-atmosphere-reference.md).
