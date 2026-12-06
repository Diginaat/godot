# PhysX: Smoke, Fire and Dust (NVIDIA Flow)

`PhysXFlow3D` runs **NVIDIA Flow**, a sparse, unbounded gas grid that grows wherever the gas goes. It does pressure, vorticity and real
**combustion** (fuel, temperature, burn).

**When to use it:** campfires, explosions, chimney smoke, dust clouds, fog that swirls around moving bodies.

**How it runs.** On Godot's own `RenderingDevice` (Vulkan or Direct3D 12), **not CUDA**, so it works on any GPU the Forward+ or Mobile
renderer works on. Nothing goes through the CPU unless `cpu_readback` is on (needed for `sample_smoke()` and `sample_temperature()`,
for example heat damage from a fire).

## Quick start

1. Add a **`PhysXFlow3D`** node. It is the grid and the look.
2. Add one or more **`PhysXFlowEmitter3D`** nodes (a sphere or box) that feed it gas.
3. Press Play.

An emitter feeds the flow named in its `flow` path, or the scene's only flow if empty. So emitters can live inside other scenes, such as a
vehicle's wheels or a weapon's nozzle.

## Emitters

| Property | Meaning |
| --- | --- |
| `velocity`, `temperature`, `fuel`, `burn`, `smoke`, `divergence`, `couple_rate` | What the emitter adds to the gas |
| `collision` | Turn the emitter into a solid instead |

Physics bodies within `collision_range` are solids already (box, sphere, capsule, cylinder), and moving bodies push the gas.

### PhysXFlowPointEmitter3D

Feeds gas from a **cloud of points** instead of one shape. Hand it positions with `set_points()`, or set its `source` to a
`PhysXParticleFluid3D` and it takes its points from the fluid's particles by itself. The demo sets a liquid flamethrower on fire this way:
3,000 particles of the stream become hot fuel points, so the fire follows the arc and keeps burning where the liquid lands.

## Combustion

Per flow, in the Combustion group: how fast fuel burns, and the heat, smoke and expansion each burn adds (`combustion_*`).

| Want | Try |
| --- | --- |
| A clean gas flame | Lower `combustion_smoke_per_burn` |
| A flame whose heat does not linger | Lower `combustion_temperature_per_burn` |
| Heavy smoke that sinks | A negative `combustion_buoyancy_per_smoke` |

## Look

`PhysXFlowRenderEffect` draws every flow with Flow's ray marcher after transparent geometry, self-shadowed by the first `DirectionalLight3D`.
It installs itself. With no `Compositor` in the world it adds one, and your own `Compositor` is never modified.

| Property | Meaning |
| --- | --- |
| `smoke_density`, `smoke_color` / `smoke_ramp` | The smoke |
| `heat_ramp`, `temperature_range`, `emission_strength` | The fire's glow |
| `shadow_steps` | Self-shadow quality |
| `ray_march_step_scale` | Coarser steps are cheaper (for big or distant gas) |

### Point and spot lights in gas

Turn on `light_scattering` and nearby `OmniLight3D` and `SpotLight3D` glow in the gas, each with its own color, range and cone. With
`scattering_receive_shadows`, pillars in front of a lamp cut dark shafts through fog. About 0.7 ms at 1080p for one shadowed light over a
screen of ground fog. A light's `light_volumetric_fog_energy` scales its glow, and 0 keeps it out of the gas.

### Directional light scattering

With `scattering_directional`, a `DirectionalLight3D` scatters in the gas too. With `scattering_anisotropy` above 0, dust and smoke between the camera and the sun glow, brightest at their thin edges
(about 0.9 ms over a big dust column at quarter resolution). Scene shadows do not reach the gas yet, and neither do GI or area lights.

## Tips from the module docs

- **`max_blocks` is a GPU memory budget.** Flow reserves it all when the grid starts (about 0.45 MB per block, so the default 1024 is about 0.5 GB). A small plume uses a few hundred. `get_stats()` reports `active_blocks`, and gas that needs more is cut off with a warning.
- **Nozzle-like emitters need a high `couple_rate`** (about 100 to 250). The default 2 only nudges the gas toward the emitter's velocity. A low rate (0.1 to 0.3) on a wide emitter lets gas drift and streak.
- **An emitter's volume sets its cost, not its shape.** A thin box over the floor for ground fog is cheap. A sphere wide enough to cover the same floor keeps about three times the blocks.
- **`allocate` off:** the emitter keeps no blocks of its own and only acts where gas already is. A wide box with only a `velocity` is a free wind over the whole scene (the demo uses one to carry a flamethrower's fire around a shield).
- **Terrain is not a solid for the gas.** Use `floor_enabled` to keep gas above `floor_height`. Cold gas (`temperature` below 0, with `buoyancy`) slumps and spreads along a floor like dry-ice fog.
- **Solids stir the gas** with their own velocity, spin included, so a rotor, a door or a walker on a turntable moves it. A body's collision shapes must be its **direct children**.
- **Fire rises fast** because burning fuel adds a lot of heat. Lower `buoyancy` for flamethrowers. A negative `divergence` keeps a jet tight.
- **A grid cannot draw a crisp blowtorch or rocket cone.** Pair Flow with an opaque glowing mesh for the sharp core.
- Shaders compile the first time each is used and are kept in Godot's shader cache. The editor's flows pause while the project runs from the editor.

## Limits

- Solids for the gas: only box, sphere, capsule and cylinder shapes.
- Needs Forward+ or Mobile (not Compatibility, not headless).
- Each flow is its own grid, drawn back to front, so flows sharing space can sort wrongly.
- It draws after transparent geometry, so an additive mesh inside the gas is painted over. Use an opaque glowing mesh for a flame core.
- Creating a grid holds the main thread for one frame (65 to 91 ms measured).
- One step per rendered frame, so below 60 fps the gas falls behind game time.
- NanoVDB volume emitters are not supported. Flow does not build on macOS.
- In VR, the Flow gas is drawn per eye correctly.

<!-- physx-reference:start -->

## Full reference

Every property, method, signal and constant of the classes on this page, condensed from the PhysX module's own class reference (press F1 in the editor and search a class name for the complete text). The module and its class reference are by Wild Ox Studios (MIT license). Defaults are shown as the editor shows them.

### `PhysXFlow3D`

Inherits `Node3D`. NVIDIA Flow smoke, fire and dust, provided by the PhysX module.

Simulates gas with NVIDIA Flow: a sparse, unbounded grid (it grows wherever the gas goes) with pressure projection, vorticity confinement and combustion. It's fed by the `PhysXFlowEmitter3D` nodes whose `PhysXFlowEmitter3D.flow` points at it (or, with none set, by every emitter when this is the scene's only `PhysXFlow3D`); physics bodies within `collision_range` of those emitters are solids the gas flows around, and moving bodies push it. Flow runs on Godot's own `RenderingDevice` (Vulkan or Direct3D 12), and `PhysXFlowRenderEffect` draws it into the frame with Flow's own ray marcher, self-shadowed by the scene's first visible `DirectionalLight3D` -- straight from the GPU, at the simulation's full resolution. Nothing is read back to the CPU unless `cpu_readback` is on.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `buoyancy` | `float` | `2.0` | Upward acceleration per unit of temperature: hot gas rises, cool gas hangs. "Up" is opposite the project's default gravity. |
| `cell_size` | `float` | `0.05` | Simulation cell size in meters. Smaller is finer detail and more GPU cost. |
| `collide_with_bodies` | `bool` | `true` | Physics bodies near the gas become solids for it. Box, sphere, capsule and cylinder shapes are supported; convex, concave and heightmap shapes are not yet. |
| `collision_mask` | `int` | `1` | The physics layers whose bodies the gas collides with. |
| `collision_range` | `float` | `10.0` | How far from this flow's emitters (in meters) bodies are looked for. With `cpu_readback` on, the area the gas has spread to is searched as well. |
| `combustion` | `bool` | `true` | Fuel burns when hotter than `ignition_temperature`, releasing heat and smoke. The `combustion_*` properties set how much. |
| `combustion_buoyancy_per_smoke` | `float` | `0.0` | Lift per unit of smoke, the way `buoyancy` is lift per unit of temperature (up is against the project's gravity). Negative values make dense smoke sink: heavy black fuel smoke that settles instead of rising with the heat. |
| `combustion_burn_per_temperature` | `float` | `4.0` | How fast fuel burns: burn per second per unit of temperature above `ignition_temperature`, limited by the fuel there. Higher burns the fuel closer to the emitter. |
| `combustion_divergence_per_burn` | `float` | `0.0` | How much the gas expands where it burns, per unit of burn: positive values push the gas outward from the flame (a fireball that swells), `0` burns without expanding. |
| `combustion_fuel_per_burn` | `float` | `0.25` | Fuel used up per unit of burn. Lower values make the same fuel burn longer (and make more heat and smoke in total). |
| `combustion_smoke_per_burn` | `float` | `3.0` | Smoke made per unit of burn. Lower it for a clean gas flame; raise it for sooty fuel. With the defaults, one unit of fuel makes about 12 units of smoke. |
| `combustion_temperature_per_burn` | `float` | `5.0` | Heat released per unit of burn. With the defaults, one unit of fuel makes about 20 units of heat: lower it for a flame whose hot cap doesn't linger, without changing `cooling_rate` for all of the gas. |
| `cooling_rate` | `float` | `1.5` | How fast the gas cools (exponential, per second). |
| `cpu_readback` | `bool` | `false` | Copy temperature and smoke back to the CPU every few steps, for `sample_smoke`, `sample_temperature` and the `bounds` in `get_stats`. Off by default: it costs a full field copy each time and isn't needed for rendering. |
| `emission_strength` | `float` | `4.0` | How bright the `heat_ramp` glow is. `0` turns glowing off. |
| `floor_enabled` | `bool` | `false` | When enabled, gas never goes below `floor_height`: a wide solid lies under it (it reserves no blocks and holds no gas). Colliders can't describe terrain heightmaps or trimeshes, so without a floor gas sinks into the ground and spends the... |
| `floor_height` | `float` | `0.0` | The world height of the floor's top (used when `floor_enabled` is on). |
| `heat_ramp` | `Gradient` |  | How the gas glows by temperature, from `0` to `temperature_range`: each color is the glow at that temperature, its alpha how much it glows instead of showing the lit smoke. |
| `ignition_temperature` | `float` | `0.05` | The temperature above which fuel burns (see `combustion`). |
| `light_scattering` | `bool` | `false` | When enabled, nearby `OmniLight3D` and `SpotLight3D` nodes light the gas: each glows in the smoke in its own color, fading with distance the way it fades on surfaces (its `OmniLight3D.omni_range` / `SpotLight3D.spot_range`,... |
| `max_blocks` | `int` | `1024` | The most sparse blocks the gas may take up -- a GPU memory budget, since Flow reserves memory for all of them when the grid starts (about 0.45 MB a block: the default 1024 is roughly 0.5 GB). A small plume uses a few hundred; |
| `ray_march_step_scale` | `float` | `0.75` | The step of the ray march that draws the gas, in cells. Larger steps are coarser and cheaper: use them for a large grid or one seen from far away (an explosion in the distance), where fine detail doesn't show; |
| `scattering_anisotropy` | `float` | `0.4` | With `light_scattering`, how much the gas scatters light forward (toward a camera looking at the light) rather than evenly in every direction: `0` glows the same from every side, higher values make a bright halo when looking toward a... |
| `scattering_directional` | `bool` | `false` | With `light_scattering`, the scene's `DirectionalLight3D` nodes scatter in the gas too, on top of Flow's own sun lighting (which is the same from every side): with `scattering_anisotropy` above `0`, gas between the camera and the sun... |
| `scattering_max_lights` | `int` | `4` | With `light_scattering`, the most lights that glow in the gas at once (the strongest at it). Each one costs a short march toward it for every step of every pixel the gas covers. |
| `scattering_receive_shadows` | `PhysXFlow3D.ScatteringShadowFlags` | `3` | With `light_scattering`, which kinds of light have their glow in the gas blocked by scene objects: each point reads the light's own shadow (the one Godot already renders for meshes, so only for lights with `Light3D.shadow_enabled`), the... |
| `scattering_resolution` | `PhysXFlow3D.ScatteringResolution` | `2` | With `light_scattering`, the resolution the glow is worked out at. Scattered light and its shadows in a gas are soft, so `SCATTERING_RESOLUTION_QUARTER` (the default) reads the same as full at about a sixth of the cost; |
| `scattering_shadow_reach` | `float` | `4.0` | With `light_scattering`, how far (in meters) each point looks toward a light for gas that dims it. Beyond that, gas between a point and the light is ignored. |
| `scattering_shadow_steps` | `int` | `4` | With `light_scattering`, the steps of the march toward each light that lets the gas shade itself (a light inside thick smoke glows near it and dims further in). |
| `scattering_strength` | `float` | `1.0` | With `light_scattering`, a multiplier on the light the gas scatters. The glow is colored by `smoke_color`. |
| `shadow_steps` | `int` | `48` | How far the self-shadowing reaches toward the light, in steps of three quarters of a cell (48 is about 1.8 m at the default `cell_size`). Too few for the gas's width leaves it lit almost evenly. `0` turns self-shadowing off. |
| `smoke_color` | `Color` | `Color(0.8, 0.8, 0.8, 1)` | The smoke's color, lit by the scene's sun: white steam, gray or black smoke, brown dust, colored signal smoke. See also `smoke_ramp`. |
| `smoke_density` | `float` | `4.0` | Opacity per meter, per unit of smoke. Burning fuel makes a lot of smoke, so fire reads dense at the default; plain smoke or dust emitters may want 2-10. |
| `smoke_fade` | `float` | `0.65` | How fast smoke thins out (per second). Lower values let it climb and linger longer. |
| `smoke_ramp` | `Gradient` |  | The smoke's color by temperature, from `0` to `temperature_range` -- e.g. black soot near a fire turning light gray as it cools. Empty uses `smoke_color` at every temperature. Alpha is ignored (opacity comes from the smoke itself). |
| `temperature_range` | `float` | `2.0` | The temperature at the end of `heat_ramp`. |
| `vorticity` | `float` | `0.6` | Vorticity confinement: keeps small swirls alive for rolling, billowing gas. |

| Method | What it does |
| --- | --- |
| `get_stats() -> Dictionary` | Diagnostics: `running`, `error`, `start_ms` (grid creation), `step_ms`, `render_calls`, `render_outputs`, `readback_bytes`, `bounds` (the gas, with `cpu_readback`), `active_blocks` (sparse blocks in use, of `max_blocks`), `scatter_lights`... |
| `is_running() -> bool` | Whether Flow is running for this node (see the configuration warnings if not). |
| `sample_smoke(position: Vector3) -> float` | The smoke at `position` (world space), from the last CPU readback. Needs `cpu_readback`; returns `-1.0` without it. The readback lags a few frames behind the simulation. |
| `sample_temperature(position: Vector3) -> float` | The temperature at `position` (world space), from the last CPU readback, in the same units as `PhysXFlowEmitter3D.temperature`, `ignition_temperature` and `temperature_range` -- e.g. how much a fire hurts or how hot a sensor reads. |

| Constant | Value | Meaning |
| --- | --- | --- |
| `SCATTERING_RESOLUTION_FULL` | 0 | The glow is worked out for every pixel. |
| `SCATTERING_RESOLUTION_HALF` | 1 | Half the resolution each way (a quarter of the pixels), scaled up depth-aware. |
| `SCATTERING_RESOLUTION_QUARTER` | 2 | A quarter of the resolution each way, scaled up depth-aware. |
| `SCATTERING_SHADOW_OMNI` | 1 | `OmniLight3D` shadows block their glow in the gas. |
| `SCATTERING_SHADOW_SPOT` | 2 | `SpotLight3D` shadows block their glow in the gas. |

### `PhysXFlowEmitter3D`

Inherits `Node3D`. A source of smoke, heat and fuel for a `PhysXFlow3D`, or a solid in it.

Feeds the `PhysXFlow3D` its `flow` path points at; with `flow` empty it feeds the scene's only `PhysXFlow3D` (a warning asks you to set `flow` when there are several). So it can live anywhere -- inside a vehicle scene by its wheels, say, following the vehicle -- and a level with several flows sets `flow` per instance. With `collision` on, it's a solid instead: the gas inside it takes on its motion and holds nothing. Physics bodies near the gas are solids already (see `PhysXFlow3D.collide_with_bodies`); this is for shapes that aren't physics bodies.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `allocate` | `bool` | `true` | Whether the emitter grows the gas grid to cover itself. Off, it acts only where there's gas already: a wind or drag zone over a large area (its `velocity` pushes the smoke and fire that reach it, its `temperature` cools them at... |
| `burn` | `float` | `0.0` | Burn amount put in (combustion that is already under way). |
| `collision` | `bool` | `false` | Make this a solid the gas flows around, moving with this node, instead of a source. |
| `couple_rate` | `float` | `2.0` | How strongly the emitter drives the gas toward its values (per second). |
| `divergence` | `float` | `0.0` | Expansion put in: positive pushes gas outward, as from an explosion. |
| `enabled` | `bool` | `true` | Whether the emitter is active. |
| `flow` | `NodePath` | `NodePath("")` | The `PhysXFlow3D` to feed. Empty: the scene's only one. |
| `fuel` | `float` | `0.0` | Fuel put in; it burns above the flow's `PhysXFlow3D.ignition_temperature`, making heat and smoke. |
| `radius` | `float` | `0.5` | Sphere radius in meters. |
| `shape` | `PhysXFlowEmitter3D.Shape` | `0` | The emitter's shape. |
| `size` | `Vector3` | `Vector3(1, 1, 1)` | Box size in meters. |
| `smoke` | `float` | `1.0` | Smoke put in. |
| `temperature` | `float` | `1.0` | Temperature put in: hot gas rises and glows (see `PhysXFlow3D.heat_ramp`). |
| `velocity` | `Vector3` | `Vector3(0, 2, 0)` | Velocity put in, in this node's own frame (a nozzle turns with the node), in m/s. |

| Method | What it does |
| --- | --- |
| `get_flow() -> PhysXFlow3D` | The `PhysXFlow3D` this emitter feeds right now, or `null`. |
| `get_motion_velocity() -> Vector3` | This node's world-space velocity over the last physics step (what a solid pushes into the gas). |

| Constant | Value | Meaning |
| --- | --- | --- |
| `SHAPE_SPHERE` | 0 | A sphere of `radius`. |
| `SHAPE_BOX` | 1 | A box of `size`. |

### `PhysXFlowPointEmitter3D`

Inherits `Node3D`. A cloud of points that feed smoke, heat and fuel into a `PhysXFlow3D`.

Each point writes its values into the gas cells around it, the way `PhysXFlowEmitter3D` writes them into its sphere or box. Use it for sources that are many small things rather than one shape: the particles of a burning liquid stream (fire that follows an arcing flamethrower stream and stays where it lands), sparks, a trail. Give it the points with `set_points` each physics step when they move; they stay until replaced, so a still cloud is set once. To burn a liquid, set `source` to its `PhysXParticleFluid3D` instead: the emitter then takes its points from the fluid's particles every step by itself. Positions and velocities are in this node's space. Values without a per-point array (`set_point_temperatures`, `set_point_fuels`, `set_point_smokes`) come from this node's properties, and so do points past the end of a shorter array.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `allocate` | `bool` | `true` | Whether the points grow the gas grid to cover themselves. Off, they act only where there's gas already. |
| `burn` | `float` | `0.0` | Burn written at each point. Most fires set `fuel` and `temperature` instead and let the gas burn on its own. |
| `couple_rate` | `float` | `200.0` | How fast the cells around each point take on its values, per second. The default (the Flow SDK's) sets them within a step: a point covers only a few cells, so it has to be strong to count. Lower it for points that should only nudge the gas. |
| `divergence` | `float` | `0.0` | Expansion at each point: positive values push the gas outward. |
| `enabled` | `bool` | `true` | Off, the emitter feeds nothing (its points are kept). |
| `flow` | `NodePath` | `NodePath("")` | The `PhysXFlow3D` to feed. Empty: the scene's only one. |
| `fuel` | `float` | `0.0` | Fuel at points without their own (`set_point_fuels`). With `temperature` above `PhysXFlow3D.ignition_temperature`, it burns. |
| `smoke` | `float` | `1.0` | Smoke at points without their own (`set_point_smokes`). |
| `source` | `NodePath` | `NodePath("")` | A `PhysXParticleFluid3D` (PBD or MPM) whose particles become the points: every step the emitter replaces its points with the fluid's particle positions, at most `source_max_points` of them spread over the whole fluid, and drops per-point... |
| `source_max_points` | `int` | `3000` | The most points taken from `source` each step; a larger fluid gives every Nth particle. A few thousand cover a stream; past that the cost grows with little visible gain. |
| `substeps` | `int` | `1` | How many times per step the points write into the gas, each time moved back along their velocity by part of the step. More substeps draw a moving point as a streak instead of a dot, for fast points far apart. |
| `temperature` | `float` | `1.0` | Temperature at points without their own (`set_point_temperatures`). |
| `velocity` | `Vector3` | `Vector3(0, 0, 0)` | Velocity, in m/s in this node's space, of points without their own (see `set_points`). With no velocities at all (this one zero and none per point), the points leave the gas's motion alone, so a burning stream's fire rises from it freely. |

| Method | What it does |
| --- | --- |
| `clear_points() -> void` | Removes all points and per-point values: the emitter feeds nothing until `set_points` is called again. |
| `get_flow() -> PhysXFlow3D` | The `PhysXFlow3D` this emitter feeds right now, or `null`. |
| `get_source() -> PhysXParticleFluid3D` | The `PhysXParticleFluid3D` `source` points at, or `null`. |
| `get_point_count() -> int` | How many points the emitter has. |
| `get_point_fuels() -> PackedFloat32Array` | The per-point fuel set with `set_point_fuels`. |
| `get_point_smokes() -> PackedFloat32Array` | The per-point smoke set with `set_point_smokes`. |
| `get_point_temperatures() -> PackedFloat32Array` | The per-point temperatures set with `set_point_temperatures`. |
| `get_point_velocities() -> PackedVector3Array` | The per-point velocities set with `set_points`. |
| `get_points() -> PackedVector3Array` | The point positions set with `set_points`. |
| `set_point_fuels(fuels: PackedFloat32Array) -> void` | Fuel per point, in the order of `get_points`; points past its end use `fuel`. |
| `set_point_smokes(smokes: PackedFloat32Array) -> void` | Smoke per point, in the order of `get_points`; points past its end use `smoke`. |
| `set_point_temperatures(temperatures: PackedFloat32Array) -> void` | Temperature per point, in the order of `get_points`; points past its end use `temperature`. |
| `set_points(positions: PackedVector3Array, velocities: PackedVector3Array = PackedVector3Array()) -> void` | Sets the points, in this node's space, and optionally their velocities in m/s (points past the end of `velocities` use `velocity`). |

### `PhysXFlowRenderEffect`

Inherits `CompositorEffect`. Draws every `PhysXFlow3D` into the frame.

A `CompositorEffect` that runs after transparent geometry and draws each `PhysXFlow3D` in the world with NVIDIA Flow's ray marcher, compositing the gas into the scene color and against the scene depth. A `PhysXParticleFluid3D` drawn in `PhysXParticleFluid3D.RENDER_MODE_SCREEN_SPACE` writes its surface into that depth before transparent geometry, so the gas is marched up to the liquid. `PhysXFlow3D` installs it by itself, so there's normally nothing to set up (see `PhysXFlow3D`). Adding one to your own `Compositor` is also fine, for example to control its order among your effects: it is then used as is and not added a second time.

| Method | What it does |
| --- | --- |
| `static get_world_compositor(world: World3D) -> Compositor` | The `Compositor` `world` renders with, which `World3D` doesn't expose to scripts. For diagnostics and tests. |

<!-- physx-reference:end -->
