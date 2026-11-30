---
type: Decision
title: OSC-GI has no software tracing
description: Lighting every ray hit from the world grid (what a distance-field tracer could do) loses 0.2 to 6.4 dB against the path tracer, so OSC-GI keeps hardware ray queries only.
tags: [osc-gi, gi, software-tracing, decision, measurement]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-11-30T00:00:00Z }
sources:
  - id: paper
    title: Radiance Caching with On-Surface Caches for Real-Time Global Illumination (Tatzgern et al. 2024)
    url: https://doi.org/10.1145/3675382
---

# Question

Could OSC-GI trace in software (distance fields or a compute BVH) for
GPUs or drivers without hardware ray tracing?

# Measurement

A distance-field hit has no triangle, so it cannot find its on-surface
cache entry; only the world grid ([world-space fallback](/osc-gi/world-space-fallback.md))
can light it. OSC-GI's debug view 5 (World Grid Hits) does exactly that
with the hardware tracer's exact hits, the best case for a software
tracer. Against 128 spp path traced references
([how](/osc-gi/pathtracer-reference.md)), 960x540, Medium:

| View | Surface caches | Grid hits only |
| --- | --- | --- |
| room | 32.9 dB | 31.3 dB |
| interior (closed house, one window) | 40.7 dB | 34.3 dB |
| outdoor | 33.4 dB | 32.3 dB |
| stress (MultiMesh, already grid) | 24.8 dB | 24.6 dB |
| bleed | 33.6 dB | 32.5 dB |

Time saved: only the secondary pass, 0.04 to 0.25 ms at 1080p on an RTX
5070; the software tracer's own cost would come on top.

# Decision

Not built. Multi-bounce light in closed rooms needs the on-surface
entries; a real distance-field tracer adds leaks and loses thin and
alpha-tested geometry on top of the measured loss. GPUs without hardware
ray tracing keep SDFGI and VoxelGI. The engine's D3D12 driver lacks ray
tracing in software, not hardware; DXR there is the way to bring OSC-GI
to D3D12.

# How to apply

Before proposing a software tracer again, rerun debug view 5 against the
path tracer: it bounds what any tracer without triangle hits can reach.
