---
type: Finding
title: OSC-GI world-grid producers must publish total and indirect irradiance together
description: Four-vec4 cell payloads and RGBA32F pixel metadata repair the local persistent world grid; optional re-spirv warnings do not indicate GLSL failure.
tags: [osc-gi, shaders, layout, world-grid, validation]
status: stable
generated: { by: opencode/gpt-6.1-sol, at: 2026-12-17T00:00:00Z }
---

# Finding

Reflection GLSL had a missing opening parenthesis. The variant group failed,
so the reported variant zero was not the actual faulty branch. The local
four-vec4 layout also needed consistent allocation, budgeting, and producers.

Ray bounces require total incident irradiance; raster diffuse requires
indirect-only irradiance to avoid adding raster direct light twice. The
standalone grid update originally advanced only total history. Both writers
now use one finite-checked helper. CPU supplies the stride to GLSL.

Pixel weights also carry the cell index and surface coverage: RGBA32F is
necessary, including exact integer indices (current limit 2^20 cells).
Fallback-off must retain valid surface coverage.

# Proof and limits

`devtools/test/osc_gi_shaders.ps1`: seven cases, 180 frames each, Vulkan API
validation on RTX 3060; ten variants compile, screenshots produced, no API or
shader errors. Grid-only counters confirm zero surface blocks and nonzero
grid updates. Fixed-grid cells remain visible; no quality/parity claim.

`OpTypeForwardPointer is not supported yet.` comes from
`thirdparty/re-spirv/re-spirv.cpp`. The Vulkan driver skips optional optimization
when parsing fails and retains original SPIR-V. Do not treat this as the GLSL
compile failure or modify the third-party parser as part of the layout repair.
