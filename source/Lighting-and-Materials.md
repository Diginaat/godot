# Lighting and Materials

The lighting work in this fork makes Forward+ shading more physically correct, **without changing Godot's light units**.
`light_energy`, attenuation, range, spot angles and physical light units all mean the same as before, and existing scenes load
as before.

## 1. Energy-correct diffuse and specular

**The problem.** In stock Godot, diffuse and specular are added as two separate layers. At grazing angles the specular
layer already reflects most of the light, but the diffuse layer still gets all of it. A smooth white plastic ball sends back
more light than it receives, which shows as a milky rim.

**The fix.** The diffuse layer now only gets what the specular layer did not reflect (`diffuse_response`). Smooth dielectrics
now measure about 0.995 mean in a white furnace test (stock: 1.129).

**What you do.** Nothing. It is always on. Your plastic and painted materials just look cleaner at grazing angles.
Burley and toon diffuse keep their own look on purpose.

## 2. Lights with a size

Set a size on a light and it now shapes the **shading**, not only the shadow softness:

- Omni and spot: `Light3D.light_size`.
- Sun: its angular distance.

What you get: round, realistic highlights on glossy surfaces (a lamp looks like a lamp, not a pin dot), correct soft terminator
on diffuse surfaces, and correct clearcoat and anisotropic highlights.

**Cost.** Lights with a size cost more per pixel than point lights. The shader only uses the sized path when a light in the
frame has a size, so scenes with only point lights pay nothing.

**When to use it.** Lamps, panels, the sun. Leave `light_size` at 0 for cheap fill lights.

## 3. Contact shadows from every light

Contact shadows catch tiny shadows that shadow maps miss: where objects touch the floor, creases, thin parts. Stock Godot ran
them for directional lights only. The fork runs them for **omni, spot and area lights** too.

- Enable `Light3D.shadow_contact_shadows_allow` on the light, with shadows on.
- The 8 nearest lights (by distance minus range) get the effect, to cap the cost.
- Uses the existing settings: `contact_shadow/enabled`, `shadow_length`, `surface_thickness`, and the light's
  `shadow_contact_shadows_blur`.
- Forward+ only.

## 4. Specular occlusion table

Reflections in crevices no longer glow where they should be dark. A lookup table gives better specular occlusion than the stock
heuristic when no bent normals are used. Automatic.

## When to reach for each

| Goal | Do this |
| --- | --- |
| Glossy highlights look too small and sharp | Set `light_size` on the light |
| Small props look like they float | Turn on contact shadows for the nearby light |
| Plastic rims look milky | Nothing: already fixed |
| You want to measure it yourself | `misc/lighting_test_project`, views `perf`, `contact` |
