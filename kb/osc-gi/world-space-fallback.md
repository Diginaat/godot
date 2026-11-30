---
type: Decision
title: World-space fallback next to the surface caches
description: A coarse world-space hash grid for the cases on-surface entries cannot cover, read only where no valid entry exists.
tags: [osc-gi, gi, world-space, proposal]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-11-30T00:00:00Z }
sources:
  - id: paper
    title: Radiance Caching with On-Surface Caches for Real-Time Global Illumination (Tatzgern et al. 2024)
    url: https://doi.org/10.1145/3675382
  - id: gi10
    title: "GI-1.0: A Fast and Scalable Two-level Radiance Caching Scheme for Real-time Global Illumination (Boisse et al. 2023)"
    url: https://ar5iv.labs.arxiv.org/html/2310.19855
  - id: brixelizer
    title: GI with AMD FidelityFX Brixelizer (GDC 2024)
    url: https://gpuopen.com/download/GDC2024_GI_with_AMD_FidelityFX_Brixelizer.pdf
  - id: unity
    title: Unity 6.7 Surface Cache GI volume override reference
    url: https://docs.unity.com/en-us/engine/6000.7/manual/lighting-overview/lighting/surface-cache-gi/volume-override-reference
  - id: lumen
    title: Lumen world cache (Epic documentation)
    url: https://dev.epicgames.com/documentation/unreal-engine/lumen-world-cache-in-unreal-engine
---

# The gap

On-surface caches only answer where an entry exists. Four cases where it
does not:

1. A ray hits a surface whose secondary entry is requested this frame;
   it is filled next frame at the earliest[^paper]. Until then: dark or
   sky-lit bounce after every disocclusion.
2. Beyond the GI distance no entries are allocated (needed for bounded
   memory).
3. Foliage and fine geometry allocate many entries; the paper's Bistro
   scene is its slowest for that reason[^paper].
4. Software tracing (distance fields) has no triangle ID, so it cannot
   find an entry.

# Proposal

A spatial hash grid of outgoing radiance (or L1 SH irradiance), keyed by
quantized position and normal octant, cells growing with distance to the
camera. Secondary updates add their result to their cell (atomics, decay
per frame); the four cases above read it. GI-1.0 uses such a hash grid as
its second level[^gi10]; Brixelizer GI keeps a coarser world-space cache
as the stable fallback[^brixelizer]; Unity has a Distance Fallback beyond
its volume[^unity]; Lumen has a world-space radiance cache for distant
light[^lumen]. Where a DDGIVolume exists, its probes can serve the far
field instead.

# Rule against leaks

World-space cells leak through thin walls, which is what on-surface
caches avoid. So the grid is never blended over a valid on-surface
entry, and the normal octant keeps the two sides of a wall in different
cells.

# Status

Built 2026-11-30 (Phase 8), as an irradiance grid: readers apply their own
albedo and emission. Read by rays where no entry answers and by pixels on
surfaces without islands; not by pixels beyond the GI distance (0.6 dB
worse outdoors than the renderer's ambient light). Against the path
tracer: MultiMesh stress view 17.9 to 23.7 dB, room indirect error 17.2%
to 12.6%. Numbers and rules: D5 in the module's DESIGN_DECISIONS.md.
