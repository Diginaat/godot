# Validation

How the lighting changes are checked and what the checks returned. No
visual-parity claim with Atom or CRYENGINE is made here: those engines were
not run side by side. What is measured is correctness against reference
integrals, and the difference to stock Godot.

## Test scene

`misc/lighting_test_project/` (headless-capable, linear EXR readback).

| View | What it measures |
| --- | --- |
| `furnace` | Spheres in uniform sky radiance 1, no lights. A correct material returns ≤ 1. |
| `sphere_light` | One omni light 2 m above a floor (diffuse, metal roughness 0.1 and 0.3) at sizes 0, 0.5, 1.0; per-image mean, max, and value below the light. |
| `terminator` | A sphere lit by a large light (size 1.5); radiance against angle θ from the light direction, to check the terminator. |
| `materials` | A grid of materials for visual review (Forward+ and Mobile). |
| `perf` | GPU time for 64 omni lights, point vs sized ([PERFORMANCE.md](PERFORMANCE.md)). |
| `tonemap` | 256 known scene-linear colors on an unshaded quad through a chosen tonemapper; prints input and display-linear output per patch. With `--perf=1`, GPU time per tonemapper. |
| `specocc` | Metal quads at N·V 0.2 to 1 (columns) with constant material AO 0.2 to 1 (rows) under a uniform sky; prints each quad's value over the AO = 1 quad's with its real N·V. `tools/specocc_check.py` compares with the exact integral. |
| `exposure` | Auto exposure on an unshaded background of known radiance, optionally with a bright square covering a chosen screen fraction and a radiance step at a chosen frame; prints the adapted luminance each frame. With `--perf=1`, GPU time with auto exposure off, average and histogram metering. |

Each view prints `METRIC <name> <value>` lines from the linear HDR viewport
(linear tonemapper, exposure 1, no auto exposure). Arguments are listed in
the header of `main.gd`.

References are computed outside the engine: brute-force numerical
integration of the GGX lobe (and of the clamped cosine for diffuse) over
the sphere light, on the same geometry, in float64.

## A/B builds

Baseline: `dev-lighting` at 84b85525a5, before the lighting work. Current:
working tree with the energy split and LTC sphere specular. Both builds are
archived (`bin/archive/2026-12-06-lighting-base.mono`,
`bin/archive/2026-12-06-lighting-ltc-sphere.mono`).

## Results

### Furnace (sky radiance 1)

| Sphere | Baseline mean / rim / max | Current mean / rim / max |
| --- | --- | --- |
| Dielectric, roughness 0 | 1.129 / 1.313 / 1.880 | 0.995 / 0.982 / 0.9995 |
| Dielectric, roughness 0.25 | 1.075 / 1.163 / 1.387 | ≤ 1.0 |
| Metal, roughness 0 | 0.999 | 0.994 / 0.976 / 1.000 |
| Lambert, no specular | 0.9988 | 0.9988 |

Every value in the current build is ≤ 1.0. Metal and Lambert confirm the
harness and the linear readback.

### Sphere light on a floor

| Floor | Size | Baseline mean | Current mean | Baseline max | Current max |
| --- | --- | --- | --- | --- | --- |
| Diffuse | 0 | 0.05549 | 0.05549 | 0.24988 | 0.24988 |
| Diffuse | 0.5 | 0.05669 | 0.05549 | 0.24988 | 0.24988 |
| Diffuse | 1.0 | 0.05967 | 0.05549 | 0.24988 | 0.24988 |
| Metal, roughness 0.3 | 0 | 0.06344 | 0.06344 | 5.605 | 5.605 |
| Metal, roughness 0.3 | 0.5 | 0.31856 | 0.06429 | 10.375 | 2.480 |
| Metal, roughness 0.3 | 1.0 | 0.93484 | 0.06463 | 16.938 | 0.912 |
| Metal, roughness 0.1 | 0 | 0.06458 | 0.06458 | 432.25 | 432.25 |
| Metal, roughness 0.1 | 0.5 | 20.51667 | 0.06437 | 806.0 | 3.986 |
| Metal, roughness 0.1 | 1.0 | 69.98396 | 0.06614 | 1287.0 | 1.005 |

Size 0 rows are identical: point lights are unchanged. With a size, the
baseline added energy as the light grew; the current build keeps the total
roughly constant and spreads the highlight, as a larger light of the same
power should. Current against the brute-force reference: mean within 1.8%
to 2.7%, peak within 5.5% (table in
[MATERIAL_RESPONSE.md](MATERIAL_RESPONSE.md)).

### Terminator (size 1.5)

| θ | Current | Brute force |
| --- | --- | --- |
| 60° | 0.03482 | 0.03510 |
| 80° | 0.00557 | 0.00556 |
| 90° | 0.00087 | 0.00090 |

### Numerical robustness

- Float32 emulation sweeps of the LTC sphere (20 000 random cases per
  roughness): 0 non-finite results.
- Rendered images: no NaN or infinite pixels. Five isolated dark pixels in
  the floor test are present in the baseline image too (geometry edges).

### Visual review

- Forward+: material grid renders clean, smooth dielectrics no longer show
  the milky rim, sized-light highlights are soft discs instead of
  overbright points.
- Mobile: compiles and renders; not tuned.

### Tonemapping

ACES Reference against independent implementations, with
`misc/lighting_test_project/tools/aces_check.py`:

```
godot --path misc/lighting_test_project -- --view=tonemap --tonemap=aces_reference > out.txt
python3 misc/lighting_test_project/tools/aces_check.py out.txt
```

Test colors: a neutral ramp 2^-12 to 2^8 (64 steps), the six primaries and
secondaries at 0.01, 0.18, 1, 4 and 32, and 162 log-uniform random colors
between 1e-4 and 200 per channel (fixed seed). The colors come from a
float texture (`texelFetch`), so they reach the shader exactly; with the
linear tonemapper the readback equals the input to half-float precision.

| Comparison | Max abs. error | Note |
| --- | --- | --- |
| Float64 reference (`aces_check.py`) vs OpenColorIO 2.6 built-in | 1.7e-5 | Two independent implementations |
| Forward+ GPU vs float64 reference | 6.6e-4 (mean 1.2e-4) | Half-float readback step near 1.0 is 4.9e-4 |
| Forward+ GPU vs OpenColorIO | 6.6e-4 | |
| Mobile GPU vs float64 reference | 6.6e-4 | Same output as Forward+ |
| GLSL formulas emulated in float64 vs reference | 1.2e-8 | Checks the simplifications and folded matrices |

0.18 gray: GPU 0.10376, OpenColorIO 0.10381.

Piecewise against an evaluation of Hable's curve that follows the
reference code step by step (direct parameters, three segments in `x /
W`, normalization), independent of the engine's folded form, with
`misc/lighting_test_project/tools/piecewise_check.py`:

```
godot --path misc/lighting_test_project -- --view=tonemap --tonemap=piecewise \
    --toe_strength=0.8 --toe_length=0.9 --shoulder_strength=5 --shoulder_length=0.3 --shoulder_angle=1 > out.txt
python3 misc/lighting_test_project/tools/piecewise_check.py out.txt 0.8 0.9 5 0.3 1
```

| Settings (toe strength, toe length, shoulder strength, length, angle) | Renderer | Mean | Max |
| --- | --- | --- | --- |
| 0.5, 0.5, 2, 0.5, 0 (defaults) | Forward+ | 6e-5 | 7.0e-4 |
| 0.8, 0.9, 5, 0.3, 1 | Forward+ | 9e-5 | 8.1e-4 |
| 0.8, 0.9, 5, 0.3, 1 | Mobile | 9e-5 | 8.1e-4 |
| 0, 0, 0, 1, 0 (no toe, no extra range) | Forward+ | 3e-5 | 4.9e-4 |

The maxima are the half-float readback step near 1. The existing
tonemappers (ACES Reference, AgX, Filmic) give bit-identical PATCH output
to the previous build.

Compatibility compiles and runs the same functions but is not validated
numerically: in this fixture every tonemapper there (Filmic, ACES, AgX as
well) differs from Forward+ in the same way (darker grays, a bright
saturated blue reads as white), so the readback path, not the transform,
sets the result. The linear tonemapper's readback there follows a fixed
per-channel curve (sRGB approximation encode then polynomial decode), and
factoring it out does not explain the other tonemappers either.

### Specular occlusion

`--view=specocc --rough=R`, compared by `tools/specocc_check.py R` with
the exact integral of the cone visibility model (25 quads each):

| Roughness | Fork: mean / max abs error | Stock Godot: mean / max |
| --- | --- | --- |
| 0.3 | 0.0016 / 0.0089 | 0.451 / 0.985 |
| 0.6 | 0.0005 / 0.0024 | 0.411 / 0.867 |

Stock Godot returns 1 for every quad here: its factor follows the
ambient light's luminance, which is 1 under this sky. The shader's view
vector points at the camera position even for an orthogonal camera, so
the script reports each quad's real N·V (the first run used the nominal
value and showed a 0.08 mean error). Furnace metrics are identical to the
previous build (AO = 1 gives exactly 1).

### Auto exposure

`--view=exposure`: linear tonemapper, `auto_exposure_scale` 1, so a
background pixel reads `scale × radiance / adapted`; the script inverts
that to print the adapted luminance. Steady state uses speed 64 and 60 to
120 frames; the step test fixes the frame rate with `--fixed-fps`.

Steady state (adapted luminance, background radiance 1 unless noted):

| Scene | Histogram (10/90 %) | Average (stock) |
| --- | --- | --- |
| Uniform | 1.000 | 1.000 |
| Uniform 0.001 / 37 / 500 | 0.00100 / 37.05 / 500.0 | not run |
| 3 % of the screen at 1000× | 1.000 | 39.24 |
| 20 % of the screen at 1000× | 2.42 | not run |

37.05 is the half-float readback step. At 20 % the bright pixels reach
into the 10–90 % range; the trimmed mean of 70 % at 0 EV and 10 % at
about 10 EV is 1.25 EV (2.38), as measured. Before rounding the in-bin
positions, a uniform scene metered 1.0015 (a constant 1/128-bin bias).

Step from radiance 1 to 16 (4 EV) at speed 0.5; expected
`2^(4 − 4·exp(−0.5 t))`:

| t | 30 fps | 120 fps | Expected |
| --- | --- | --- | --- |
| 0.25 s | 1.472 | 1.400 | 1.385 |
| 0.5 s | 1.914 | 1.864 | 1.847 |
| 1 s | 3.061 | 2.999 | 2.977 |
| 2 s | 5.868 | 5.798 | 5.770 |

The 30 fps column leads by one frame (the readback sees the previous
frame's exposure update), so the curve itself does not depend on the frame
rate. A step from 16 to 1 at `auto_exposure_darker_speed` 2 (60 fps) gave
5.088 / 2.682 / 1.438 at 0.25 / 0.5 / 1 s against 5.374 / 2.773 / 1.455
expected, again one frame ahead. Mobile with histogram metering set prints
only stock Godot's "Forward+ only" warning.

### Atmosphere

`--view=atmosphere` against `tools/atmosphere_check.py`, an independent
numpy integration of the same model. Day: max 1.9 % (sun 20°), 1.6 %
(60°), 2.5 % (camera at 10 km); sun at 2°: 6.8 %; twilight (−4°): 9.8 %.
Full table, method and the horizon bug the reference caught in
[ATMOSPHERE.md](ATMOSPHERE.md#validation).

### Contact shadows

`--view=contact` with `tools/contact_check.py`: thin pillars cast contact
shadows only, compared with their shadow-map shadow. 95–97 % of the
contact-shadowed floor pixels lie inside the shadow-map shadow for omni,
spot, area and directional lights, also with three lights in separate
color channels at once; disallowed lights give none. Table in
[CONTACT_SHADOWS.md](CONTACT_SHADOWS.md#validation).

## Not yet validated

- Comparison images against Atom or CRYENGINE on a matched scene.
- AMD and Intel GPUs, GTX 1060/1660 (see [PERFORMANCE.md](PERFORMANCE.md)).
- Directional light with a large angular size against a reference.
- Interaction with SDFGI, VoxelGI and OSC-GI beyond the ambient factor.
- ACES Reference and Piecewise on the Compatibility renderer (see
  Tonemapping), and with glow on.
- Atmosphere against Atom's SkyAtmosphere on a matched scene, and on
  Mobile (sky only) beyond a smoke test.
- Contact shadows on real content (foliage, characters) and with TAA's
  jitter, and in stereo (multiview layers follow the directional rule but
  were not run).
- Histogram metering on real content (sunlit exteriors, interiors with
  windows) and its interaction with glow, which reads the same luminance.
