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

## Project settings

| Setting | Default | What it does |
| --- | --- | --- |
| `weather/quality` | High | Quality for `Weather` nodes whose own `quality` is Auto: Low, Medium, High or Ultra. Effects use it for particle counts, map sizes and shader detail |
| `weather/wind/default_speed` | 3 m/s | Wind speed at startup. Grass, trees, cloth and `WindReceiver3D` bodies react to it in the editor too |
| `weather/wind/default_direction_degrees` | 30 | Heading at startup. 0 blows toward -Z, increasing clockwise seen from above (90 blows toward +X) |
| `weather/wind/default_gustiness` | 0.3 | How much the wind varies in gusts, 0 (steady) to 1 |
| `weather/wind/default_turbulence` | 0.3 | Small-scale unsteadiness, 0 to 1: how much grass and leaves flutter |
| `weather/wind/gust_scale` | 40 m | Size of the gusts. Gust fronts this size sweep across the world at the wind's speed |

## Effect settings

Every effect is a resource in `Weather.effects`, and every one has an `enabled` switch.

### Lighting (`WeatherLightingEffect`)
`overcast_shadow_blur` (6): how soft the sun's shadow gets under full overcast. `storm_fog_color`: the volumetric fog tint in the darkest weather. `storm_sky_dimming` (0.5): how much storm clouds dim the sky light.

### Sky (`WeatherSkyEffect`)
`cloud_wind_multiplier` (3): how much faster clouds drift than the ground wind. `cloud_wind_veer_degrees` (15): how far the wind aloft turns from the ground wind.

### Rain (`WeatherRainEffect`)

| Setting | Default | Meaning |
| --- | --- | --- |
| `area_size` | 36 m | Width of the box around the camera where it rains. Farther rain is the haze's job |
| `emit_height` | 14 m | Height above the camera where drops start |
| `fall_speed` | 11 m/s | Drop speed. Real rain is 5 to 9, a little faster reads better |
| `wind_multiplier` | 0.85 | How much of the wind's speed the drops take on |
| `streak_length`, `streak_width` | 1.1 m, 0.005 m | A drop's streak. Far drops are never thinner than a pixel and a half |
| `opacity`, `emission`, `sky_reflection` | 0.35, 0.5, 1.6 | Drop opacity, self-lit glow (keeps rain visible at night) and how bright the sky looks in the drops |
| `impacts_enabled`, `impact_mist` | on, off | Splashes on hits, and an optional faint puff (off because single puffs can look like snowflakes) |
| `collision_refresh_interval` | 0.2 s | How often the collision height field is recaptured while it rains |
| `occlusion_enabled` | on | Surfaces under cover stay dry |
| `occlusion_area_size`, `occlusion_capture_height`, `occlusion_update_step` | 64 m, 60 m, 4 m | Size of the occlusion map, the height it is captured from, and how far the camera moves before it re-renders |
| `cover_layers`, `rain_layers` | | Which render layers count as cover, and which layers the drops use |

### Haze (`WeatherHazeEffect`)

| Setting | Default | Meaning |
| --- | --- | --- |
| `density` | 0.7 | Ground mist density per unit of the weather's fog density |
| `height_falloff` | 0.15 | How fast the mist thins with height: it halves every 1 / this meters |
| `patchiness`, `patch_size`, `wisp_strength` | 0.6, 96 m, 0.45 | How the mist breaks into patches and wisps |
| `rain_density`, `rain_height` | 0.012, 15 m | The rain shafts' density and how fast they thin with height |
| `spray_density` | 0.06 | Splash spray hugging the ground. Grows with the square of the rain |
| `distance` | 128 m | How far the volumetric fog reaches (the haze volume is four times as wide) |
| `sky_affect`, `brightness` | 0.75, 1.0 | How much the haze covers the sky, and how much sky and ambient light it takes |
| `ground_mask`, `ground_smoothing`, `camera_height` | | The physics layers the ground ray hits, how fast the haze follows a new ground height, and the camera height used when the ray hits nothing |
| `shaft_evolve_speed` | 0.006 | How fast patches and shafts change shape |

### Motes (`WeatherMotesEffect`)
`amount` (1), `radius` (14 m), `height` (6 m), `lifetime` (5 s), `wind_drift` (0.06), `max_drift_speed` (1.5 m/s) and `mote_layers`.

### Lightning (`WeatherLightningEffect`)

| Setting | Default | Meaning |
| --- | --- | --- |
| `color`, `glow_color` | | Flash and cloud color, and the glow around the bolt's white core |
| `energy` | 2.5 | The flash light's energy at the first return stroke of a mid-distance strike |
| `distance_min`, `distance_max` | 300 m, 3000 m | How near and far a random strike lands. Near strikes light the scene more |
| `cloud_base_height` | 1200 m | Height of the cloud base the bolts come from |
| `ground_strike_chance` | 0.4 | Share of flashes that are cloud-to-ground bolts |
| `bolt_levels`, `bolt_roughness`, `max_branches` | 7, 0.22, 6 | The bolt's shape: subdivision, how jagged it is, and how many branches |
| `preview_hold_time`, `strike_lightning` | 8 s | The editor's **Strike Lightning** preview button |

### Sound (`WeatherSoundEffect`)
`volume_db` (-4) and per-sound trims `rain_volume_db`, `wind_volume_db`, `thunder_volume_db`; `audio_bus` (default Master); `wind_full_speed` (20 m/s, where the wind sound is at full loudness). To use your own recordings instead of the synthesized
sounds, set `rain_sound`, `heavy_rain_sound`, `wind_sound`, `thunder_sounds` and `near_thunder_sounds`.

## Add your own weather

Create a `WeatherProfile`, put it in a `WeatherLibrary`, and assign the library to the `Weather` node. No code. To add a brand-new
effect (snow, hail), subclass `WeatherEffect` and implement `_start`, `_stop`, `_update`, `_apply_quality`.

The weather never ends up in your scene file: the node restores your own values before every save.
