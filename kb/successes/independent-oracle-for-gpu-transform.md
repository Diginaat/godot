---
type: Success
title: Two independent references for a GPU color transform
description: ACES Reference validated with a float64 implementation written from the spec, cross-checked against OpenColorIO (1.7e-5), a float64 emulation of the GLSL (1.2e-8), then GPU patch readback (6.6e-4 = half-float step); a porting slip shows up at the stage that introduced it.
tags: [success, testing, color, tonemapping]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What worked

Four checks, each isolating one step:

1. A float64 Python implementation written from the published algorithm.
2. That implementation against OpenColorIO's built-in transform: agreement
   proves the reading of the spec, since the two share no code.
3. A float64 emulation of the GLSL formulas (constants parsed from the
   shader file) against step 1: proves the simplifications and folded
   matrices.
4. GPU readback of 256 known colors against both: only precision remains
   (half-float readback).

Three bugs in the first Python version (saturation denominator, the 3/2
scale of the hue weight, spline coefficient order) were found at step 2,
before any shader was written.

# Reuse

Any closed-form GPU transform with an outside implementation available
(color transforms, BRDF fits, atmosphere LUTs): get the reference to agree
with the outside one first, then port.
