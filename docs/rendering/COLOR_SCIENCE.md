# Color science

Current state of color handling in this fork, what Atom and CRYENGINE do,
and the planned changes. Nothing in this document is implemented yet unless
it says so.

## Current pipeline (stock Godot plus this fork's tonemapper and metering)

1. **Inputs:** albedo textures marked sRGB are decoded to linear by the
   texture sampler. Light colors and material colors are converted from
   sRGB to linear on the CPU. Primaries are Rec.709 throughout.
2. **Shading:** linear Rec.709 in RGBA16F.
3. **Exposure:** `CameraAttributes` exposure multiplier, or EV100 from
   aperture, shutter and sensitivity with physical light units. Auto
   exposure (Forward+ only): stock Godot meters the arithmetic mean of each
   pixel's largest channel and smooths it linearly between frames
   (`effects/luminance_reduce.glsl`); this fork adds histogram metering
   and makes it the default (below).
4. **Tone mapping** (`effects/tonemap.glsl`): Linear, Reinhard, Filmic
   (Hable 2010 curve with fixed constants), ACES (Stephen Hill's fit: a
   3×3 to a space near ACES AP1 with the RRT saturation, a rational curve,
   a 3×3 back), AgX (Blender-style inset/outset with the allenwp curve),
   and, added by this fork, ACES Reference and Piecewise (below).
5. **Output:** sRGB encoding, or HDR output where available. Adjustments
   and a 3D LUT can follow.

## Atom (verified in source)

- Working space ACEScg. Albedo, emissive, detail maps and the sky are
  converted from linear sRGB in the shaders; light colors on the CPU.
- Display mapper: ACES reference RRT and ODT with segmented spline
  parameters, AP1 to AP0, XYZ to display primaries, surround gamma; a baked
  LUT variant. Default operation: ACES.
- HDR grading in ACEScc before the display mapper.
- Eye adaptation in log2 luminance space with separate up and down speeds.

## CRYENGINE (documented)

- Filmic tone curve with user control of toe and shoulder slope, white
  point, and bright and dark adjustments.
- Eye adaptation driven by a scene key (0.05 dark, 0.18 moderate, 0.8 very
  bright) estimated from average luminance; light levels calibrated in lux.
- Color grading after the curve.

## Dependencies of the working space

Changing the working space from Rec.709 to ACEScg would touch:

- every texture and color input (the conversion must happen before any
  multiplication with light);
- light colors and light probes, lightmaps, SDFGI, VoxelGI, OSC-GI, DDGI
  caches;
- fog, volumetric fog, particles, decals, sky shaders and user shaders
  that write colors;
- 2D compositing in 3D viewports, and the editor's color pickers.

ACEScg changes results only where colors multiply (light color × albedo,
GI bounces): saturated colors interreflect slightly differently. For
mostly desaturated scenes the difference is small, and the cost is a full
audit of every color source. **Decision:** keep linear Rec.709 as the
working space. The look of Atom comes mainly from its output transform,
which can be adopted without changing the working space.

## ACES Reference tonemapper (implemented)

`Environment.TONE_MAPPER_ACES_REFERENCE` (`RenderingServer.ENV_TONE_MAPPER_ACES_REFERENCE`,
value 5) is the ACES 1.x output transform Atom uses by default: the
Reference Rendering Transform (RRT) followed by the Output Device Transform
for Rec.709 primaries, 100 nit, dim surround. Godot's sRGB encoding of its
display-linear result gives the ACES sRGB output. It sits next to Hill's
fit (`TONE_MAPPER_ACES`), so existing projects keep their look.

Code: `shaders/effects/tonemap_aces_reference_inc.glsl`, one file included by
the Forward+ tonemap pass (`tonemap.glsl`), the Mobile one
(`tonemap_mobile.glsl`, specialization constant 18) and the Compatibility
renderer (`drivers/gles3/shaders/tonemap_inc.glsl`).

What it evaluates, per pixel:

1. Linear Rec.709 to ACES2065-1 (AP0) with a Bradford D65 to D60 adaptation.
2. RRT glow (lifts dark saturated colors by up to 5%) and red modifier
   (pulls saturated reds down so they do not clip to orange).
3. AP0 to AP1, RRT desaturation 0.96, the RRT segmented spline (log10,
   quadratic B-spline, 0.18 maps to 4.8 nit).
4. The 48 nit ODT segmented spline, cinema black and white to [0, 1], the
   dark-to-dim surround gamma 0.9811 on luminance.
5. ODT desaturation 0.93, AP1 to XYZ, Bradford D60 to D65, XYZ to Rec.709,
   clamp.

Exact simplifications: the RRT's closing AP1 to AP0 and the ODT's opening
AP0 to AP1 cancel; the surround step keeps chromaticity, so it is a uniform
scale of AP1 RGB by `Y^(0.9811 - 1)`; the last four matrices are one. The
code is written from the published algorithm; the spline coefficients and
chromaticities are the Academy's published constants. No aces-dev or
OpenColorIO code is copied (licenses in [RESEARCH.md](RESEARCH.md)).

**Analytic, not a LUT.** The plan was a 3D LUT baked in a compute pass, as
Atom also offers. Evaluating the transform directly costs 15 µs per
megapixel on an RTX 3060 (about 0.12 ms at 4K) and needs no texture,
binding or bake, and has no LUT interpolation error, so the LUT was not
built ([PERFORMANCE.md](PERFORMANCE.md#tonemapping)).

**Brightness.** No exposure bias: 0.18 scene gray is displayed at 0.104
(display linear), as in ACES and Atom. Godot's `TONE_MAPPER_ACES` multiplies
its input by 1.8, so switching from it needs about +0.85 EV
(`tonemap_exposure` 1.8) for the same mid-gray. `tonemap_white` has no
effect and is hidden: neutral values reach display white at
0.18 × 2^6.5 ≈ 16.29, which `environment_get_white()` returns for glow's
screen blend. SDR only, like Filmic and ACES.

**Validation** ([VALIDATION.md](VALIDATION.md#tonemapping)): on 256 test
colors the GPU output matches OpenColorIO 2.6's built-in
`ACES2065-1_to_CIE-XYZ-D65 - SDR-VIDEO_1.0` within 6.6e-4 on Forward+ and
Mobile (the half-float readback step near 1.0 is 4.9e-4).

## Auto exposure histogram metering (implemented)

`CameraAttributes.auto_exposure_metering`, default
`AUTO_EXPOSURE_METERING_HISTOGRAM`; `AUTO_EXPOSURE_METERING_AVERAGE` is
stock Godot's code path, unchanged. Shader:
`effects/luminance_histogram.glsl`.

**Metering.** Each pixel's Rec.709 luminance goes into one of 128 bins
over log2 −16 to +16 (0.25 EV per bin), built in shared memory per 16×16
workgroup and added to a storage buffer. Each bin also sums the pixels'
positions inside the bin, rounded to 1/64, so a uniform scene meters
exactly instead of at the bin centre. A one-workgroup resolve averages
log2 luminance over the pixels between `auto_exposure_low_percent` (10)
and `auto_exposure_high_percent` (90): a trimmed log average, the
histogram-with-percentiles method of Lagarde and de Rousiers 2014. Pixels
outside the range do not count, so a small bright source or a deep shadow
does not move the exposure.

**Adaptation.** In log2 space, like Atom:
`L = L_prev + (L_target − L_prev) · (1 − exp(−speed · dt))`. The rate
depends only on elapsed time, not on the frame rate, and never overshoots
(stock Godot's `speed · dt` step does at low frame rates).
`auto_exposure_speed` is the speed toward a brighter scene,
`auto_exposure_darker_speed` the speed toward a darker one (both default
0.5, stock's speed).

**Contract unchanged.** The resolve writes the adapted luminance into the
same 1×1 texture as the average path, so the tonemapper, glow and the
luminance debug draw read it as before. `auto_exposure_scale`, the min and
max sensitivity clamps and Godot's light units keep their meaning.

**Where it applies.** Forward+ only, like auto exposure itself. The Mobile
raster path keeps average metering (`can_use_storage` gate); Mobile does
not apply auto exposure anyway.

**Behaviour change.** Existing projects with auto exposure on get the new
metering. Log luminance averages lower than the max-channel mean on
contrasty scenes, so they can come out brighter; set the metering to
Average for the old result.

**Validation** ([VALIDATION.md](VALIDATION.md#auto-exposure)): uniform
scenes from 0.001 to 500 meter exactly; a 3 % spot at 1000× the background
leaves the exposure at 1.000 where average metering moves it 39×; the
step response matches the analytic curve at 30 and 120 fps. Cost: 0.063 ms
at 1.95 MP against 0.155 ms for average metering
([PERFORMANCE.md](PERFORMANCE.md#auto-exposure)).

## Piecewise tonemapper (implemented)

`Environment.TONE_MAPPER_PIECEWISE` (`RS::ENV_TONE_MAPPER_PIECEWISE`):
Hable's piecewise power curve (John Hable, "Filmic Tonemapping with
Piecewise Power Curves", 2017). It gives the toe and shoulder controls
that CRYENGINE and Atom expose for their filmic curves, on a curve whose
shape is known in closed form. Written for this engine from the published
method; the reference code (johnhable/fw-public) is CC0.

**Curve.** Three segments joined with matching value and slope:

- toe: `y = A·x^B`, a power curve through the origin;
- linear section with slope 1 before normalization;
- shoulder: the toe's form mirrored about a point at or past the white
  point.

**Controls** (Environment, shown only for this mode):

| Property | Default | Effect |
| --- | --- | --- |
| `tonemap_toe_strength` | 0.5 | How far the end of the toe drops below the line (0: no toe, 1: black) |
| `tonemap_toe_length` | 0.5 | Where the toe ends: scene value `0.5 · length^2.2` |
| `tonemap_shoulder_strength` | 2 | Extra range in stops compressed by the shoulder; sets the white point |
| `tonemap_shoulder_length` | 0.5 | Share of the display range above the toe taken by the shoulder |
| `tonemap_shoulder_angle` | 0 | Overshoot of the shoulder's mirror point; softer approach to white |

The user-to-curve mapping follows the reference code, including its
perceptual `length^2.2` and its floors. The reference's mid-section gamma
is fixed at 1 (contrast stays with `adjustment_contrast` and the toe).
Defaults are the blog's suggested values except the shoulder angle (the
blog uses 1): with angle 0 middle gray displays at 0.126, near ACES
Reference's 0.104; with angle 1 it falls to 0.067. With the defaults,
neutral values reach display white at W = 4.05. `tonemap_white` is
hidden, since W follows from the toe and shoulder settings; glow reads W.

**Implementation.** `RendererEnvironmentStorage` solves the curve on the
CPU (in `x / W`, with W mapped to 1) and folds the normalization and the
final scale into eight values: the toe and linear ends, the line's slope
and offset, the shoulder's end and its value there, and the two powers.
They travel as a second `vec4` (`tonemapper_params2`) next to
`tonemapper_params`: the Forward+ tonemap push constant grows from 112 to
128 bytes (the guaranteed limit), Mobile's from 80 to 96, and the
Compatibility tonemap UBO by 16 bytes. The shader
(`effects/tonemap_piecewise_inc.glsl`, shared by all three renderers)
evaluates one branch per channel. The folded form matches the reference
evaluation to 1e-14 in float64.

**Hue.** Applied per channel, like Godot's Filmic and Hable's reference:
bright saturated colors move toward the display primaries and
secondaries. ACES Reference and AgX handle highlight hue differently;
choose by look.

**Output.** SDR only, clamped to [0, 1], like ACES Reference.

Validation: [VALIDATION.md](VALIDATION.md#tonemapping). Cost: +0.002 ms
at 1.95 megapixels ([PERFORMANCE.md](PERFORMANCE.md#tonemapping)).

## Planned

1. ~~**ACES reference output transform.**~~ Done, above.
2. ~~**Filmic curve with toe and shoulder controls.**~~ Done, above.
3. ~~**Exposure metering.**~~ Done, above.

All three keep Godot's light units and exposure values unchanged.
