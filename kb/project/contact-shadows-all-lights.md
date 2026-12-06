---
type: Finding
title: Screen-space contact shadows for omni, spot and area lights
description: Godot's Bend-style contact shadow pass now also runs for up to 8 positional lights per view (rays converge on the light's position), clipped to each light's range on screen; 95-97 % of contact-shadowed pixels lie inside the shadow-map shadow for every light type, and a full-screen positional pass costs what a directional one does (0.48 vs 0.45 ms at 2560x1440, RTX 3060).
tags: [shadows, contact-shadows, sscs, forward-plus, validation, performance]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
sources:
  - id: bend2023
    title: Graham Aldridge, Bend Studio's screen space shadows, SIGGRAPH 2023 Advances in Real-Time Rendering course
---

# What

Branch `dev-lighting`. Details, tables and limits in
[docs/rendering/CONTACT_SHADOWS.md](../../docs/rendering/CONTACT_SHADOWS.md).

- The existing pass[^bend2023] already handled converging and diverging
  rays; stock Godot fed it directional lights only. Positional lights pass
  their view-space position with w = 1.
- Up to 8 shadowed lights that allow contact shadows, ranked by distance
  to the camera minus range, each get one layer after the directional
  layers. The layer reaches the shader in `LightData.sscs_index` (old
  padding), tagged with a per-render pass counter so stale layers are never
  read.
- Shading: `min(shadow_map, mix(1, contact, shadow_opacity))` in the omni,
  spot and area blocks, Forward+ only.
- Clip: the range sphere's projected box bounds both the dispatch tiles
  and a per-group early exit.

# Measured

`--view=contact` + `tools/contact_check.py`: precision 95.0-96.8 % for
omni, spot, area and directional, also with red omni + green spot + blue
directional in one frame (one light per channel); disallowed lights 0
pixels; directional unchanged within run-to-run noise. Cost at 3.7 MP,
Medium length: 0.45 ms directional, 0.48 ms one full-screen omni, 0.14 ms
per light for range 0.5 m (the clip took that from 0.18). Off: perf view
unchanged.

# Lessons

- The area-light reference shadow was missing, not the contact shadow: see
  [area-light paraboloid shadows](/project/area-light-paraboloid-shadows.md).
- See [frame analysis in GDScript](/mistakes/gdscript-pixel-loops-for-frame-analysis.md)
  and [one light per color channel](/successes/one-light-per-color-channel.md).
