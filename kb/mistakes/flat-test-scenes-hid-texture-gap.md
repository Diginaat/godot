---
type: Mistake
title: Flat-colored test scenes hid that OSC-GI's rays ignored textures and alpha
description: Every OSC-GI test view used plain material colors, so nine phases of path tracer comparisons never showed that ray hits used the material color only and treated alpha-scissor foliage as solid.
tags: [mistake, testing, osc-gi, pathtracer, textures]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-11-30T00:00:00Z }
---

# What happened

OSC-GI's rays (secondary cache, world grid, reflections, shadow rays)
read only the material's albedo and emission colors and traced every
instance as opaque. The path tracer samples the albedo, ORM and emission
textures and alpha tests non-opaque instances. All test views (room,
interior, outdoor, stress, bleed) used flat colors and no alpha, so the
comparisons agreed and the gap stayed invisible through Phase 10.

A view with a checker floor, a striped poster and an alpha-scissor leaf
canopy over a roof opening showed it at once: 24.9 dB and 0.73 of the
path tracer's brightness (the canopy blocked all sun for the GI rays);
with textured hits and the alpha test, 31.3 dB and 1.04.

# Why

The test views were built for DDGI, where the same shortcut did not
matter as much, and nobody listed what the path tracer's hit shader
reads that OSC-GI's hits did not.

# Rule

- When a GI method's rays are meant to match the path tracer, compare
  its hit evaluation with the path tracer's hit shader input by input
  (textures, alpha, vertex data, metallic), not only the final images.
- Keep a test view for every material feature the target supports:
  textures, alpha scissor and blend, emission textures, metallic.
