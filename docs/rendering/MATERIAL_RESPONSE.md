# Material response

How a surface splits light between diffuse and specular, and how lights with
a size are integrated. Architecture in
[LIGHTING_ARCHITECTURE.md](LIGHTING_ARCHITECTURE.md); validation numbers in
[VALIDATION.md](VALIDATION.md).

## Diffuse and specular energy split

Stock Godot adds Lambert diffuse and GGX specular as independent layers. At
grazing angles the specular layer reflects most of the light, yet the
diffuse layer still receives all of it, so a white dielectric returns more
light than it receives. Measured in a white furnace (uniform radiance 1):
smooth dielectric mean 1.129, rim 1.313, maximum 1.880. This is the milky
rim on smooth plastic.

The fork gives the diffuse layer only what the specular layer does not
reflect:

```
specular_albedo  = energy_compensation · ((f90 − f0) · DFG.x + f0 · DFG.y)
diffuse_response = clamp(1 − specular_albedo, 0, 1)
diffuse          = albedo / π · N·L · diffuse_response
```

`DFG` is Godot's existing split-sum LUT (Forward+) or the Lazarov analytic
fit (Mobile). `energy_compensation` is Godot's existing multiple-scattering
factor. The same `diffuse_response` multiplies direct diffuse and ambient,
so both split energy the same way. Clearcoat further multiplies the base by
`1 − F_clearcoat`, as before.

After the change: smooth dielectric mean 0.995, rim 0.982, maximum 0.9995.
White metal and pure Lambert stay at 0.999.

This is the approach Atom takes (`1 − FresnelSchlickWithRoughness`), with
the directional albedo read from the exact GGX integral instead of a
Schlick approximation.

Not changed: Burley and toon diffuse keep their own response, because
both are authored looks. `diffuse_response` is applied to Lambert,
Lambert-wrap and the diffuse part of rect area lights. A user `light()`
function and toon specular are not scaled either. For direct light it is
applied once to the accumulated diffuse after the light loops, which equals
applying it per light because it does not depend on the light.

## Lights with a size

A light of radius r at distance d subtends a cone of half-angle σ,
`sin σ = r / d`. The renderer carries `A = sin²σ`.

### Diffuse

Irradiance from a uniform sphere, with the part below the horizon clipped
(Snyder, MSR-TR-96-11, 1996):

- Fully above the horizon (`N·L ≥ sin σ`): `E = N·L` (scaled to the
  point-light convention).
- Crossing the horizon: the closed form with the `acos` and `sqrt` terms.
- Fully below: 0.

This replaces Godot's `min(N·L + A, 1)`, which added light everywhere and
never let the terminator fall to zero. The sphere floor test shows the
diffuse floor unchanged for small sizes (mean 0.0555 at size 0, 0.5 and
1.0) where stock Godot rose to 0.0597; the terminator at size 1.5 matches a
brute-force integral (θ = 60°: 0.03482 vs 0.03510; 80°: 0.00557 vs 0.00556;
90°: 0.00087 vs 0.00090).

### Isotropic specular

The GGX lobe is approximated by a linearly transformed cosine (Heitz,
Dupuy, Hill, Neubelt, SIGGRAPH 2016). Its inverse transform maps the
sphere's cone to an ellipse, and the integral of a clamped cosine over an
ellipse has a closed form through its principal axes and a cubic (Heitz and
Hill 2017). The LUTs are the ones Godot already ships for rect area lights.

Precision work done here (float32 on the GPU):

- The paper's eigenvector formula divides by a small number for nearly
  circular ellipses and produced NaN pixels. The axes now come from one
  Jacobi rotation of the 2×2 Gram matrix: no trig, no division by a near
  zero. Worst relative error in a 20 000-case sweep: 7.2e-6, no non-finite
  results.
- The cubic's coefficients are scaled before solving, so tiny lights do
  not overflow. Blinn's method gives the smallest-magnitude root without
  cancellation; the other two come from Vieta's relations.
- A quadric formulation that avoids the ellipse was implemented and
  rejected: squaring the LTC matrix spreads its eigenvalues by about 1/α⁴
  and loses precision at low roughness.

Accuracy, renderer against a brute-force integral of the GGX lobe over the
sphere (metal floor, mean and peak ratio):

| Roughness, size | Mean | Peak |
| --- | --- | --- |
| 0.3, 0.5 | 1.013 | 1.055 |
| 0.3, 1.0 | 1.027 | 1.052 |
| 0.1, 0.5 | 0.983 | 1.003 |
| 0.1, 1.0 | 0.982 | 0.994 |

For comparison, the representative point with Karis' normalization (UE4,
Atom) gave mean ratios of 2.69 to 2.92 at roughness 0.1 and 1.51 to 1.83 at
0.3, and about 1.0 at 0.6. Stock Godot's wrap term was 5 to 1000 times too
bright on a smooth metal floor (mean 0.935 instead of 0.0646 at roughness
0.3, size 1.0).

### Clearcoat

The same LTC sphere integral at the clearcoat roughness, with Fresnel from
the LTC's Fresnel terms at F0 = 0.04.

### Anisotropic specular

No LTC fit exists for anisotropic GGX. The specular direction is moved to
the point on the sphere closest to the reflection ray (Karis 2013), and the
lobe is normalized by `(α / α')²` with `α' = α + sin σ / (2√(V·H))`. This
factor is never above 1, so the light can lose energy at very low roughness
but never creates it.

## Specular occlusion

Ambient occlusion (material AO, decals and SSAO, combined as `ao`) darkens
ambient diffuse. Reflections need their own factor: a crevice blocks the
directions the reflection comes from, which depend on the view.

**Model.** The cone visibility model of Jimenez et al. 2016: directions
within θ_v of the normal are visible, the rest occluded, so the
cosine-weighted visibility is `ao = sin²θ_v`. The specular occlusion is
the share of the GGX lobe's reflected light whose direction is visible:

```
SO = E[V(l) · G2/G1] / E[G2/G1]
```

with half vectors from the visible normal distribution (Heitz 2018) and
F = 1. It depends only on N·V, roughness and `cos θ_v = √(1 − ao)`.

**Why a table.** Two closed forms were compared with the exact integral
over 60 (N·V, roughness, AO) points:

| Method | Mean abs error | Max |
| --- | --- | --- |
| Lagarde and de Rousiers 2014 fit (Frostbite, Filament, UE) | 0.187 | 0.838 |
| Cone-cone intersection, exact cap area, Godot's cone fit | 0.127 | 0.491 |
| Cone-cone with the best cone radius per roughness | 0.15-0.18 at roughness 0.5-0.85 | 0.51 |
| Logistic in the lobe angle with the exact mean and spread | - | 0.20 |
| 32³ table, trilinear (below) | 0.0024 (95 %: 0.0036) | 0.19 |

A uniform cap is the wrong shape for a rough GGX lobe, and the horizon
skews the lobe, so no cheap closed form came close. The table's maximum
sits in the one-texel band where a smooth surface's occlusion steps from
1 to 0 (θ_v = θ_r), a step the hard-cone model itself creates.

**Table.** `servers/rendering/storage/specular_occlusion_lut.h`, 32³ R8
(32 KB), generated by
`misc/lighting_test_project/tools/make_specular_occlusion_lut.py` (512 ×
512 stratified samples per cell). Axes: x = N·V, y = perceptual
roughness, z = √(1 − ao), texel centres at 0 and 1. Bound at
`set = 0, binding = 21` in the Forward+ scene shader.

**What changed.** Forward+ without a bent normal map: the table replaces
stock Godot's factor, which came from the luminance of the ambient light
(`min(4 · 2 · Y, 1)`, raised on smooth metals). That factor ignored the
geometry and the view and depended on absolute brightness: under a sky of
luminance 1 it never occluded, in a dark scene it dimmed reflections even
with AO = 1. With AO = 1 the table returns exactly 1. With a bent normal
map the stock cone-cone path stays. `specular_occlusion_disabled` still
turns it off. Mobile and Compatibility keep the stock factor.

**Consequence.** Low AO at grazing view angles removes most of the
reflection, because a grazing reflection comes from near the horizon,
where the occluders of a partly occluded point are. SSAO noise therefore
shows in reflections as well as in diffuse.

**Validation** ([VALIDATION.md](VALIDATION.md#specular-occlusion)): GPU
against the exact integral, mean 0.0016 and max 0.009 at roughness 0.3,
mean 0.0005 at 0.6. No measurable cost
([PERFORMANCE.md](PERFORMANCE.md#specular-occlusion)).

## Godot convention

Godot folds π into the light color, so its specular equals π · E_c times
the physically normalized brute-force value. The tests compare in that
convention.
