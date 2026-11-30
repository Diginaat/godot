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

Foundation only, on branch `dev-scgi`: settings and presets, capability
check, equal-area hemisphere mapping, SH irradiance, the CPU model of the
block allocator, and a surface island builder with decoupled triangle ID
grids (mip bias -2), all unit tested. Phase 1b added the renderer hook (`RenderGIProviderRD`,
asked before DDGI) and `Environment.osc_gi_enabled`; the module keeps
per-view state where OSC-GI is on and frees it when turned off. It
renders nothing yet. Exact state:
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

Decisions D1 to D7 in
[DESIGN_DECISIONS.md](../../modules/osc_gi/docs/DESIGN_DECISIONS.md),
research in [RESEARCH.md](../../modules/osc_gi/docs/RESEARCH.md).
