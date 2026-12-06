# Lighting and color research: O3DE Atom, CRYENGINE, literature

This document records what was read, what it does, and what this fork chose
for each subsystem, with the reason. The goal is the look and response of
Atom and CRYENGINE through correct algorithms in Godot's own renderer
(Forward+ first), not a port of either engine and not a copy of stock Godot.

Related documents: [LIGHTING_ARCHITECTURE.md](LIGHTING_ARCHITECTURE.md),
[MATERIAL_RESPONSE.md](MATERIAL_RESPONSE.md), [COLOR_SCIENCE.md](COLOR_SCIENCE.md),
[PERFORMANCE.md](PERFORMANCE.md), [VALIDATION.md](VALIDATION.md),
[IMPLEMENTATION_ROADMAP.md](IMPLEMENTATION_ROADMAP.md).

## Sources and licenses

| Source | What was read | License | Use here |
| --- | --- | --- | --- |
| O3DE, `github.com/o3de/o3de`, development branch, commit `b0c6bb95e3e7` (2026-12-05) | Atom shader library, material, light, post and sky sources (paths below) | Apache-2.0 OR MIT | Algorithms studied; no code copied. Every implementation here is written from the math. |
| CRYENGINE source | Not available: Crytek's own `CRYTEK/CRYENGINE_ReadMe` says 5.7 LTS source is only in a private repository for account holders, and 5.0 to 5.6.7 were removed from GitHub in 2022. Unofficial mirrors redistribute withdrawn code and were not used. | CRYENGINE license | Official manual pages and Crytek talks only. |
| CRYENGINE manual (CE3 "Lighting Levels using Physically Based Shading", CE5 SVOGI, features page) | Light levels, probes, tone mapping controls, SSDO, SVOGI | Documentation | Facts cited, nothing copied. |
| Academy ACES 1.x RRT and ODT (aces-dev CTL, `rrt/RRT.ctl`, `odt/rec709/ODT.Academy.Rec709_100nits_dim.ctl` and the shared library) | Algorithm, spline coefficients, chromaticities | Academy aces-dev license (permissive, attribution) | Algorithm reimplemented in GLSL and Python; published constants used; no code copied. Cited in `tonemap_aces_reference_inc.glsl`. |
| John Hable, "Filmic Tonemapping with Piecewise Power Curves" (2017 blog post) and its reference code, johnhable/fw-public `FilmicCurve/FilmicToneCurve.cpp` | Curve form, user-to-curve parameter mapping | CC0 1.0 (public domain dedication) | Written for this engine from the published method, folded into eight shader values; cited in `environment_storage.cpp` and `tonemap_piecewise_inc.glsl`. |
| OpenColorIO 2.6 (Python package) | Built-in `ACES2065-1_to_CIE-XYZ-D65 - SDR-VIDEO_1.0` transform | BSD-3-Clause | Test oracle only, not shipped. |
| Papers and talks listed per section | Math | Various | Independent implementations. |

O3DE paths below are relative to `Gems/Atom/Feature/Common/` unless they
start with `Gems/`. "Verified" means read in source at the commit above;
"documented" means taken from official documentation only.

## 1. Pipeline overview: light to display

**Atom (verified).** Material inputs are converted from linear sRGB to
ACEScg in the shader (`Assets/Shaders/Materials/MaterialInputs/BaseColorInput.azsli`,
comment "Convert to ACEScg as that is our intermediate working space"), and
so are emissive, detail maps and the skybox. Light colors are converted on
the CPU in every light feature processor
(`Code/Source/CoreLights/*FeatureProcessor.cpp`, `TransformColor(..., LinearSRGB, ACEScg)`).
Lighting accumulates in `LightingData` (`Assets/ShaderLib/Atom/Features/PBR/Lighting/LightingData.azsli`):
direct lights per type (`Pipeline/Forward/ForwardPass*Lights.azsli`), then IBL
(`PBR/Lights/Ibl.azsli`), then `FinalizeLighting` multiplies all specular by
`specularOcclusion` and all diffuse by `diffuseAmbientOcclusion` (both are
material texture inputs, so they darken direct light too). Post: eye
adaptation, bloom, HDR color grading in ACEScc, then the display mapper
(`Assets/Shaders/PostProcessing/DisplayMapper.azsl`): AP1 to AP0, ACES
reference rendering transform (RRT), output device transform (ODT) with
segmented splines. The default is ACES
(`Code/Source/ACES/AcesDisplayMapperFeatureProcessor.cpp`,
`GetDefaultDisplayMapperConfiguration`).

**CRYENGINE (documented).** Physically based shading since 3.6. All ambient
light comes from environment probes; the constant and hemispherical ambient
terms were removed. Light levels are calibrated in lux against the tone
mapper's scene key (0.18 moderate, 0.05 dark, 0.8 very bright), with a debug
view of average luminance (`r_HDRDebug`). Output is a user-controlled filmic
curve (toe and shoulder slope, white point) with eye adaptation. SSDO adds
directional occlusion and contact shadowing from every light; SVOGI adds
large-scale occlusion and one bounce on top of IBL.

**Godot (this fork, before the work).** Linear Rec.709 working space in an
RGBA16F buffer; Forward+ clustered lights; tonemap pass with Linear,
Reinhard, Filmic (Hable 2010 fixed curve), ACES (Stephen Hill's fit) and AgX;
exposure from `CameraAttributes` (physical EV100 optional); auto exposure
from the arithmetic mean luminance, smoothed linearly.

## 2. Direct diffuse

| | Implementation |
| --- | --- |
| Atom (verified) | `DiffuseLambertian`: albedo · N·L / π · `diffuseResponse` (`PBR/Microfacet/Brdf.azsli`). `diffuseResponse = 1 − FresnelSchlickWithRoughness(N·V, F0, roughness)` (`Shaders/Materials/BasePBR/BasePBR_LightingEval.azsli`, Lagarde's roughness-aware Schlick). Disney and Titanfall diffuse exist as options. Sphere lights use the center direction for diffuse (`PBR/Lights/PointLight.azsli`): no horizon or size term. |
| CRYENGINE | Not documented in reachable sources. |
| Literature | Energy split: the diffuse layer receives what specular does not reflect. Sphere irradiance with horizon: Snyder, "Area Light Sources for Real-Time Graphics", MSR-TR-96-11 (1996); the same form in Lagarde and de Rousiers, "Moving Frostbite to PBR", SIGGRAPH 2014 course. |
| **Chosen** | Lambert · (1 − E_spec(N·V, roughness, F0)), with E_spec taken from the DFG integral the renderer already has (Forward+) or the Lazarov analytic fit (Mobile). Same idea as Atom, but the integral is exact for GGX where the Schlick-with-roughness term is an approximation. For lights with a size, exact sphere irradiance with horizon clipping (Snyder) instead of Godot's former `N·L + A` wrap. Burley and toon stay as authored. |

Why: one light must keep its energy. The furnace test showed stock Godot
returning up to 1.88× the incoming light at grazing angles; with the split
it is ≤ 1.0 everywhere (see [VALIDATION.md](VALIDATION.md)).

## 3. Specular BRDF and lights with a size

| | Implementation |
| --- | --- |
| Atom (verified) | GGX D, height-correlated Smith visibility, Schlick F (`PBR/Microfacet/Ggx.azsli`, `Brdf.azsli`). Multiple-scattering compensation `1 + F0·(1/(brdf.x + brdf.y) − 1)` (`PBR/LightingUtils.azsli`). Sphere lights: Karis representative point plus the normalization `(α / sat(α + r/(3d)))²` (`PBR/Lights/LightTypesCommon.azsli`, `GetIntensityAdjustedByRadiusAndRoughness`). The sun: direction bent toward the reflection vector, clamped to the angular radius, no normalization (`PBR/Lights/DirectionalLight.azsli`). A 512-sample reference path exists (`ApplySampled`). Rect, disk, capsule and polygon lights: LTC (`PBR/Lights/Ltc.azsli`) and representative points. Clearcoat uses Kelemen visibility `0.25/(H·L)²`. |
| CRYENGINE | Documented: area lights with shapes, "normalization of specular highlights", specular anti-aliasing by a normal-variance filter (Ryse, GDC 2014, secondary reports). |
| Literature | Karis, "Real Shading in Unreal Engine 4", SIGGRAPH 2013 (representative point). Heitz, Dupuy, Hill, Neubelt, "Real-Time Polygonal-Light Shading with Linearly Transformed Cosines", SIGGRAPH 2016. Heitz and Hill, "Real-Time Line- and Disk-Light Shading with Linearly Transformed Cosines", 2017 (sphere and disk via ellipse). Blinn, "How to Solve a Cubic Equation, Part 5", IEEE CG&A 2007. Turquin, "Practical multiple scattering compensation for microfacet models", 2019. |
| **Chosen** | GGX with height-correlated Smith and multi-scatter energy compensation (already in Godot). For lights with a size, the LTC sphere integral of Heitz and Hill on the LUT Godot already ships for area lights, with horizon clipping by the same sphere form factor. Clearcoat with a size uses the same integral. Anisotropic GGX (no LTC fit) keeps a representative point with a normalization that never brightens. |

Why not Atom's method: measured against a brute-force integral of the GGX
lobe over the sphere, the Karis normalization is 1.5 to 3× too bright at
roughness 0.1 to 0.3, and the unnormalized sun is brighter still. The LTC
sphere is within 5% (mean) of the reference at every tested roughness and
size. Point lights (size 0) take the original code path and are unchanged.
Numbers in [VALIDATION.md](VALIDATION.md); cost in [PERFORMANCE.md](PERFORMANCE.md).

Numerical work done here and not in the paper: the ellipse axes come from a
Jacobi rotation of the Gram matrix (the paper's eigenvector formula fails for
nearly circular ellipses in float32, producing NaN pixels), and the cubic
takes Blinn's smallest-magnitude root and gets the other two from Vieta's
relations, with the coefficients scaled to avoid overflow for tiny lights.
A quadric formulation that avoids the ellipse was tried and rejected: it
squares the LTC matrix and loses float32 precision at low roughness.

## 4. Environment lighting and reflection probes

| | Implementation |
| --- | --- |
| Atom (verified) | Diffuse: irradiance cubemap × albedo × `diffuseResponse`. Specular: prefiltered cubemap at a roughness mip × `(F0·brdf.x + brdf.y)` × multi-scatter. Probes: OBB parallax correction, blend between inner and outer OBB, per-probe exposure (`PBR/Lights/Ibl.azsli`). Clearcoat attenuates the base by `(1 − F_cc)²`. |
| CRYENGINE (documented) | Probes are the only ambient source. Box-shaped influence with falloff (`AttenuationFalloffMax`), sort priority for overlaps, 256 px cubemaps; regenerate twice to capture reflections of reflections. |
| Godot | Sky and `ReflectionProbe` with box projection and blend distance; SDFGI, VoxelGI, SSIL; this fork adds OSC-GI and DDGI work. |
| **Chosen** | Keep Godot's probe system (equivalent to Atom's). Apply `diffuse_response` to ambient so ambient and direct split energy the same way (done). Specular occlusion (done): Atom takes it as a material input; the fork derives it from AO, N·V and roughness with a table of the exact GGX-lobe visibility under the cone visibility model (Jimenez, Wu, Pesce, Jarabo 2016, "Practical Real-Time Strategies for Accurate Indirect Occlusion"), after the Lagarde and de Rousiers 2014 fit and cone-cone intersection measured 0.19 and 0.13 mean error against that integral. See [MATERIAL_RESPONSE.md](MATERIAL_RESPONSE.md#specular-occlusion). |

## 5. Shadows

| | Implementation |
| --- | --- |
| Atom (verified) | PCF with Castaño's bicubic 4/9/16-tap filter, ESM, ESM + PCF; normal-offset and receiver-plane depth bias; optional cascade blending (`ShaderLib/Atom/Features/Shadow/*`). No blocker search, so penumbra width does not depend on distance to the occluder. |
| CRYENGINE (documented) | Cascaded maps, per-object shadow maps, SSDO contact shadows from all lights, SVOGI indirect shadows. |
| Godot | PCF and PCSS-style soft shadows driven by light size (penumbra grows with occluder distance), normal and depth bias. |
| **Chosen** | Keep Godot's light-size soft shadows: more physical than Atom's fixed filter. The light size now also drives the shading (sections 2 and 3), so shadow softness and highlight size come from one parameter. Contact shadows fill CRYENGINE's SSDO role: Godot's screen-space pass (Bend Studio's algorithm) now runs for omni, spot and area lights as well as directional ones ([CONTACT_SHADOWS.md](CONTACT_SHADOWS.md)). |

## 6. Exposure

| | Implementation |
| --- | --- |
| Atom (verified) | Photometric units: candela, lumen, lux, nit, EV100 with K = 12.5 (`ShaderLib/Atom/Features/CoreLights/PhotometricValue.azsli`, `Code/Source/CoreLights/PhotometricValue.cpp`). Eye adaptation: goal EV = log2(average luminance / 0.18), clamped to a min and max, adapted in log2 space with separate up and down speeds (`Assets/Shaders/PostProcessing/EyeAdaptation.azsl`). A luminance histogram pass exists. |
| CRYENGINE (documented) | Scene key estimated from average luminance, calibrated against real lux levels (0.25 lx full moon to 100 000 lx direct sun). |
| Godot | Arithmetic mean of each pixel's largest channel, linear smoothing by `speed · dt` per frame, min and max luminance clamp. |
| Literature | Lagarde and de Rousiers 2014 (EV100, histogram metering with percentiles). |
| **Chosen** | Keep Godot's light units unchanged (requirement). Implemented: a log2 luminance histogram with a trimmed log average between percentiles (Lagarde and de Rousiers 2014), adapted in log2 space with frame-rate-independent `1 − exp(−speed · dt)` and separate brighter and darker speeds (Atom's up/down speeds). Written for this engine; no code copied. See [COLOR_SCIENCE.md](COLOR_SCIENCE.md#auto-exposure-histogram-metering-implemented). |

## 7. Tone mapping and color management

| | Implementation |
| --- | --- |
| Atom (verified) | Works in ACEScg. Display: ACES RRT + ODT (reference math with segmented splines; a baked LUT variant exists, `BakeAcesOutputTransformLutCS.azsl`). Grading in ACEScc. |
| CRYENGINE (documented) | Filmic curve with toe and shoulder controls and white point, plus color grading. |
| Godot | ACES is Stephen Hill's fit (a 3×3 into a space close to AP1 with the RRT saturation folded in, a rational curve, a 3×3 out). Filmic is Hable 2010 with fixed constants. AgX. |
| Literature | Academy ACES: ACEScg (S-2014-004), RRT and ODT reference transforms (aces-dev, Academy license). Hable, "Filmic Tonemapping with Piecewise Power Curves", 2017 (artist toe and shoulder, closed form). |
| **Chosen** | Working space stays linear Rec.709. Rendering in ACEScg changes every color product in the engine (textures, lights, GI, fog, particles, 2D compositing and user shaders all assume Rec.709 primaries), so it is not done without a measured benefit. Implemented: an ACES reference output transform (RRT + sRGB/Rec.709 ODT, independently written from the published math, evaluated per pixel; a LUT like Atom's baked variant was not needed at 15 µs per megapixel) next to Hill's fit; and a filmic curve with toe and shoulder controls like CRYENGINE's and Atom's, Hable's 2017 piecewise power curve (`TONE_MAPPER_PIECEWISE`, closed form, +0.002 ms). Details in [COLOR_SCIENCE.md](COLOR_SCIENCE.md). |

## 8. Sky and atmosphere

| | Implementation |
| --- | --- |
| Atom (verified) | `Gems/SkyAtmosphere`: Hillaire's model (transmittance LUT, sky-view LUT, aerial-perspective volume, ray marching), based on the MIT reference code. Earth defaults (Rayleigh, Mie, ozone). No multiple-scattering LUT: single scattering plus a ground bounce. The directional light's color is not taken from the atmosphere's transmittance. |
| CRYENGINE (documented) | Time-of-day driven sky and sun. |
| Godot | `PhysicalSkyMaterial` (analytic, no aerial perspective). |
| Literature | Hillaire, "A Scalable and Production Ready Sky and Atmosphere Rendering Technique", EGSR 2020. Bruneton and Neyret, "Precomputed Atmospheric Scattering", EGSR 2008. |
| **Chosen** | Hillaire 2020 with its multiple-scattering LUT (more complete than Atom's port), aerial perspective with per-channel transmittance (the paper stores the mean), and the sun light's color taken from the transmittance at the camera so sky and sun stay consistent. Implemented from the paper; see [ATMOSPHERE.md](ATMOSPHERE.md). |

## 9. Renderer architecture (summary)

Atom's frame graph, depth-binned tile light culling, CPU auto-instancing and
shader variant fallback are covered in the knowledge base
(`kb/research/o3de-atom-renderer.md`). For this project the relevant point is
that Godot's clustered light culling stays unchanged: lights with a size are
ordinary clustered omni and spot lights culled by range.

## 10. What gives Atom and CRYENGINE their look

From the sources above, in order of visual weight:

1. Display transform: ACES RRT + ODT (Atom), filmic toe/shoulder (CRYENGINE).
2. Ambient only from probes and GI, with directional occlusion (CRYENGINE SSDO, SVOGI).
3. Energy-consistent diffuse/specular split (both).
4. Calibrated light levels with exposure in EV.
5. A physical sky with aerial perspective (Atom).

Items 3 and the sized-light part of the BRDF are implemented here and
measured. Items 1, 2 (occlusion), 4 (metering) and 5 are in the roadmap.
