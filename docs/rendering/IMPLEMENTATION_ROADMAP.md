# Implementation roadmap

Phases follow the project brief. Forward+ first; Mobile must compile and
stay correct. Light units and clustering are not changed.

## Status

| Phase | Item | Status | Doc |
| --- | --- | --- | --- |
| A, investigation | Atom source study (lighting, materials, IBL, shadows, exposure, display, sky) | Done | [RESEARCH.md](RESEARCH.md) |
| A | CRYENGINE study (official manual and talks; source is not public) | Done for available material | [RESEARCH.md](RESEARCH.md) |
| B, foundation | Test scene: furnace, sphere light, terminator, materials, perf | Done | [VALIDATION.md](VALIDATION.md) |
| B | Brute-force references (float64) | Done | [VALIDATION.md](VALIDATION.md) |
| C, materials and lighting | Diffuse/specular energy split, direct and ambient | Done, measured | [MATERIAL_RESPONSE.md](MATERIAL_RESPONSE.md) |
| C | Sized lights: sphere irradiance, LTC sphere specular, clearcoat, anisotropic | Done, measured | [MATERIAL_RESPONSE.md](MATERIAL_RESPONSE.md) |
| C | Specular occlusion from AO | Done, measured: GPU vs exact integral within 0.0016 mean, no measurable cost | [MATERIAL_RESPONSE.md](MATERIAL_RESPONSE.md#specular-occlusion) |
| D, environment and shadows | ACES reference output transform | Done, measured: GPU vs OpenColorIO within 6.6e-4, +15 µs per megapixel | [COLOR_SCIENCE.md](COLOR_SCIENCE.md#aces-reference-tonemapper-implemented) |
| D | Filmic curve with toe/shoulder controls | Done, measured: GPU vs reference curve within half-float readback, +0.002 ms | [COLOR_SCIENCE.md](COLOR_SCIENCE.md#piecewise-tonemapper-implemented) |
| D | Exposure: log2 adaptation, histogram metering | Done, measured: spot-insensitive, frame-rate independent, 0.063 ms at 1.95 MP | [COLOR_SCIENCE.md](COLOR_SCIENCE.md#auto-exposure-histogram-metering-implemented) |
| D | Physical sky and atmosphere (Hillaire 2020) with aerial perspective and sun transmittance | Done, measured: vs an independent reference within 2.5 % by day, 9.8 % at twilight; +0.095 ms at 3.7 MP | [ATMOSPHERE.md](ATMOSPHERE.md) |
| D | Contact shadows (screen-space, all lights) | Done, measured: 95–97 % of contact-shadowed pixels inside the shadow-map shadow for every light type; one full-screen light costs what a directional pass costs (0.48 vs 0.45 ms at 3.7 MP) | [CONTACT_SHADOWS.md](CONTACT_SHADOWS.md) |
| D | Area-light shadows on coarse meshes: render them like omni cube shadows (the paraboloid projection loses shadows on large triangles) | Open | [CONTACT_SHADOWS.md](CONTACT_SHADOWS.md#found-on-the-way-area-light-shadows-on-coarse-meshes) |
| E, validation and optimization | Point-light regression | Fixed: +0.5%, at noise level (was +5%) | [PERFORMANCE.md](PERFORMANCE.md#point-light-regression) |
| E | Other GPUs (GTX 1060/1660, AMD, Intel) | Not possible on the test machine | [PERFORMANCE.md](PERFORMANCE.md) |
| E | Matched-scene comparison against Atom | Open | [VALIDATION.md](VALIDATION.md) |

## Next steps, in order

1. ~~**Point-light regression.**~~ Fixed with a specialization constant.
2. ~~**ACES reference output transform.**~~ `TONE_MAPPER_ACES_REFERENCE`,
   evaluated analytically instead of the planned LUT. See
   [COLOR_SCIENCE.md](COLOR_SCIENCE.md).
3. ~~**Exposure.**~~ Histogram metering with percentiles and log2
   adaptation with separate speeds, now the default metering. See
   [COLOR_SCIENCE.md](COLOR_SCIENCE.md).
4. ~~**Specular occlusion.**~~ A table of the exact GGX-lobe visibility
   under the cone model replaces the ambient-luminance heuristic on
   Forward+; both closed forms were measured and rejected. See
   [MATERIAL_RESPONSE.md](MATERIAL_RESPONSE.md#specular-occlusion).
   Follow-up, not scheduled: the stock heuristic also hid sky reflections
   in dark interiors without reflection probes. The principled fix is to
   scale probe reflections by the ratio of local GI irradiance to the
   probe's own irradiance (reflection normalization).
5. ~~**Filmic curve controls.**~~ `TONE_MAPPER_PIECEWISE`, Hable's 2017
   piecewise power curve with toe and shoulder controls. See
   [COLOR_SCIENCE.md](COLOR_SCIENCE.md#piecewise-tonemapper-implemented).
6. ~~**Atmosphere.**~~ `Environment.atmosphere_*`: transmittance,
   multiple-scattering, sky-view and per-channel aerial-perspective tables,
   with the directional light's color taken from transmittance at the
   camera. See [ATMOSPHERE.md](ATMOSPHERE.md).
7. ~~**Contact shadows** from all lights.~~ The existing screen-space pass
   now also runs for omni, spot and area lights, up to 8 per view, clipped
   to each light's range on screen. See [CONTACT_SHADOWS.md](CONTACT_SHADOWS.md).

Each step: test first in `misc/lighting_test_project`, measure against the
archived baseline, archive the tested build, update these documents and
the knowledge base.
