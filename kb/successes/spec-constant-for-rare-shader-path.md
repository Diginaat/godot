---
type: Success
title: Specialization constant for a rarely used light path
description: Sized-light shading behind a Forward+ specialization constant set per frame from the light buffers; point-light scenes back to baseline cost (+0.5%) with identical images.
tags: [success, performance, shaders, lighting, forward-plus]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What worked

Code that most frames never execute still costs registers in a hot loop.
Godot already gates area lights per frame (`cluster_has_area_light`).
The same pattern for sized lights: `LightStorage::update_light_buffers()`
records whether any directional, omni or spot light has a size, and
`RenderForwardClustered` sets `use_light_size` in the base specialization.
Point-light frames went from +5% to +0.5% over baseline; the sized-light
images are bit-for-bit the same metrics as before.

# When to use

A per-frame scene property decides whether a costly path can run at all.
The ubershader reads the same bit from push constants, so the first frame
with the feature is correct while its specialized pipelines compile.
See [the project finding](/project/sized-light-ltc-sphere.md).
