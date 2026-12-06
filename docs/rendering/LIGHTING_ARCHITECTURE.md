# Lighting architecture

How direct and indirect light reach a pixel in this fork's Forward+ renderer,
and what the lighting work changed. Research and reasons are in
[RESEARCH.md](RESEARCH.md); material math in
[MATERIAL_RESPONSE.md](MATERIAL_RESPONSE.md).

## Scope

- Forward+ (clustered) is the target. Mobile shares the light functions and
  must compile and stay correct, but is not tuned.
- Godot's light units are unchanged: `light_energy`, `light_indirect_energy`,
  attenuation, range, spot angles and the physical light units option keep
  their meaning and values. Existing scenes load as before.
- Light clustering is unchanged. A light with a size is an ordinary omni or
  spot light in the cluster, culled by its range.

## Data flow for one pixel

1. **Material inputs** (albedo, metallic, roughness, specular, clearcoat,
   anisotropy) are read in `scene_forward_clustered.glsl`.
2. **Per pixel, once:** the DFG LUT gives the specular lobe's directional
   albedo for this view, with multiple scattering
   (`specular_albedo = energy_compensation · ((f90 − f0)·envBRDF.x + f0·envBRDF.y)`).
   `diffuse_response = 1 − specular_albedo` is what the diffuse layer can
   still receive. This is computed even when ambient light is disabled,
   because direct lights use it too. Direct diffuse is accumulated without
   it and multiplied once after the light loops (Lambert and Lambert-wrap
   only), so the loops carry no extra per-pixel state.
3. **Indirect light:** sky, reflection probes, SDFGI, VoxelGI, lightmaps and
   OSC-GI fill `ambient_light` and `indirect_specular_light`. Ambient is
   multiplied by `diffuse_response`, reflections by `specular_albedo`.
4. **Direct light:** directional lights in a loop, then omni and spot lights
   from the cluster (`light_process_omni`, `light_process_spot` in
   `scene_forward_lights_inc.glsl`), each calling `light_compute` with the
   light's angular size.
5. **Output:** diffuse and specular are combined, fog applied, and the HDR
   color is written. Tone mapping happens later in `effects/tonemap.glsl`
   ([COLOR_SCIENCE.md](COLOR_SCIENCE.md)).

## Light size

The size a user sets on a light (`light_size` for omni and spot, the angular
distance for the sun) now shapes the shading, not only the shadow penumbra.
Before, the size was used for shading only when soft shadows were on, and
only as a wrap term (`N·L + A`) that added light.

The renderer passes `A = sin²σ`, where σ is the half-angle the light
subtends:

- Omni and spot: `sin σ = radius / distance`, clamped to 1.
- Directional: the light stores `1 − cos(angular diameter)`, and
  `sin²(d/2) = (1 − cos d) / 2`, so `A = size · 0.5`.

The sized-light shading is behind a specialization constant
(`use_light_size`, set when a light in the frame has a size), so frames
without sized lights compile the original point-light loop
([PERFORMANCE.md](PERFORMANCE.md#point-light-regression)).

With `A = 0` (a point light) every function takes its original code path,
and the result is identical to stock Godot (measured, see
[VALIDATION.md](VALIDATION.md)).

## `light_compute` with a size

| Term | Point light (A = 0) | Light with a size (A > 0) |
| --- | --- | --- |
| Diffuse cosine | `max(N·L, 0)` | Exact sphere irradiance with horizon clipping (`sphere_light_cosine`, Snyder 1996) |
| Lambert and Lambert-wrap diffuse | × `diffuse_response` (once, after the loops) | same |
| Burley diffuse | as before | H for Burley uses the light center |
| Isotropic GGX specular | GGX · Smith · Schlick | LTC integral of the GGX lobe over the sphere's ellipse (`ltc_evaluate_sphere`, Heitz and Hill 2017), with LTC Fresnel terms |
| Clearcoat | Kelemen visibility, F0 0.04 | LTC sphere integral at the clearcoat roughness |
| Anisotropic GGX | as before | Representative point direction, with a normalization ≤ 1 from the widened lobe `α' = α + sinσ / (2√(V·H))` |
| Shadows | Godot's PCF / soft shadows | unchanged; the same size drives the penumbra |

`ltc_evaluate_sphere` lives in `area_lights_inc.glsl` and uses the LTC LUTs
Godot already ships for area lights. Each call does one LUT fetch, builds the
inverse LTC matrix, projects the sphere to an ellipse, finds its principal
axes with a Jacobi rotation, solves a cubic for the ellipse's form factor
(Blinn's smallest root, the others from Vieta), and returns the integral
divided by the sphere's solid-angle cosine term so the light's energy stays
what Godot's units define.

## What is unchanged

- Light units and attenuation curves.
- Clustering, shadow atlas, shadow filters.
- Area lights (rect, already LTC), except that their diffuse term now also
  takes `diffuse_response`.
- Unshaded, toon, lightmap and GI code paths except the
  `diffuse_response` factor on ambient.

## Files

| File | Role |
| --- | --- |
| `servers/rendering/renderer_rd/shaders/forward_clustered/scene_forward_clustered.glsl` | Per-pixel `specular_albedo` and `diffuse_response`; directional light size |
| `servers/rendering/renderer_rd/shaders/forward_mobile/scene_forward_mobile.glsl` | Same for Mobile, with the Lazarov analytic DFG fit |
| `servers/rendering/renderer_rd/shaders/scene_forward_lights_inc.glsl` | `light_compute`, omni and spot size |
| `servers/rendering/renderer_rd/storage_rd/light_storage.cpp` | `has_sized_lights()` for the specialization constant |
| `servers/rendering/renderer_rd/forward_clustered/render_forward_clustered.cpp` | Sets `use_light_size` in the base specialization |
| `servers/rendering/renderer_rd/shaders/area_lights_inc.glsl` | `sphere_light_cosine`, `solve_cubic`, `ltc_evaluate_sphere` |
| `misc/lighting_test_project/` | Validation and performance scene |
