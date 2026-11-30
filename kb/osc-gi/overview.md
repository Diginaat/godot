---
type: Overview
title: OSC-GI overview
description: The on-surface radiance cache GI module, its design in this renderer and its state.
tags: [osc-gi, gi, raytracing]
status: draft
generated: { by: claude_code/claude-opus-5-5, at: 2026-11-30T00:00:00Z }
sources:
  - id: paper
    title: Radiance Caching with On-Surface Caches for Real-Time Global Illumination (Tatzgern et al., Proc. ACM CGIT 7(3), 2024)
    url: https://doi.org/10.1145/3675382
  - id: krivanek
    title: Radiance Caching for Efficient Global Illumination Computation (Krivanek et al., IEEE TVCG 2005)
    url: https://dcgi.fel.cvut.cz/publications/2005/krivanek-tvcg-rceg/
---

# What

Two directional radiance caches stored on mesh surfaces in texture space:
primary entries (incoming radiance, 8 x 8 directions) where the camera
sees surfaces, secondary entries (outgoing radiance) where their rays
hit, sampling each other for multi-bounce light[^paper]. The pixel is
shaded from the primary cache with its own normal and material, as in
radiance caching[^krivanek].

# State (2026-11-30)

On branch `dev-scgi`, Phases 0 to 7 built: islands built in the background from GPU buffers, primary and secondary radiance caches on the GPU (hash table, free list, eviction, rotating updates), multi-bounce diffuse light, light and emissive mesh sampling, change detection, bilinear resolve with a cache-space filter, and reflections (sharp rays, glossy from filtered SH). Against the path tracer with 8 diffuse bounces: room 30.3 dB, interior 40.4 dB, brightness within 5%. Phase 8 part 1: moved instances keep their entries, secondary entries grow with distance (outdoor 8,466 live blocks). The world-space fallback grid (D5) covers surfaces without islands (MultiMesh, procedural). Next: streaming, foliage, the raster direct light against the path tracer. Exact state:
[IMPLEMENTATION_STATUS.md](../../modules/osc_gi/docs/IMPLEMENTATION_STATUS.md).

# How it fits

- The GI slot after the depth prepass (where DDGI runs) fills the ambient
  and reflection buffers; OSC-GI writes the same, so material shading is
  unchanged.
- Hits reuse `RenderRaytracing` (TLAS, geometry addresses, bindless
  materials, lights, emitters); no second scene database.
- Vulkan with ray queries only, like DDGI and the path tracer.
- xatlas is editor only here, so islands come from the module's own
  builder that runs in games too.

# Design records

Decisions D1 to D14 in
[DESIGN_DECISIONS.md](../../modules/osc_gi/docs/DESIGN_DECISIONS.md),
research in [RESEARCH.md](../../modules/osc_gi/docs/RESEARCH.md).
