---
type: Finding
title: Area-light shadows vanish on coarse meshes (single-paraboloid projection)
description: AreaLight3D renders its shadow map with a vertex-only paraboloid projection; a large floor (two 20 m triangles) gets wrong depths, and the default soft-shadow path (light_size 0.5) then finds the floor as a blocker everywhere and drops the real shadows (275 shadowed pixels instead of 13 323). Present in the previous build too; open.
tags: [shadows, area-light, paraboloid, bug, open]
status: draft
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What

Found while validating [contact shadows](/project/contact-shadows-all-lights.md).
A paraboloid projection bends only vertices; triangles are rasterized
linearly between them, so large triangles get wrong depths. Omni lights
default to cube shadows converted to paraboloids afterwards, which avoids
it; area lights render the paraboloid directly.

# Evidence

Same scene, five thin pillars on the floor, area light 1 m up:

| Case | Shadowed floor pixels |
| --- | --- |
| Soft (light_size 0.5), floor 2 triangles | 275 |
| Soft, floor subdivided 200x | 10 343 |
| Hard (light_size 0), floor 2 triangles | 13 323 |
| Omni, light_size 0.5, floor 2 triangles | 11 773 |

The previous build (atmosphere archive) gives the same 275.

# Next

Render area-light shadows like omni cube shadows (six faces, then the
paraboloid conversion), or tessellate on the fly. Roadmap row in
[IMPLEMENTATION_ROADMAP.md](../../docs/rendering/IMPLEMENTATION_ROADMAP.md).
