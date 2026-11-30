---
type: Finding
title: Compare OSC-GI with the path tracer, with enough diffuse bounces
description: The fork's path tracer stopped after 2 diffuse bounces; with 8, OSC-GI matches it in brightness, and the remaining error is mostly the raster's direct light.
tags: [osc-gi, pathtracer, testing]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-11-30T00:00:00Z }
---

# What happened

OSC-GI was first compared with the path tracer at its defaults and looked
30% too bright in the DDGI test project's room (23.3 dB). Splitting the
error showed OSC-GI with one bounce at 0.94x the path tracer with 2
bounces, but the path tracer gained only 6% from 2 to 8 bounces: it ended
every path after 2 diffuse bounces (`MAX_DIFFUSE_BOUNCES` in
`raytracing_inc.glsl`), whatever `--bounces` said. Its images were not
converged GI.

The limit is now `rendering/pathtracing/max_diffuse_bounces` (default 2,
unchanged for normal use; `--diffuse_bounces=8` in the DDGI test project).

# Measured (2026-11-30, RTX 5070, 960x540)

Reference: path tracer, 16 spp x 128 frames, 8 diffuse bounces.

| View | OSC-GI mean | One frame | Brightness |
| --- | --- | --- | --- |
| room | 29.9 dB | 29.4 dB | 1.035 |
| interior | 40.4 dB | 36.8 dB | 1.006 |

History length (8, 16, 32), secondary rays (32, 64) and entry size (mip
bias 2.5, 1.5) changed one-frame PSNR by at most 0.1 dB. The raster's
direct light alone against the path tracer's direct light (one bounce) is
27.0 dB and 1.19x as bright in the room: shadow maps, the open sky's
specular light, and light falloff differ. That, not OSC-GI, is now most of
the remaining error.

# Update: the 16 spp references were biased

The references above averaged tonemapped 16 spp frames and were about 6%
too dark (see [the mistake](/mistakes/averaged-tonemapped-noisy-reference.md)).
At 128 spp: room 32.8 dB, interior 40.8 dB, outdoor 33.4 dB, brightness
within 8%; the raster's direct light matches the path tracer within 2%
with Lambert diffuse (Godot's default Burley is about 8% brighter).

# How to apply

- Path traced references for GI need `--diffuse_bounces=8`.
- Debug views 3 (direct light only) and 4 (single bounce) of OSC-GI split
  an error into direct and indirect parts; do that before tuning.
- Method and numbers: modules/osc_gi/docs/TESTING.md and BENCHMARKS.md.
