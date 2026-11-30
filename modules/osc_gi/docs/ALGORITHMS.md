# OSC-GI algorithms

Built parts are marked **built**; the rest is the planned math.

## Directions (built)

Entry frame: z = entry normal n; x, y from Duff et al. 2017:
`s = sign(n.z)`, `a = -1 / (s + n.z)`, `b = n.x n.y a`,
`t = (1 + s n.x^2 a, s b, -s n.x)`, `b = (b, s + n.y^2 a, -n.y)`.

Square to hemisphere: concentric map `(u, v) -> d` in the unit disk, then
`r^2 = |d|^2`, direction `(d sqrt(2 - r^2), 1 - r^2)`. Inverse:
`r^2 = 1 - z`, disk point `xy * sqrt(r^2) / |xy|`, inverse concentric.
Area element of the square maps to solid angle by the constant 2 pi, so
each of the 64 texels has `dw = 2 pi / 64`.

Irradiance from texels: `E(n) = sum_i L_i max(0, n . w_i) dw`.
Texel sampling with probability `p_i` gives the direction pdf `p_i / dw`.

## Diffuse resolve (built for the CPU; GPU planned)

L2 SH: `c_k = sum_i L_i Y_k(w_i) dw`; irradiance
`E(n) = sum_l A_l sum_m c_lm Y_lm(n)` with `A_0 = pi`, `A_1 = 2 pi / 3`,
`A_2 = pi / 4` (Ramamoorthi and Hanrahan 2001), clamped at 0. The pixel
normal is moved into the entry frame first. Lambertian outgoing radiance
is `albedo / pi * E`, applied by the existing scene shader through the
ambient buffer (the ambient buffer holds irradiance-like "ambient light"
in the renderer's convention; the exact factor is checked against DDGI's
apply pass in Phase 4).

## Temporal accumulation (planned)

`L <- L + (L_new - L) / min(count, history)`, count incremented per
update, reset to 1 on invalidation (paper section 3.3).

## Spatial filter (planned)

Separable, radius R = 3 entries, weight `1 / (step + 1)`, within the
island only. For a neighbor entry at offset delta and a direction w of
the center entry, the neighbor texel read is the direction to the center's
hit point seen from the neighbor: `w' = normalize(x_c + w h_c - x_n)`,
with h_c the center texel's hit distance (parallax correction, paper
figure 9). The neighbor is skipped for that texel when the angle between
w and w' exceeds the angle error threshold (Lumen's test).

## Secondary update (planned)

Per updated entry: direct light by NEE (later ReSTIR DI), plus N = 32
cosine-weighted rays; hit radiance read from the previous frame's
secondary entries (no read-write race). Outgoing radiance per texel o:
`L_o(o) = L_e + sum_rays f(o, w_r) L_i(w_r) cos / pdf / N`; for a
Lambertian surface f is albedo / pi and cos / pdf = pi, so each ray adds
`albedo L_i / N`. Energy cannot grow over bounces when albedo < 1.

## Request mip (planned)

Projected size of a mip 0 entry in pixels p0 = texel_size / (distance x
pixel angle); mip = clamp(log2(2^bias / p0), 0, MAX_MIP_LEVELS - 1).
