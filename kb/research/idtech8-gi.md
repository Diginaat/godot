---
type: Reference
title: idTech 8 global illumination (Doom - The Dark Ages)
description: Visibility-only probe rays shaded once in a hash-grid world radiance cache, cascaded irradiance volumes, a quarter-resolution final gather into per-pixel SH, a world-space cascaded light grid.
tags: [research, gi, probes, radiance-cache, final-gather]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
sources:
  - id: talk
    resource: https://www.advances.realtimerendering.com/s2025/content/SOUSA_SIGGRAPH_2025_Final.pdf
    title: Sousa, Fast as Hell - idTech 8 Global Illumination, SIGGRAPH 2025 Advances in Real-Time Rendering in Games
---

# Summary

Replaced lightmaps and baked probes for levels 4-10x larger than Doom
Eternal's; 60 Hz on every platform down to Xbox Series S. Indiana Jones
and the Great Circle shipped an earlier version.[^talk]

Frame: update light grid -> sample world visibility -> shade the world
radiance cache -> update irradiance volumes -> final gather -> denoise ->
upscale. Transparencies read a froxel irradiance volume filled during the
volumetric fog pass.

- **Cascaded light grid**: world-space clustered binning, 16x16x16 cells x
  8 exponential cascades (first: 32 m, 2 m cells), up to 64 ids per cell
  (lights, reflection probes, decals); one async dispatch, about 0.1 ms
  on PC. Lights every ray hit.
- **Irradiance volumes**: 6 camera cascades of 16x16x16 plus hand-placed
  local 10x10x10 volumes, probes at cell centers. One cascade and one local
  volume updated per frame. Probes trace **visibility only**: 64/32/16
  ray queries by platform, storing a packed hit (128 bits: shader binding
  table index, instance, primitive, barycentrics, distance).
- **World radiance cache**: every hit registers a cell in a spatial hash
  (25 cm cells, cell size doubling with camera distance, linear probing on
  collision, 14 MB). Each active cell is shaded once, per shader, with the
  raster lighting code and last frame's irradiance volumes (multiple
  bounces). About 20k cells shaded per frame and reused for several frames.
- **Probe update**: one compute pass, 8x8 rays per probe in groupshared,
  irradiance from cache cells (sky on miss), blended with the previous
  value; RGB9E5 irradiance and RG16F visibility, octahedral 8x8 tiles
  (DDGI layout), 64 MB, 0.08 ms.
- **Final gather**: 1 cosine ray per pixel at half or quarter resolution.
  Hit inside the frustum and not occluded: use the screen. Else a valid
  world cache cell. Else the irradiance volumes. No shading here. Stored as
  2-band SH per pixel (three RGBA16F), so normal maps keep detail.
- **Denoise and upscale**: separable bilateral gaussian (normal, depth,
  hit distance), 4-tap Poisson bilateral upscale, temporal filter
  `new = (n prev + curr) / (n + 1)`, `n = min(n + 1, n_max)`. Directional
  occlusion (ray-marched, includes POM) brings back small detail.
- Avoid R11G11B10F for irradiance: color shift, banding, no pure white.
- Cost: about 1.7-2.1 ms serial on consoles and PC (final gather and
  upscale are the largest parts).

# For this fork

- "Trace visibility, shade in a cache" is how they afford short probe
  ray budgets; our probes shade every hit in the closest hit shader. A
  world radiance cache would also give
  [screen-space probes](/ddgi/improvements/screen-space-probes.md) or a
  per-pixel gather something to read.
- The per-pixel final gather with SH output is the shipped form of the
  near-field rays we removed. Differences from ours: no per-pixel history
  for the rays themselves (they read caches), denoise in SH, and a strict
  fallback order. Read [near-field camera spots](/ddgi/findings/near-field-camera-spots.md)
  before trying it again.
- RGB9E5 for the irradiance atlas if we ever lower its precision.

[^talk]: Sousa 2025, slides 11-31
