# Physically based atmosphere

`Environment.atmosphere_enabled` renders a planet's atmosphere with the
method of Hillaire, "A Scalable and Production Ready Sky and Atmosphere
Rendering Technique" (EGSR 2020). The transmittance table uses the
mapping of Bruneton and Neyret, "Precomputed Atmospheric Scattering"
(EGSR 2008). Integration along each ray is energy conserving per segment,
as in Hillaire, "Physically Based and Unified Volumetric Rendering in
Frostbite" (SIGGRAPH 2015). The shaders and the CPU code were written for
this engine from the papers; no code was copied from Atom or from the
paper's reference implementation.

## What it renders

- **Sky.** Single scattering from up to 4 directional lights plus
  multiple scattering, drawn over the sky background in the sky shader.
  The background (sky material or color) is treated as space behind the
  atmosphere: it is dimmed by the view ray's transmittance and the
  scattered light is added. A black or star background gives a physically
  based sky; a `PhysicalSkyMaterial` underneath would count the sky twice.
- **Sun disk.** Each light with an angular size gets a disk of luminance
  `E / Ω` (`Ω = 2π(1 − cos(size / 2))`), seen through the atmosphere. It is
  drawn in the background only, not in the reflection cubemap, so a
  bright disk does not end up in the ambient light and reflections twice
  (the light already lights the scene directly).
- **Reflections and ambient light.** The radiance cubemap is rendered with
  the atmosphere, so the sky's color reaches materials through Godot's
  normal sky lighting. The cubemap updates when the medium, the lights or
  the camera altitude (to 10 m) change.
- **Aerial perspective (Forward+).** Surfaces get in-scattered light
  and transmittance along the view ray, read from a camera-aligned volume.
  It is applied behind Godot's fog: fog in front of the haze dims it.
  Transmittance is per channel, so distant objects turn blue-gray and a
  low sun reddens them; Hillaire's paper stores only the mean.
- **Sun color.** With `atmosphere_sun_transmittance`, each directional light
  in `SKY_MODE_LIGHT_AND_SKY` is multiplied by the transmittance from the
  camera toward it, computed on the CPU from the same medium. The light
  that shades surfaces and the light in the sky stay consistent: one light
  behaves as one light.

## Units and conventions

- Distances in km, coefficients in 1/Mm in the editor (1/km internally).
  The defaults are Earth's (Hillaire 2020, table 1): Rayleigh
  (5.802, 13.558, 33.1), scale height 8 km; Mie scattering 3.996,
  absorption 0.444, scale height 1.2 km, g 0.8; ozone
  (0.650, 1.881, 0.085) in a tent profile centered at 25 km, 30 km wide.
- The planet's surface is at world `y = 0`, the planet centered below the
  origin. North is world −Z for the sky-view table's azimuth.
- A light's energy is the illuminance at the top of the atmosphere:
  `energy × intensity` (lux) with physical light units, `energy × π`
  without them (Godot's convention for directional lights), times the
  camera's exposure normalization and the light color. Godot's light units
  are unchanged.
- Lights with `SKY_MODE_LIGHT_ONLY` do not light the atmosphere. Lights
  with `SKY_MODE_SKY_ONLY` light it but not the scene.

## Tables

All are RGBA16F and computed with compute shaders in `atmosphere.glsl`.

| Table | Size | Contents | Updated |
| --- | --- | --- | --- |
| Transmittance | 256 × 64 | Transmittance to the top of the atmosphere, (r, μ), Bruneton mapping, 40 steps | Medium changes |
| Multiple scattering | 128 × 32 | Ψ_ms = L₂ / (1 − f_ms) per light zenith cosine (x) and altitude (y); one 64-thread workgroup per texel over stratified sphere directions, 20 steps | Medium changes |
| Sky view | 256 × 128 | Sky luminance around the camera, horizon at v = 0.5 with more rows near it, 32 quadratic steps, ground bounce included | Every frame |
| Aerial perspective | 2 × 32³ | Luminance and per-channel transmittance in froxels; slice k at D((k + 1)/32)², D = clamp(z_far / 1000, 0.1, 128) km | Every frame |

The multiple-scattering table needs many columns in μ: the term changes
fast with the sun near the horizon. With 32 columns, twilight (sun at
−4°) came out 30–100 % too bright against the reference; the reference
itself moved the same way when its table was reduced to 32 columns, and
converged at 128.

The aerial-perspective lookup blends neighbor slices by distance, not by
the slice coordinate, since both stored values grow about linearly with
distance near the camera. Blending by the slice coordinate made the haze
13 % too bright at 100 m.

## Validation

`misc/lighting_test_project`, `--view=atmosphere`, against
`tools/atmosphere_check.py`, an independent numpy integration of the same
model (direct transmittance integration with 512 steps, Ψ table from 512
Fibonacci directions and 96 steps, 1024-step view rays, ground bounce).
It shares no code with the shaders. The view prints sky luminance at
fixed directions, the sun disk, and aerial perspective in front of black
and white quads, read back from linear HDR.

```
godot --path misc/lighting_test_project -- --view=atmosphere [--sun_elev=20 --sun_az=0 --height=2] > out.txt
python tools/atmosphere_check.py out.txt [sun_elev sun_az height sun_energy sun_size]
```

| Case (sun elevation, camera height) | Samples | Max error | Median |
| --- | --- | --- | --- |
| 20°, 2 m | 43 | 1.9 % | 1.1 % |
| 60°, 2 m | 36 | 1.6 % | 1.0 % |
| 20°, 10 km | 35 | 2.5 % | 0.9 % |
| 2°, 2 m | 35 | 6.8 % | 1.7 % |
| −4°, 2 m (twilight) | 36 | 9.8 % | 4.8 % |

At 2° and −4° the largest errors are at the horizon and in the
aerial perspective, where the sky-view and multiple-scattering tables
are coarsest. At −10° the sky is below 1e-6 of the daytime value and
the readback reaches the half-float floor (6e-8); those rows measure
precision, not the model.

The independent reference found a real bug: the sky-view table's horizon
was placed with `−acos(ρ/r)` instead of `−asin(ρ/r)`, near the nadir
instead of just below the horizon, which blurred the horizon and gave
20–140 % errors near it.

`--shot=elev,az --out=file.png --scenery=1` renders a picture with a
ground plane and pillars out to 20 km.

## Cost

RTX 3060, 2560 × 1440, `--view=atmosphere --perf=1`: atmosphere off and
on alternate in one process, 12 rounds of 60 frames, over a ground plane.

| State | Median GPU time |
| --- | --- |
| Off | 0.571 ms |
| On | 0.666 ms |

0.095 ms for the sky-view and aerial-perspective tables, the sky
composite and the aerial-perspective lookup. The transmittance and
multiple-scattering tables are only rebuilt when the medium changes. With
the atmosphere off, `--view=perf` (64 lights) measured 2.068 vs 2.055 ms
for point lights and 4.33 vs 4.43 ms for sized lights against the
previous build: build-layout noise.

## Limits

- Not in the Compatibility renderer. Mobile renders the sky and
  reflections but not aerial perspective.
- The planet's shadow on the atmosphere is binary (the ray is either
  lit or in the planet's shadow); there is no shadow from terrain or
  clouds in the volume (no volumetric shadows).
- Aerial perspective covers up to 128 km; beyond that the last slice is
  used. It is applied where Godot applies fog, so materials with
  `fog_disabled` skip it, and transparent materials get it at their own
  depth.
