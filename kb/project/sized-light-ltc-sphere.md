---
type: Finding
title: Sized lights shaded with the LTC sphere integral and an energy split
description: Omni, spot and sun size now shape shading - Snyder sphere irradiance, LTC sphere GGX (Jacobi axes, one-branch cubic), diffuse x (1 - E_spec); furnace <= 1.0, floor within 2.7% mean / 5.5% peak of brute force, point lights unchanged in image and, with the use_light_size specialization constant, in cost (+0.5%); 64 sized lights about 2x point cost (RTX 3060, 1080p).
tags: [lighting, area-lights, ltc, brdf, energy-conservation, forward-plus]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What

Branch `dev-lighting`. Details in
[docs/rendering/MATERIAL_RESPONSE.md](../../docs/rendering/MATERIAL_RESPONSE.md),
numbers in [VALIDATION.md](../../docs/rendering/VALIDATION.md) and
[PERFORMANCE.md](../../docs/rendering/PERFORMANCE.md).

- Diffuse x `diffuse_response = 1 - specular_albedo` (DFG LUT): smooth
  dielectric furnace max 1.880 to 0.9995.
- Light size `A = sin^2(sigma)` shapes shading regardless of soft
  shadows. Diffuse: Snyder sphere irradiance (terminator matches brute
  force to 3%). Specular: LTC sphere integral on Godot's existing LTC LUT.
- Representative point with Karis normalization (UE4, Atom): mean 2.69 to
  2.92x at roughness 0.1, 1.51 to 1.83x at 0.3, ~1.0 at 0.6. Rejected.

# Numerics

- The paper's eigenvector formula gives NaN for nearly circular ellipses in
  float32. One Jacobi rotation of the 2x2 Gram matrix fixes it (worst rel.
  error 7.2e-6, 0 non-finite in 20 000 cases).
- Cubic: scale coefficients, Blinn's smallest root, the others by Vieta.
- Quadric formulation without the ellipse: rejected, squaring M loses
  float32 precision at low roughness (eigen spread ~1/alpha^4).

# Point-light cost

Point lights were 5% slower than baseline although they never ran the sized
code. Compiling code out showed why: the sized-light code in the light loop
raised registers for every pixel (LTC specular most of it, sphere
irradiance and the rest the remainder). Fixed by a specialization
constant, `use_light_size` (packed_1 bit 11), set from
`LightStorage::has_sized_lights()`: frames without sized lights compile the
point-light loop only. Point 1.357 ms vs 1.351 base (was 1.421). Moving
`diffuse_response` out of the loop changed nothing measurable. Details in
[PERFORMANCE.md](../../docs/rendering/PERFORMANCE.md#point-light-regression).
