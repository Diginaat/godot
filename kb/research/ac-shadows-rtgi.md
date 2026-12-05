---
type: Reference
title: Ray traced GI in Assassin's Creed Shadows
description: Per-pixel quarter-resolution rays over a cascaded DDGI-style volume used as secondary-hit cache; probe G-buffer caching, per-probe lighting scale, interior planes, probe AO.
tags: [research, gi, ddgi, probes, light-leaks, open-world]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
sources:
  - id: talk
    resource: https://www.realtimerendering.com/advances/s2025/content/Advances%202025%20-%20Raytracing%20the%20world%20of%20Assassin's%20Creed%20Shadows.pdf
    title: Leblanc, Conte, Ray tracing the world of Assassin's Creed Shadows, SIGGRAPH 2025 Advances in Real-Time Rendering in Games
---

# Summary

Diffuse and specular ray traced GI over a 256 km² world with time of day,
14 weather states and 4 seasons; it ships next to a baked fallback. The
design is DDGI with per-pixel rays that use the probe volume as the cache
for secondary hits (the DDGI resampling paper's design).[^talk]

**Probe volume**:

- 5 camera cascades of 16x16x8 (about 10k probes), 2-32 m spacing,
  toroidal addressing, a forward offset in front of the camera.
- Per probe a **G-buffer** (20x20: material, normal + sun shadow, depth)
  traced through texel centers (no jitter, no temporal accumulation),
  then lit into radiance and convolved into visibility moments (10x10),
  filtered radiance (10x10) and irradiance (5x5).
- 512 or 1024 probes per frame, greedy selection: new probes from
  scrolling first (G-buffer at quarter resolution), then about 16% of the
  rest re-traced, round robin per cascade; the rest (80-84%) only
  **re-lit from the cached G-buffer**. Each probe is lit about 3 times a
  second and re-traced every 2 seconds. Lights switched on and off only
  need re-lighting.
- **Per-probe lighting scale**: each probe stores 1/average luminance.
  Probes not selected this frame get the scale updated from a sun and sky
  estimate, so a fast time-of-day change doesn't wait for their turn.
- Hits: sun + local lights + last frame's irradiance (multiple bounces).
  Misses: the radiance cache when the end point is inside the volume, else
  a small sky texture. Sun shadow from a secondary low-resolution shadow
  map (all occluders, 16-frame time slice); outside every shadow map, hits
  count as shadowed (leaks look worse than missing light).
- Visibility depth is scaled to 3x the spacing and clamped to 0..1
  before the moments are taken, which reduces leaks in inner corners.

**Per-pixel diffuse**: 1 cosine ray per pixel at quarter resolution,
screen-space march first (87% of rays start there, 49% continue in the
BVH), length tied to the probe range. Hits lit as above, misses from the
radiance probes. Output as SH (YCoCg, L1 luma, L0 chroma, 64 bits), hit
distance for RTAO; NRD-like denoiser; bilateral upscale evaluating the SH
with the full-resolution normal.

**Leaks and occlusion**:

- Probe sampling offsets: view direction, normal, and back along the ray
  (limited to half the ray length). Weights: wrap-shaded direction x
  Chebyshev visibility, weights under 0.2 crushed, x trilinear.
- Outdoor probes are so much brighter that weights can't stop the leak;
  **interior planes** (reused from the baked GI) classify probes and hit
  points, and only same-class probes are used. GI blocker meshes in caves.
- **Probe AO**: a ray shorter than the probe spacing scales the irradiance
  down (`saturate(hit / spacing x scale + bias)`), for occlusion the probe
  can't see from its one point.
- Shorter per-pixel rays with the radiance cache as fallback cut noise
  from small bright openings, at the cost of some precision.

Limits they list: uniform cascades limit detail, probe interpolation
always leaks somewhat, complex interiors stay noisy. Future work:
importance sampling, probes generated on surfaces, sparse cascades.

# For this fork

- **G-buffer caching with re-light only** would let light changes (lamps
  switched, a moving emitter) update probes without re-tracing. Our
  probes trace and shade in one step, so a lamp change costs a full trace.
- **Per-probe lighting scale** targets our weather and time-of-day lag
  (see the [stability research](/ddgi/improvements/stability-research.md)).
- **Interior planes** confirm [interior volumes](/ddgi/improvements/interior-volumes.md)
  as the fix for outdoor leaks; they found weights alone insufficient.
- **Probe AO** is cheap and matches our [contact GI](/ddgi/improvements/contact-gi.md) idea.
- Deterministic texel-center rays in the probe G-buffer match ADGI's
  dynamic rays ([ADGI](/research/adaptive-ddgi.md)): no sampling noise in
  what gets cached.

[^talk]: Leblanc and Conte 2025, slides 11-137
