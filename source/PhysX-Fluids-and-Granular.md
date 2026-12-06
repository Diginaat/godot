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
