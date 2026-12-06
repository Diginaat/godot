# PhysX: Fluids and Granular Materials

## PhysXParticleFluid3D: liquid

A node that fills a box with fluid particles. They collide with the rigid bodies in the same space.

**When to use it:** water poured into a basin, a faucet or hose, a flamethrower stream, splashes around a body.

### Two solvers

| `solver` | Runs on | Notes |
| --- | --- | --- |
| **PBD (CUDA)** | NVIDIA GPU with CUDA | PhysX position-based fluid. Supports isosurface meshing and foam |
| **MPM (compute)** | Any GPU, through Godot's compute | Cross-vendor. No CUDA needed |
| **Auto** (default) | | PBD when CUDA is present, otherwise MPM |

The MPM grid is block-sparse and boundless: it only allocates blocks the fluid touches and follows the fluid as it flows, so fluid
runs off ledges and spreads freely. Add a `WorldBoundaryShape3D` to `mpm_colliders` for a true floor.

### Main settings

| Property | Meaning |
| --- | --- |
| `particle_count`, `particle_size` | How many, and how big |
| `viscosity`, `surface_tension`, `cohesion`, `vorticity` | How it flows and clumps |
| `adhesion`, `surface_friction` | How it sticks to surfaces (too little friction frays a pool into droplets) |
| `emitting`, `emission_rate`, `emission_radius`, `emission_velocity` | Stream particles over time, like a faucet. The oldest are recycled at `particle_count` |
| `foam_enabled` | Foam, spray and bubbles where the fluid is agitated (PBD) |
| `get_submersion(world_aabb)` | 0 to 1: how much of a box is under fluid, for your own buoyancy |

### Three ways to draw it (`render_mode`)

| Mode | Look | Cost | Notes |
| --- | --- | --- | --- |
| **Particles** (default) | Spheres | Lowest | Foam is a second cloud |
| **Isosurface** | A smooth liquid mesh | Highest | A real mesh: casts shadows, shows in reflections |
| **Screen Space** | Surface built on the screen each frame | Low | Lit by every light, refracts what is behind it. Casts no shadow and is not in reflections |

On the 30,000-particle showcase at 1080p: Screen Space costs 1.5 ms (MPM) and 4.6 ms (PBD), against 4.0 and 13.5 ms for Isosurface.
Use a `StandardMaterial3D` as `material_override` to set the look (albedo, alpha, roughness, refraction).

### Colliders for MPM

`mpm_colliders` takes sphere, box, capsule, cylinder and world boundary shapes. For a mesh, like a statue, add a
`GPUParticlesCollisionSDF3D` around it, press **Bake SDF** in the 3D toolbar, and list it in `mpm_colliders`. A skinned mesh bakes in its
bind pose, so freeze the pose first.

### Good to know

- **Buoyancy is soft.** Bodies splash and displace fluid, but a light body does not cleanly float. Drive real buoyancy from
  `get_submersion()`, or use [[PhysX Water and Boats]].
- The GPU sim does **not run in the editor**. Press Play to see it. The node has a gizmo for the spawn box, emission radius and direction.

## PhysXGranular3D: sand, gravel and snow

A subclass of the fluid whose particles act as grains. They pile up, hold a slope (`friction` is the angle of repose in degrees), and
get plowed and cratered by bodies moving through them. Tune with `density`, `hardness` and `grain_cohesion`.

- Always uses the **MPM** solver (only MPM can hold a real pile), so it runs on any GPU.
- Unlike fluid, it is confined to `mpm_domain_size`.
- There is no isosurface. It draws as spheres.

## Related

[[PhysX Smoke and Fire]] can burn fluid: a `PhysXFlowPointEmitter3D` can take its points from a fluid's particles, so a liquid
flamethrower leaves fire where it lands. Light shafts are blocked by screen-space fluid, see [[PhysX Visual Effects]].

<!-- physx-reference:start -->

## Full reference

Every property, method, signal and constant of the classes on this page, condensed from the PhysX module's own class reference (press F1 in the editor and search a class name for the complete text). The module and its class reference are by Wild Ox Studios (MIT license). Defaults are shown as the editor shows them.

### `PhysXParticleFluid3D`

Inherits `GeometryInstance3D`. A GPU position-based fluid simulated by the PhysX physics backend.

Fills a box-shaped region with fluid particles that are simulated on the GPU and collide with the rigid bodies in the same space. The particles are drawn as a `MultiMesh` of small spheres; `GeometryInstance3D.material_override` applies to them. Particles can also be streamed in over time by enabling `emitting`, which turns the node into a faucet or hose: particles spawn near the node origin at `emission_rate` per second with `emission_velocity` (in node-local space) and, once `particle_count` is reached, the oldest particles are recycled. Two solvers back the node, chosen by `solver`. The **PBD** solver is PhysX 5's position-based fluid and needs a usable CUDA device; it supports foam (`foam_enabled`) and the anisotropic surface (`surface_anisotropy`). The **MPM** solver is a material-point-method fluid that runs on any GPU through plain compute shaders, for machines without CUDA;

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `adhesion` | `float` | `0.0` | PBD solver only. How much the fluid sticks to the surfaces it touches: `0` runs off cleanly like water, higher values cling like honey or blood on a wall. |
| `cohesion` | `float` | `0.02` | How strongly particles clump together. Higher values give a more gel-like fluid. |
| `emission_radius` | `float` | `0.1` | Radius of the disc around the node origin that streamed particles spawn within, in meters. Only used while `emitting`. |
| `emission_rate` | `float` | `2000.0` | Number of particles spawned per second while `emitting`. |
| `emission_velocity` | `Vector3` | `Vector3(0, -3, 0)` | Initial velocity given to streamed particles, in node-local space (it is rotated by the node's global transform). Its length is the spawn speed. Only used while `emitting`. |
| `emitting` | `bool` | `false` | When enabled, the node continuously streams new particles from its origin, acting as a faucet or hose. Once `particle_count` particles are live, the oldest are recycled to make room. |
| `foam_buoyancy` | `float` | `0.9` | How strongly bubble-type foam particles (those below the surface) rise back up, from 0 to 1. Only used when `foam_enabled` is set. |
| `foam_enabled` | `bool` | `false` | When enabled, the solver spawns diffuse particles — foam, spray and bubbles — wherever the fluid is agitated enough (splashes, streams hitting a pool, fast-moving crests). They do not affect the fluid. |
| `foam_lifetime` | `float` | `1.5` | How long, in seconds, a diffuse particle lives before it disappears. Only used when `foam_enabled` is set. |
| `foam_particle_count` | `int` | `16384` | Maximum number of diffuse particles. Only used when `foam_enabled` is set. |
| `foam_size` | `float` | `0.0` | Froth clump scale, in meters, for the foam layer — independent of `particle_size`. Larger values give chunkier sea-foam, smaller values a finer spray. `0` means follow `particle_size`. Only used when `foam_enabled` is set; |
| `foam_threshold` | `float` | `300.0` | How agitated the fluid must be locally before diffuse particles spawn there. Lower values produce foam more readily. Only used when `foam_enabled` is set. |
| `gravity_scale` | `float` | `1.0` | Multiplies the gravity the fluid falls with. The PBD solver takes a change at once; the MPM solver takes it at its next configure (`spawn`, or a grid rebuild), like `viscosity`. |
| `mpm_auto_colliders` | `bool` | `false` | MPM solver only. When enabled, the fluid also collides with every non-static `PhysicsBody3D` overlapping `mpm_domain_size` each step — the player, thrown objects, moving platforms — without listing them in `mpm_colliders`, the way the PBD... |
| `mpm_colliders` | `NodePath[]` | `[]` | MPM solver only. `PhysicsBody3D` (or `CollisionShape3D`) nodes the fluid collides with, resolved to an analytic sphere, box, capsule, cylinder or plane from each node's first shape. |
| `mpm_domain_size` | `Vector3` | `Vector3(6, 6, 6)` | MPM solver only. The MPM fluid is **boundless** — its grid follows the fluid, so this no longer confines it. It still sets: the box `spawn` fills (with `spawn_region_size`), the volume `mpm_auto_colliders` scans for nearby bodies, and —... |
| `mpm_grid_resolution` | `int` | `0` | `PhysXGranular3D` only (hidden on the fluid). Number of dense grid cells along the box's X axis. `0` derives it from `particle_size` at roughly two cells per grain. |
| `mpm_stiffness` | `float` | `6000.0` | MPM solver only. Pressure stiffness of the weakly-compressible fluid. Higher values resist compression harder (less springy, more incompressible) but need more `mpm_substeps` to stay stable. |
| `mpm_substeps` | `int` | `5` | MPM solver only. Simulation substeps per physics frame. More substeps are more stable and more expensive; the grid-density pressure model stays stable at low counts, so the default is deliberately small. |
| `particle_count` | `int` | `4096` | Capacity of the particle buffer. For `spawn` this is also limited by how many fit in `spawn_region_size` at `particle_size` spacing; for `emitting` it is the point at which the oldest particles start being recycled. |
| `particle_size` | `float` | `0.1` | Rest distance between neighboring particles, in meters. Also the diameter of the rendered spheres. Drives the fluid's rest density. |
| `render_mode` | `PhysXParticleFluid3D.RenderMode` | `0` | How the fluid is drawn. `RENDER_MODE_ISOSURFACE` marches a mesh every few steps (the most expensive on the CPU (PBD) path, but a real mesh: it casts shadows and shows in reflections and other cameras); |
| `screen_space_radius` | `float` | `1.5` | With `RENDER_MODE_SCREEN_SPACE`, each particle's sphere, in `particle_size`: larger merges sparse particles (a fast stream) into one surface. |
| `screen_space_refraction` | `float` | `0.04` | With `RENDER_MODE_SCREEN_SPACE` and no material override, how much the fluid bends what is behind it. A `StandardMaterial3D` override with refraction on uses its own refraction scale instead. |
| `screen_space_resolution` | `PhysXParticleFluid3D.ScreenSpaceResolution` | `1` | With `RENDER_MODE_SCREEN_SPACE`, the resolution the particles are splatted and smoothed at; the surface is still shaded at full resolution, and its edge against the scene's geometry stays sharp. |
| `screen_space_smoothing` | `float` | `3.0` | With `RENDER_MODE_SCREEN_SPACE`, how far the surface is smoothed, in `particle_size`: higher melts the spheres into a calmer surface. |
| `screen_space_tint` | `Color` | `Color(0.53, 0.85, 0.92, 1)` | With `RENDER_MODE_SCREEN_SPACE` and no material override, the colour 10 cm of fluid lets through: what's behind it is tinted by that through 10 cm and more deeply through more (the default takes out red first, so deep water turns... |
| `solver` | `PhysXParticleFluid3D.SolverBackend` | `0` | Which fluid solver simulates the particles. `Auto` uses the PBD solver when a CUDA device is present and falls back to the MPM compute solver otherwise; the dropdown shows which one it picks on this machine. |
| `spawn_on_ready` | `bool` | `true` | When enabled, `spawn` runs automatically the first time the node enters the world outside the editor. |
| `spawn_region_size` | `Vector3` | `Vector3(1, 1, 1)` | Size of the box, centered on the node, that `spawn` fills with particles. |
| `surface_anisotropy` | `bool` | `false` | Only used when `surface_mesh` is enabled. Anisotropy is PhysX computing a per-particle ellipsoid from each particle's neighbor distribution instead of treating every particle as a sphere: a particle deep in the fluid stays round, while one... |
| `surface_friction` | `float` | `0.2` | PBD solver only. Friction between the fluid and the surfaces it flows over. Low values let particles keep sliding once the fluid has thinned out to a single layer, so a pool frays into stray droplets creeping across the floor; |
| `surface_mesh` | `bool` |  | `true` is `render_mode` `RENDER_MODE_ISOSURFACE`, `false` `RENDER_MODE_PARTICLES`. Still read from scenes saved with it; no longer saved. |
| `surface_tension` | `float` | `0.006` | Strength of the force that minimizes the fluid's surface area, rounding off droplets and edges. |
| `viscosity` | `float` | `0.01` | Resistance to flow. Higher values make the fluid thicker and slower, like honey. |
| `vorticity` | `float` | `8.0` | Vorticity confinement. Re-injects swirling motion that the solver would otherwise damp out, keeping the fluid lively. |

| Method | What it does |
| --- | --- |
| `clear() -> void` | Removes every particle. |
| `get_live_foam_count() -> int` | Returns the number of diffuse (foam, spray, bubble) particles currently alive. Always `0` unless `foam_enabled` is set. |
| `get_live_particle_count() -> int` | Returns the number of particles currently simulated. |
| `get_mpm_step_msec() -> float` | Returns how long the last MPM solve took on the GPU, in milliseconds (submit plus wait). `0` on the PBD solver. Useful for profiling `mpm_substeps` and the collider count. |
| `get_particle_positions() -> PackedVector3Array` | Returns the world-space position of every live particle, as read back from the GPU after the last physics step. |
| `get_submersion(world_aabb: AABB) -> float` | Returns the fraction (0 to 1) of the given world-space box currently filled with fluid, estimated from the number of particles inside it. |
| `spawn() -> void` | Fills `spawn_region_size`, centered on the node, with a jittered grid of particles spaced `particle_size` apart (up to `particle_count`). Replaces any particles already present. |

| Constant | Value | Meaning |
| --- | --- | --- |
| `SOLVER_AUTO` | 0 | PBD when a CUDA device is available, MPM otherwise. |
| `SOLVER_PBD` | 1 | PhysX 5's position-based fluid. Requires CUDA. Supports foam and the anisotropic surface. |
| `SOLVER_MPM` | 2 | Material-point-method fluid on plain GPU compute, for machines without CUDA. Block-sparse boundless grid; couples through `mpm_colliders` / `mpm_auto_colliders`. |
| `RENDER_MODE_PARTICLES` | 0 | A small sphere per particle. |
| `RENDER_MODE_ISOSURFACE` | 1 | A smooth mesh marched from the particles (see `render_mode`). Draw it with `GeometryInstance3D.material_override` (transparency + refraction for water). |
| `RENDER_MODE_SCREEN_SPACE` | 2 | The particles are splatted, smoothed and shaded on the screen each frame: refraction, absorption by thickness, a fresnel reflection, the sun's highlight, thin fluid fading out. |
| `SCREEN_SPACE_RESOLUTION_FULL` | 0 | Splat and smooth at the frame's resolution. |
| `SCREEN_SPACE_RESOLUTION_HALF` | 1 | Half the resolution each way (the default). |
| `SCREEN_SPACE_RESOLUTION_QUARTER` | 2 | A quarter of the resolution each way. |

### `PhysXGranular3D`

Inherits `PhysXParticleFluid3D`. A GPU granular volume simulated by the PhysX physics backend -- sand, gravel or snow.

Fills `PhysXParticleFluid3D.spawn_region_size` (or streams via `PhysXParticleFluid3D.emitting`) with particles that behave as grains rather than a liquid: they pile up, hold a slope up to `friction`, and get plowed and cratered by bodies moving through them. Everything else -- emission, `PhysXParticleFluid3D.mpm_colliders` / `PhysXParticleFluid3D.mpm_auto_colliders`, the domain, the `MultiMesh` render, the `RID` lifecycle -- is inherited from `PhysXParticleFluid3D`. There is no isosurface; grains are always drawn as the sphere `MultiMesh`, with `GeometryInstance3D.material_override` applied. The **MPM** compute solver is the one that holds a real angle of repose -- PhysX's PBD particle friction cannot pile -- so `PhysXParticleFluid3D.solver` set to `Auto` always resolves to MPM here (which also runs on any GPU, no CUDA needed).

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `density` | `float` | `900.0` | Bulk density of the medium in kg/m³ -- the "weight" of the grains. It scales how hard a body has to work to plough through: light powder snow is around `300`, dry sand around `1500`, wet or packed sand higher. |
| `friction` | `float` | `35.0` | Internal friction angle in degrees -- the steepest slope a pile holds. The continuum discretisation loses a few degrees to free-surface creep, so set this a little above the angle of repose you actually want (dry sand is ~34, gravel ~45). |
| `grain_cohesion` | `float` | `0.0` | `0` is dry sand. Small values pack the grains like wet sand or snow, letting a pile hold a steeper face and a light object rest on top instead of sinking. |
| `hardness` | `float` | `150000.0` | Young's modulus of the grains, in pascals. Softer settles mushier and is more numerically forgiving; stiffer resists deformation but can jitter. The solver already forces extra substeps for granular. |

<!-- physx-reference:end -->
