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
