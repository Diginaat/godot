---
type: Reference
title: CRYENGINE - source not available, documented facts only
description: CRYENGINE source is no longer public (5.7 LTS behind an account, 5.0-5.6.7 withdrawn in 2022); facts on light levels, probes, tone mapping, SSDO and SVOGI come from the official manual.
tags: [research, cryengine, license, lighting, tone-mapping]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
sources:
  - id: readme
    resource: https://github.com/CRYTEK/CRYENGINE_ReadMe
    title: Crytek, CRYENGINE ReadMe repository
  - id: pbs
    resource: https://cryengine.com/docs/static/engines/cryengine-3/categories/1114113/pages/14288606
    title: CRYENGINE 3 manual, Lighting Levels using Physically Based Shading
  - id: vis
    resource: https://cryengine.com/features/view/visuals
    title: CRYENGINE features, visuals
---

# Access

The official GitHub repository is gone. Crytek's ReadMe says 5.7 LTS is in a
private repository for CRYENGINE.com account holders, and 5.0 to 5.6.7 were
removed in May 2022[^readme]. Unofficial mirrors redistribute withdrawn code:
do not use them. Use the manual and Crytek talks only, ideas only.

The CE5 manual pages return only navigation to automated fetches; the CE3
pages and the features page load.

# Documented facts

- Since 3.6 all ambient light comes from environment probes; constant and
  hemispherical ambient were removed[^pbs].
- Light levels are calibrated in lux against the tone mapper's scene key:
  0.25 lx full moon, 400 lx clear sunrise, 15 000 lx overcast, 20 000 lx
  sun-lit shadow, 100 000 lx direct sun. Key 0.05 dark, 0.18 moderate, 0.8
  very bright; `r_HDRDebug=1` shows average luminance[^pbs].
- Probes: box influence with `AttenuationFalloffMax`, sort priority,
  256 px cubemaps, generate twice for reflections of reflections[^pbs].
- Filmic tone mapping with toe/shoulder slope and white point; SSDO with
  per-light colored occlusion and contact shadows; SVOGI adds large-scale
  occlusion and one bounce on top of IBL[^vis].

[^readme]: Crytek, CRYENGINE ReadMe.
[^pbs]: CRYENGINE 3 manual, Lighting Levels using Physically Based Shading.
[^vis]: CRYENGINE features page, visuals.
