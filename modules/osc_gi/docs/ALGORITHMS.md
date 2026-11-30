# OSC-GI algorithms

The math as built (shaders/osc_gi_cache.glsl, core/). Decisions with
measurements are in DESIGN_DECISIONS.md.

## Directions

Entry frame: z = entry normal n; x, y from Duff et al. 2017:
`s = sign(n.z)`, `a = -1 / (s + n.z)`, `b = n.x n.y a`,
`t = (1 + s n.x^2 a, s b, -s n.x)`, `b = (b, s + n.y^2 a, -n.y)`.

Square to hemisphere: concentric map `(u, v) -> d` in the unit disk, then
`r^2 = |d|^2`, direction `(d sqrt(2 - r^2), 1 - r^2)`. Inverse:
`r^2 = 1 - z`, disk point `xy * sqrt(r^2) / |xy|`, inverse concentric.
Area element of the square maps to solid angle by the constant 2 pi, so
each of the 64 texels has `dw = 2 pi / 64`.

## Request mip

Projected size of a mip 0 entry in pixels p0 = texel_size / (distance x
pixel angle); the visibility pass asks for the mip whose entry covers
about `2^primary_mip_bias` pixels. Secondary entries are at least
`secondary_surface_size` and at least 32 pixels wide at their distance
(D14).

## Secondary update

Per updated entry: direct light from the scene's lights with shadow
rays, emissive meshes sampled as lights (as the path tracer), plus
`secondary_rays` cosine-weighted rays; a ray's hit radiance is the hit
secondary entry's (last frame's values), the world grid where there is
none (D5), or the sky. For a Lambertian surface each ray adds
`albedo L_i / N`, so energy cannot grow over bounces when albedo < 1.
Albedo, emission and metallic come from the material's textures at a
mip that covers the entry (D16); diffuse reflectance is base color
times (1 - metallic).

## Primary update

Per updated entry: one ray per direction texel (64, jittered within the
texel) from the entry's surface point; hits read the secondary cache.
L2 SH: `c_k = sum_i L_i Y_k(w_i) dw`.

## Temporal accumulation

`L <- L + (L_new - L) / min(count + 1, diffuse_history)` per texel
(paper section 3.3). Change detection: when the light part of a
secondary entry (shadow-ray lit, |delta| > 0.25 of the larger) or the
mean incoming radiance of a primary entry (|delta| > 0.35) changes,
scaled by `invalidation_sensitivity`, the count drops to 1. A moved
instance's entries keep at most 3 samples (3 / sensitivity) and its
secondary entries take a new world sample point (D13).

## Spatial filter

On the SH of updated primary entries, within the island: box of radius
`spatial_filter_radius` entries, weight `1 / (1 + Chebyshev distance)`,
neighbors skipped when their normal differs (dot < 0.95; their SH is in
their own frame). No parallax correction: filtering the SH instead of
the 64 texels was enough against the path tracer and much cheaper.

## Diffuse resolve

`E(n) = sum_l A_l sum_m c_lm Y_lm(n)` with `A_0 = pi`, `A_1 = 2 pi / 3`,
`A_2 = pi / 4` (Ramamoorthi and Hanrahan 2001), clamped at 0, the pixel
normal moved into the entry frame. Bilinear over the four entries around
the pixel; the ambient buffer gets `E / pi`, and the scene shader
multiplies it by the pixel's albedo.

## Reflections

Glossy (D12): the GGX lobe as a spherical Gaussian applied to the
filtered SH, band l scaled by `exp(-l (l + 1) alpha^2 / 4)`; up to
roughness 0.6. Sharp: one GGX VNDF ray per pixel below
`reflection_roughness_threshold`, reading the secondary cache; the
material's texture at the ray's footprint scales the entry's light
(D16).

## World grid (D5)

Hash of position, quantized at max(2 x `secondary_surface_size`, 64
pixels) in power-of-two levels, and the dominant normal axis; 8 linear
probes. A cell holds irradiance E; a hit reads `emission + albedo E /
pi`. Secondary entries feed their cell (`E = direct + pi x indirect`);
MODE_GRID updates cells nobody feeds (history 16).
