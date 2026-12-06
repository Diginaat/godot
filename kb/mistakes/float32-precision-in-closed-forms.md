---
type: Mistake
title: Closed-form GPU math checked only in float64
description: The LTC sphere's eigenvector formula and a quadric alternative were correct in float64 but gave NaN or large errors in float32; emulate float32 before writing the shader.
tags: [mistake, shaders, numerics, float32, ltc]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What happened

- The ellipse eigenvector formula from the LTC sphere paper divides by a
  near-zero term for nearly circular ellipses: NaN pixels on the GPU,
  invisible in a float64 reference.
- A quadric formulation squared the LTC matrix: fine in float64, large
  errors at roughness 0.02 in float32.
- The cubic overflowed in float32 for tiny lights until its coefficients
  were scaled.

# Rule

Before writing a closed form into a shader, sweep it in a numpy float32
emulation (`uv run --with numpy python -I`) across the parameter range and
count non-finite results and the worst relative error.
