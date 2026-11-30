---
type: Reference
title: Unity Surface Cache GI
description: Unity 6.7 beta's surface cache GI as its documentation describes it, and what OSC-GI takes from it.
tags: [osc-gi, gi, unity, research]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-11-30T00:00:00Z }
sources:
  - id: overview
    title: Unity 6.7 manual, Surface Cache GI
    url: https://docs.unity.com/en-us/engine/6000.7/manual/lighting-overview/lighting/surface-cache-gi
  - id: intro
    title: Unity 6.7 manual, Surface Cache GI introduction
    url: https://docs.unity.com/en-us/engine/6000.7/manual/lighting-overview/direct-and-indirect-lighting/lightmapping/surface-cache-gi-introduction
  - id: reference
    title: Unity 6.7 manual, Surface Cache GI volume override reference
    url: https://docs.unity.com/en-us/engine/6000.7/manual/lighting-overview/lighting/surface-cache-gi/volume-override-reference
  - id: troubleshoot
    title: Unity 6.7 manual, Surface Cache GI troubleshooting
    url: https://docs.unity.com/en-us/engine/6000.7/manual/lighting-overview/lighting/surface-cache-gi/troubleshoot
---

# What the docs say (read 2026-11-30)

- URP only; indirect diffuse only, no specular, transparent surfaces get
  only the ambient probe[^intro].
- Patches on camera-visible surfaces inside a volume, in cascades; each
  frame patches cast rays, and a ray reads the light stored where it hits
  (multi-bounce); accumulated over frames, blended across neighbors, then
  resolved to a full-screen indirect buffer[^intro]. Whether patches hold
  irradiance or directional radiance is not stated.
- Settings: Low to Ultra and Custom presets (Low: single bounce, no
  spatial filter, coarsest grid; High adds Distance Fallback), volume
  size, resolution, cascades, sample count, warm-up multiplier, multi
  bounce, "Bounce Patch Allocation" (patches where rays hit), temporal and
  spatial filtering, screen lookup samples and denoise passes[^reference].
- Distance Fallback: a real-time global probe from environment light
  beyond the volume[^reference].
- Hardware ray tracing on DX12, compute ray tracing elsewhere[^intro].
- Alpha-clipped triangles are opaque; skinned meshes receive but do not
  bounce; single-plane walls leak; significant VRAM for its own copy of
  mesh and surface color data[^intro][^troubleshoot].

# What OSC-GI takes

- A bounded GI distance with a far fallback (our D5, with DDGI or a hash
  grid instead of one global probe).
- Presets that move sample counts, grid size and filtering together.
- A warm-up multiplier for new entries (the paper updates new entries
  every frame; a higher first-update ray count is worth measuring).
- A patch boundary debug view (Unity's "Cell Index").

What it avoids: area patches shared by both sides of a single-plane wall.
OSC-GI islands are split by face normal, so the two sides of a wall are
different entries; a single-plane wall seen from both sides has one face
normal, so this still needs a test (planned: the thin-wall scene).
