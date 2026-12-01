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

Per updated entry: 64 rays from the entry's surface point, one per
direction texel while the entry is young, guided by the stored radiance
once it is settled (Sampling below); hits read the secondary cache.
L2 SH: `c_k = sum_i L_i Y_k(w_i) dw`.

## Sampling (D18)

Low-discrepancy points per entry: R2, `x_n = frac(n (1/g, 1/g^2))`,
g = 1.3247 (Roberts 2018), in 32-bit fixed point, with a random offset
per entry, indexed by the entry's own update count (a global frame
index taken every 4th update creeps). Bounce rays take points
`count * rays + i`; primary jitter `count`; sharp reflections an R2
dither mask animated along R2 per pixel.

Guided primary rays (settled entries): the mixture
`p_t = 0.5 / 64 + 0.5 L_t / sum L` over the 64 direction texels from the
stored radiance, 64 stratified picks; a texel's estimate is the mean of
its rays (unbiased for any number), and the mean incoming radiance for
change tests is `(1/64) sum L_k / (64 p_k)`.

## Temporal accumulation

`L <- L + (L_new - L) / min(count + 1, diffuse_history)` per texel
(paper section 3.3), with n rays in a texel weighing as n updates.
Per entry, the fast moments (weight 1/4) of its update value. Changes:

- reliable signals replace the history (count 0): every light's
  unshadowed irradiance at the entry's fixed anchor point changing by
  10% (secondary entries; recorded with the frame and generation 2), or
  2 of 32 bounce rays (secondary) / 4 of 64 rays (primary) meeting
  entries recorded in the last 8 frames (generation 2 passes on as 1);
- noise-aware tests shorten it (count 1): the fast mean of earlier
  updates, or the last update's value, farther from the history than
  15% and 3 standard deviations. Never the current sample (bias).

All scaled by `invalidation_sensitivity`. Entries under 4 samples update
every frame. A moved instance's entries keep at most 3 samples and its
secondary entries take a new world sample point (D13); secondary sample
points otherwise move with one hit in four (jitter, D18).

## Spatial filter

On the SH of updated primary entries, within the island: box of radius
`spatial_filter_radius` entries (2 more, up to 4, while the entry has
under 4 samples), weight `1 / (1 + Chebyshev distance)`,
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
