# Weather and Wind

A native C++ weather system (`modules/weather`). One **world wind** moves grass, trees, cloth and physics bodies. A **Weather**
node blends between weather types and drives sky, rain, fog, lightning and sound. New weather types need no code.
Turn the module off at build time with `module_weather_enabled=no`.

## The building blocks

| Piece | Role |
| --- | --- |
| `WindServer` | The world's wind: speed, heading, gusts that travel with the wind, swing and turbulence. Same noise on CPU and in shaders |
| `WindZone3D` | Local wind in a sphere or box: fans, downdrafts, downwash, blasts, vortices, or a calm shelter |
| `WindReceiver3D` | Child of a `RigidBody3D`: drag from the wind, with torque when off-center |
| `Weather` (node) | Picks and blends weather types, runs the effects |
| `WeatherProfile` | One weather state (13 parameters). Blends smoothly |
| `WeatherLibrary` | The list of weather types by name. 11 built in |
| `WeatherEffect` resources | Sky, lighting, rain, haze, motes, lightning, sound. Scriptable |

Built-in types: **Clear, Partly Cloudy, Windy, Overcast, Mist, Fog, Drizzle, Light Rain, Heavy Rain, Storm, Thunderstorm.**

## Quick start

1. Add a **`Weather`** node to your level.
2. Pick a type in the `weather` dropdown. Change it at runtime and it blends over `transition_time`.
3. Run the game. Sky, light, fog, rain and wind all follow.

```gdscript
$Weather.weather = "Storm"      # blends over transition_time
```

## What the effects do

| Effect | You get |
| --- | --- |
| Lighting | Sun, sky light, exposure, volumetric and distance fog follow the weather |
| Sky | Clouds drift with the wind aloft. Uses your sky if it has a `cloud_coverage` uniform, otherwise the built-in weather sky (`WeatherSkyMaterial`) |
| Rain | GPU raindrops and impacts around the camera, with collision and a top-down **occlusion map**, so it is dry under roofs |
| Wet surfaces | Darkening, puddles with ripples, water running down walls, dry under cover |
| Haze and motes | Ground mist that thins with height, rain shafts leaning with the wind, floating droplets |
| Lightning | Flashes with 1 to 4 return strokes and cloud-to-ground bolts. `Weather.lightning_struck` for thunder |
| Sound | Rain, wind and thunder synthesized once per run. Thunder arrives after `distance / 343` seconds. Your own recordings override |

**Wet surfaces need a wet shader.** Use `res://.builtin/wet_surface.gdshader`, or call `weather_apply_wetness()` from
`res://.builtin/weather_wetness.gdshaderinc` in your own shader.

## Rain quality

| Quality | Drops | Impacts |
| --- | --- | --- |
| Low | 8,000 | 2,500 |
| Medium | 14,000 | 5,000 |
| High | 24,000 | 8,000 |
| Ultra | 40,000 | 12,000 |

## Make things follow the wind

- **Grass:** `GrassField3D`'s default material bends automatically.
- **Trees and your shaders:** include `res://.builtin/wind.gdshaderinc` and call `wind_tree_offset()` or `wind_grass_offset()`.
- **Cloth:** set `PhysXCloth3D.use_global_wind`.
- **Rigid bodies:** add a `WindReceiver3D` child.

## Add your own weather

Create a `WeatherProfile`, put it in a `WeatherLibrary`, and assign the library to the `Weather` node. No code. To add a brand-new
effect (snow, hail), subclass `WeatherEffect` and implement `_start`, `_stop`, `_update`, `_apply_quality`.

The weather never ends up in your scene file: the node restores your own values before every save.
