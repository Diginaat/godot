# Atmosphere and Sky

`Environment.atmosphere_enabled` renders a real planet atmosphere, using the method from Hillaire's 2020 paper
*A Scalable and Production Ready Sky and Atmosphere Rendering Technique*. You get blue days, orange sunsets, hazy distance and a
sun that turns red near the horizon, all from physics instead of painted gradients.

## What you get

- **Sky.** Light scattering from up to 4 directional lights, including multiple scattering.
- **Sun disk.** Seen through the atmosphere, so it reddens at low angles.
- **Ambient light and reflections.** The sky's color reaches materials through Godot's normal sky lighting.
- **Aerial perspective (Forward+).** Distant objects turn blue-gray, and a low sun reddens them. Applied behind Godot's fog.
- **Sun color.** With `atmosphere_sun_transmittance`, the sun's light that shades surfaces matches the light in the sky.

## When to use it

Outdoor scenes, time-of-day systems, big landscapes. Skip it for interiors or stylized skies.

## Quick start

1. In your `Environment`, set `atmosphere_enabled = true`.
2. Use a **black or star** background. The atmosphere treats the background as space behind it. A `PhysicalSkyMaterial` underneath
   would count the sky twice.
3. Set up a `DirectionalLight3D` as the sun and rotate it to change the time of day.

## Settings

Units: distances in km, coefficients in 1/Mm in the editor. Defaults are Earth's.

| Property | Meaning |
| --- | --- |
| `atmosphere_planet_radius`, `atmosphere_height` | Planet size and atmosphere thickness |
| `atmosphere_rayleigh_scattering`, `atmosphere_rayleigh_scale_height` | Blue sky color and how fast the air thins |
| `atmosphere_mie_scattering`, `atmosphere_mie_absorption`, `atmosphere_mie_scale_height`, `atmosphere_mie_anisotropy` | Haze and the glow around the sun |
| `atmosphere_ozone_absorption` | Ozone, which gives deep blue twilight skies |
| `atmosphere_ground_albedo` | Light bounced from the ground |
| `atmosphere_sun_transmittance` | Tint the sun by the air it passes through |

The planet surface sits at world `y = 0`.

## Cost

About **0.095 ms** at 1440p on an RTX 3060. The big tables only rebuild when you change the medium. Accuracy against an
independent reference: 1 to 2.5 percent in daylight, up to about 10 percent at deep twilight.

## Limits

- Not in the Compatibility renderer. Mobile gets the sky and reflections but no aerial perspective.
- The planet's shadow is binary, and there are no terrain or cloud shadows inside the air.
- Aerial perspective reaches 128 km. Materials with `fog_disabled` skip it.

Pair it with [[Weather and Wind]] for clouds and storms, and [[Color and Tonemapping]] to set exposure.
