# PhysX: Water and Boats

## PhysXWaterSurface3D: animated water

A GPU water surface made of two layers summed into one displaced mesh (created for you as a child):

- A **Tessendorf FFT ocean** with a fetch-limited JONSWAP wind spectrum (`wind_speed`, `wind_direction`, `fetch`, `ocean_domain_size`, heights set by `wave_amplitude`).
- A local **ripple layer**: a shallow-water wave equation over `domain_size`, where wave speed follows `depth`. Bodies disturb it, so things that fall in make real ripples.

**Use it for:** pools, ponds, lakes, beaches, open ocean.

### Shape

- Square by default. Set `surface_mesh` to any flat mesh (a disc, a kidney bean, a lake with an island) and its X/Z footprint becomes the water. Waves reflect off the shoreline.
- With `fetch` at 0, the footprint sets the fetch: an enclosed pool gets small ripples, an open square gets a developed sea.
- Keep the node **unrotated and unscaled**.

### Look and waves

| Property | Meaning |
| --- | --- |
| `choppiness` | Sharper crests and flatter troughs |
| `foam_threshold`, `foam_persistence` | Whitecaps form where waves squeeze, then fade into lace |
| `normal_mode` | **Per Pixel** (default, smooth at any mesh density) or **Per Vertex** (soft or faceted, stylized) |
| `sample_height()` | The water height at a point, waves and wakes included |

### Beaches

Turn on `seabed_from_floor` for water over uneven ground. Waves slow over shallows, the shoreline falls wherever the ground rises above the water, and a foam sheet surges up
the beach and slides back out with the backwash (`shore_foam_band`, `shore_undertow`). The sand stays dark and glossy while it dries (`wet_sand_dry_time`).

### Open sea and big worlds

- `render_extent` draws the surface out to the horizon. The FFT ocean tiles seamlessly.
- The ocean is fixed to the world, so it has no edge. Only the ripple square is bounded. **Call `recenter(position)`** when the player moves away (the storm demo uses 10 m) for an endless sea.
- Over a coastline, turn on `open_sea_beyond`.
- Far from the world origin (hundreds of km) floating-point jitter appears, as in any Godot scene.
- A custom water material must sample the ocean textures at world X/Z.

## Boats: four nodes, children of a RigidBody3D

They only apply `RigidBody3D` forces, so they work with **any physics engine**, Jolt included.

| Node | What it does |
| --- | --- |
| **`PhysXBuoyancy3D`** | Floats the body. Sample points on the hull (six from its collision shapes by default) each carry a share of `hull_area` and are pushed up by the water they displace. The body settles at its real draft, pitches and rolls with the waves and rights itself |
| **`PhysXBoat3D`** | Drives it. Thrust from a propeller at `propeller_position` (only in the water), `steering` turns it like an outboard, plus hull drag: low along the keel, high sideways. `hull_drag.z` and `max_thrust` set the top speed |
| **`PhysXWaterWake3D`** | Leaves a wake: a ripple grid that slides with the boat and stays where it was made, plus foam bands off the hull and the propeller. Other floaters ride the wake. `hull_profile` shapes the foam to a pointed bow |
| **`PhysXWaterSpray3D`** | Drives your `GPUParticles3D`: bow emitters with speed, stern emitters with thrust, one-shot slam emitters when the hull drops back on the water. Spray leaves foam where it lands |

Save spray emitters with `emitting` off. The node starts them.

## Related

- Liquid you can pour: [[PhysX Fluids and Granular]].

<!-- physx-reference:start -->

## Full reference

Every property, method, signal and constant of the classes on this page, condensed from the PhysX module's own class reference (press F1 in the editor and search a class name for the complete text). The module and its class reference are by Wild Ox Studios (MIT license). Defaults are shown as the editor shows them.

### `PhysXWaterSurface3D`

Inherits `Node3D`. A real animated water surface: a GPU FFT ocean spectrum layer plus a local ripple layer that bodies can disturb, rendered as a displaced mesh.

Two coupled simulation layers, both real-time GPU compute through the shared main `RenderingDevice` when windowed: a local iWave-style ripple layer (a damped 2D wave equation you can disturb via `submit_sphere`/`submit_impulse`) and a Tessendorf FFT ocean spectrum layer (large-scale wind-driven chop, tuned by `wind_speed`/`wind_direction`/`wave_amplitude`). Rendering also produces optional light-space caustics with a direct `RenderingDevice` graphics pass; it does not create a second `SubViewport`. A child `MeshInstance3D` (a subdivided `PlaneMesh`, sized to `ocean_domain_size`, or the resampled `surface_mesh` footprint) is created automatically and displaced by both layers, summed. Call `sample_height` to query the same combined surface on the CPU -- e.g.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `caustics_enabled` | `bool` | `false` | Enables the light-space caustics draw pass and its render target. When disabled, the extra GPU buffers and draw are skipped. See `get_caustics_texture`. |
| `caustics_reference_depth` | `float` | `2.5` | Approximate distance the refracted light travels below the surface before it is mapped into the caustics texture. Larger values spread the pattern farther sideways for oblique light. |
| `caustics_sun_direction` | `Vector3` | `Vector3(-0.35, -1, -0.25)` | World-space direction that light travels from the source toward the water. It need not be normalized. |
| `choppiness` | `float` | `1.0` | Tessendorf horizontal displacement of the ocean layer: pulls the surface toward the wave crests so they sharpen and the troughs flatten, the way real wind waves look. `0` is a pure height field; |
| `cull_margin` | `float` | `0.0` | Extra room (m) added around the surface before it is culled. The surface's bounds already allow for 4 times `wave_amplitude`, or 2 m if that is larger. |
| `damping` | `float` | `0.08` | Damping (ALPHA) on the local ripple layer's wave equation -- higher settles disturbances faster. |
| `depth` | `float` | `3.0` | Still-water depth in meters used everywhere unless `seabed_from_floor` measures it per cell (then it only applies where no floor is found below the water). |
| `domain_size` | `Vector2` | `Vector2(20, 20)` | World-space extent (X, Z) of the local ripple layer -- independent of `ocean_domain_size`, see `ocean_grid_resolution`'s own note on why. Ignored when `surface_mesh` is set: the ripple grid is then fitted to the footprint's bounds. |
| `fetch` | `float` | `0.0` | How far the wind has blown over open water, in meters. The ocean layer is a fetch-limited JONSWAP spectrum, so fetch sets how tall and how long the wind waves get at a given `wind_speed`: a few meters give tiny, short ripples, kilometers... |
| `foam_enabled` | `bool` | `true` | Whether whitecap foam forms at all. Turn it off for water that should never show foam, like a pool or a sheltered pond; turning it off also clears any foam already there. |
| `foam_persistence` | `float` | `2.5` | Time constant in seconds over which whitecap foam fades once its wave has passed. The foam is kept in a texture that moves with the water rather than the wave shape, so a longer persistence leaves longer streaks behind the crests. |
| `foam_threshold` | `float` | `0.7` | How squeezed the surface must be before whitecap foam forms: foam is injected where the choppy displacement's area Jacobian drops below this (`1` = unsqueezed, `0` = folding over). Lower gives fewer whitecaps, needing steeper waves; |
| `grid_resolution` | `int` | `96` | Cell count per side of the local ripple layer's grid. Not required to be a power of two, unlike `ocean_grid_resolution`. |
| `normal_mode` | `PhysXWaterSurface3D.NormalMode` | `0` | How the surface's normals and whitecap foam are computed, set on the material through its `per_pixel_normals` uniform. `NORMAL_MODE_PER_PIXEL` uses the exact slopes and displacement derivatives the ocean FFT also produces... |
| `ocean_domain_size` | `Vector2` | `Vector2(40, 40)` | World-space extent (X, Z) of the FFT ocean layer -- also the size of the rendered `PlaneMesh`. |
| `ocean_grid_resolution` | `int` | `64` | Cell count per side of the FFT ocean layer's grid. Rounded up to the nearest power of two if set otherwise -- the Stockham FFT passes require it. |
| `open_sea_beyond` | `bool` | `false` | With a `render_extent` past the simulated square: if `true`, the sea out there is open, deep water (full waves, never dry) instead of the square's edge carried outward. |
| `render_extent` | `float` | `0.0` | Side length in meters of the rendered surface, centered on the simulation, for open water that runs to the horizon. Past the simulated square the FFT ocean tiles seamlessly (it's periodic), the ripples settle to still water, and the... |
| `ripple_amplitude` | `float` | `1.0` | Multiplier on the ripple displacement driven by submitted floating-body proxies and impulses. Set lower for small splashes and wakes in a pool; this does not scale the FFT ocean waves. |
| `ripple_rest_threshold` | `float` | `0.0` | Lets the ripple layer rest. Above `0`, once the ripple height stayed within this many meters of `water_level` everywhere for a few steps, with no sphere (strength not zero) or impulse submitted, the ripple solve, its blit and its readback... |
| `seabed_collision_mask` | `int` | `1` | Physics layers `seabed_from_floor`'s rays hit. Only static bodies count; a rigid or character body in the way is skipped. |
| `seabed_from_floor` | `bool` | `false` | When on, the still-water depth of each ripple cell is measured on the first physics tick by a ray straight down onto the static bodies in `seabed_collision_mask`, starting 100 m above the water. |
| `shallow_fade_depth` | `float` | `1.0` | Water shallower than this many meters fades the ocean chop out, down to none at the waterline, so the surface meets a beach calmly instead of the chop cutting through the sand. |
| `shore_foam_band` | `float` | `0.5` | Shore foam: where the still water is shallower than this many meters, each arriving wave crest leaves a thin, lacy foam sheet at the waterline that moves with the water (see `shore_undertow`), carries on up the swash onto the sand thinning... |
| `shore_undertow` | `float` | `0.3` | Steady seaward drift (m/s) of the shore foam. The foam moves with the water along the seabed slope at the shallow-water particle velocity -- pushed up the beach under each arriving crest, drawn back between crests (with the local wave... |
| `step_mode` | `PhysXWaterSurface3D.StepMode` | `0` | When the surface advances. `STEP_MODE_PER_TICK` runs the whole GPU step every physics tick. `STEP_MODE_PER_FRAME` records each physics tick (its delta and the spheres / impulses submitted so far) and runs them in ONE step per rendered... |
| `surface_mesh` | `Mesh` |  | Optional water outline: any flat `Mesh` (node-local) whose up-facing triangles' X/Z footprint is the water -- e.g. a disc baked from a `CSGCylinder3D`, or a shape modeled elsewhere. Its own vertices are not displaced directly; |
| `swash_drain_speed` | `float` | `0.12` | How fast (m/s, vertical) the swash slides back down the sand after a wave has run up. On a 1:14 beach the default 0.12 is a backwash of about 1.7 m/s along the sand. |
| `swash_run_up` | `float` | `0.3` | Swash: the bigger arriving waves (the crests well above the usual ones, so it comes in sets) run up past the still-water line onto the dry sand as a thin film, at most this high (m above still water, not distance along the sand), in... |
| `water_level` | `float` | `0.0` | Mean world-space Y of the surface -- place the node here rather than relying on its own transform, since the rendered mesh and both simulation layers are displaced relative to this baseline. |
| `water_material` | `ShaderMaterial` |  | The material driving the surface mesh's displacement/shading. A default is created automatically if left unset -- assign your own only if you need to customize the look; |
| `wave_amplitude` | `float` | `1.0` | Linear height multiplier for the FFT ocean waves. At `1.0` they have physical heights for the JONSWAP spectrum at `wind_speed` and `fetch` (in meters); below 1 reduces them proportionally, 0 removes the FFT ocean waves. |
| `wet_sand_dry_time` | `float` | `12.0` | Time constant (s) for sand uncovered by the swash to dry: the wet darkening fades to about a third over this long. See `swash_run_up`. |
| `wind_direction` | `Vector2` | `Vector2(1, 0)` | Direction (X, Z) the wind blows toward; the FFT ocean waves are aligned with it and travel downwind. Need not be normalized. |
| `wind_speed` | `float` | `8.0` | Wind speed in m/s driving the FFT ocean layer's spectrum -- higher produces longer, larger waves, up to what `fetch` allows. |

| Method | What it does |
| --- | --- |
| `clear_sphere(owner: int) -> void` | Removes a previously-submitted sphere proxy (see `submit_sphere`) by its owner id. Call this when a floating body leaves the water or is freed; |
| `get_caustics_half_extent() -> float` | Half-width of the square light-space projection in world units, used to map receiver positions to `get_caustics_texture` UV coordinates. |
| `get_caustics_light_right() -> Vector3` | Light-space horizontal projection axis used to sample `get_caustics_texture`. |
| `get_caustics_light_up() -> Vector3` | Light-space vertical projection axis used to sample `get_caustics_texture`. |
| `get_caustics_origin() -> Vector3` | World-space center of the light-space caustics projection. |
| `get_caustics_texture() -> Texture2D` | The zero-copy caustics light-pattern texture. Project a receiving surface's world position onto `get_caustics_light_right` and `get_caustics_light_up`, relative to `get_caustics_origin`, and map the result through... |
| `get_caustics_tile_size() -> Vector2` | The caustics repeat with the ocean waves, every `ocean_domain_size`. A receiver can fold its world XZ into the tile around `get_caustics_origin` (`p -= tile * round((p - origin) / tile)`) before projecting, so caustics reach the whole... |
| `get_effective_fetch() -> float` | The fetch (meters of open water the wind blows over) the wave spectrum actually uses: `fetch` when it's above 0, otherwise the automatic value -- the longest side of the `surface_mesh` footprint for enclosed water, or 100 km (a fully... |
| `is_ripple_resting() -> bool` | `true` while the ripple layer is resting: `ripple_rest_threshold` is set, it stayed flat for a few readbacks and nothing has disturbed it since, so its solve is skipped (see `ripple_rest_threshold`). |
| `is_wet(world_pos: Vector3) -> bool` | Whether there is water at `world_pos`'s XZ, at the ripple grid's resolution: inside the `surface_mesh` footprint, and not over dry seabed (`seabed_from_floor`). |
| `recenter(world_position: Vector3) -> void` | Moves the simulated ripple square to `world_position`'s XZ (the node's height is kept), for a sea that follows the camera or the player. |
| `remeasure_seabed() -> void` | Measures the floor again for `seabed_from_floor`, when it changed at runtime: a dug channel, a raised sandbar, a wall that came down. The ripples, foam and swash carry on, and the waves, the shoreline and `is_wet` follow the new floor. |
| `sample_height(world_pos: Vector3) -> float` | The combined surface height (ripple + ocean layers, plus `water_level`) at `world_pos`'s XZ, bilinearly sampled from the last readback (refreshed every physics tick, a few frames behind the GPU simulation -- fine for buoyancy, not meant... |
| `sample_height_excluding_wake(world_pos: Vector3, wake: Object) -> float` | The same as `sample_height`, but leaving out one `PhysXWaterWake3D`'s contribution (pass `null` to leave out nothing). A boat that does its own buoyancy in a script should pass its own wake: otherwise it reads the dip and bow wave its hull... |
| `sample_vertical_speed(world_pos: Vector3) -> float` | How fast the surface above `world_pos`'s XZ is rising, in meters per second (negative while it falls): the ripple and ocean layers' change between the last two readbacks, so it is as far behind the GPU simulation as `sample_height`. |
| `set_sea_state(wind_speed: float, wind_direction: Vector2, wave_amplitude: float, fetch: float) -> void` | Sets `wind_speed`, `wind_direction`, `wave_amplitude` and `fetch` at once. Once the surface is running, a change to any of them regenerates the wave spectrum in place: every wave keeps its phase and just grows, calms or turns, and the... |
| `submit_impulse(world_pos: Vector3, radius: float, strength: float) -> void` | A one-shot local disturbance (a splash) at `world_pos`'s XZ -- consumed by the next simulation step, then cleared automatically. Call it once per event (e.g. on impact), not every tick. |
| `submit_sphere(owner: int, world_pos: Vector3, radius: float, strength: float = 1.0) -> void` | A persistent body proxy that pushes the ripple layer's surface down near `world_pos`'s XZ, proportional to `radius` and `strength`. Call once per physics tick while a body is in the water (e.g. |

| Constant | Value | Meaning |
| --- | --- | --- |
| `NORMAL_MODE_PER_PIXEL` | 0 | Normals and foam per pixel from the ocean FFT's exact derivatives. |
| `NORMAL_MODE_PER_VERTEX` | 1 | Normals and foam per vertex from finite differences of the displaced mesh. |
| `STEP_MODE_PER_TICK` | 0 | The surface steps every physics tick. |
| `STEP_MODE_PER_FRAME` | 1 | The surface steps once per rendered frame for all of that frame's physics ticks. |

### `PhysXBuoyancy3D`

Inherits `Node3D`. Floats its parent `RigidBody3D` on a `PhysXWaterSurface3D`.

Add as a child of a `RigidBody3D` and set `water_surface_path`. Sample points on the hull each carry a share of the hull's footprint (`hull_area`): the water pushes each one up by the weight of the water it displaces (density x gravity x area x depth, up to `hull_height`), so the body settles at its real draft for its mass, pitches and rolls with the waves, and rights itself from the spread of the points. Submerged points drag against the water, and the body disturbs the water's ripple layer, more as it moves. With no `sample_points`, `hull_area` or `hull_height` set, they come from the bounds of the body's `CollisionShape3D` children: six points on the bottom (three along the longer side, two across), three quarters of the bounding footprint, and its height. It only applies `RigidBody3D` forces, so it works with whichever physics engine is selected, not just PhysX.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `angular_drag` | `float` | `40.0` | Damping on the body's rotation (N·m per rad/s), scaled by how much of the hull is in the water. |
| `disturb_water` | `bool` | `true` | Push the water's ripple layer where the body floats, more as it moves. |
| `hull_area` | `float` | `0.0` | The hull's footprint on the water (m²), shared between the sample points. With the body's mass it sets the draft: a body floats when `water_density * hull_area * depth` equals its mass. |
| `hull_height` | `float` | `0.0` | How deep (m) the hull can sink before the push stops growing -- the depth at which it is fully under. `0` uses the collision shapes' bounding height. |
| `linear_drag` | `float` | `60.0` | Drag on each submerged point against its velocity (N per m/s per m² of footprint, scaled by how deep it is). Keeps the body from bobbing forever and settles drifting. A `PhysXBoat3D` adds its own directional hull drag on top. |
| `ripple_radius` | `float` | `0.0` | Radius (m) of the body's disturbance in the ripple layer. `0` uses half the collision shapes' footprint size. |
| `ripple_reference_speed` | `float` | `5.0` | Speed (m/s) at which the body's disturbance reaches full strength. |
| `ripple_rest_strength` | `float` | `0.15` | Disturbance strength when the body is still (`0..1`) -- a small, steady dimple; it ramps up to full strength at `ripple_reference_speed`. |
| `sample_points` | `PackedVector3Array` | `PackedVector3Array()` | Points on the hull, in the body's space, where the water pushes. Empty generates six on the bottom of the collision shapes' bounds. More points follow the waves more closely; |
| `water_density` | `float` | `1000.0` | Density of the water (kg/m³). `1000` for fresh water, about `1025` for sea water. |
| `water_surface_path` | `NodePath` | `NodePath("")` | The `PhysXWaterSurface3D` to float on. |

| Method | What it does |
| --- | --- |
| `get_effective_sample_points() -> PackedVector3Array` | The sample points in use, in the body's space: `sample_points`, or the generated ones. |
| `get_point_depths() -> PackedFloat32Array` | Each sample point's depth below the water surface this physics tick (m); `0` or less is above it, `-INF` where there is no water. |
| `get_submerged_fraction() -> float` | How much of the hull's buoyancy is in use this physics tick: `0` out of the water, `1` fully under. |
| `get_water_height(world_pos: Vector3) -> float` | The water surface height at `world_pos` (see `PhysXWaterSurface3D.sample_height`); `-INF` where there is no water. |

### `PhysXBoat3D`

Inherits `Node3D`. Drives its parent `RigidBody3D` as a powered boat.

Add as a child of a `RigidBody3D` that also has a `PhysXBuoyancy3D` to float it, and drive it with `throttle` and `steering`. Forward is `+Z`, as for `VehicleBody3D`. These are the forces the boat makes itself, on top of the buoyancy: - **Propeller** at `propeller_position`: `throttle` pushes from there, only while it is in the water (a wave lifting the stern clear cuts the thrust); `steering` turns it, like an outboard motor or stern drive; reverse is weaker (`reverse_thrust_ratio`). Pushing from below and behind the center of mass lifts the bow under power. - **Leg**: the water flowing across the propeller's leg -- the boat moving past it, plus the propeller's wash at `propeller_wash_speed` -- pushes it sideways (`rudder_strength`). It steers with flow, so the boat turns well under power and little while drifting, holds the stern from sliding out, and points the boat along its course.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `angular_damping` | `Vector3` | `Vector3(300, 500, 150)` | Rotational damping (N·m per rad/s) in the boat's frame: `x` pitch, `y` yaw, `z` roll. |
| `hull_drag` | `Vector3` | `Vector3(250, 400, 18)` | Quadratic hull drag (N per (m/s)²) in the boat's frame: `x` sideways, `y` vertical, `z` along the keel. Keep `z` low and `x` high for a hull that carves turns instead of skidding; |
| `hull_linear_drag` | `Vector3` | `Vector3(60, 200, 8)` | Linear hull drag (N per m/s), same axes as `hull_drag` -- settles slow drifting, where quadratic drag fades away. |
| `max_steer_angle` | `float` | `0.5235988` | How far the propeller turns at full `steering`. |
| `max_thrust` | `float` | `900.0` | Propeller thrust (N) at full throttle ahead. Roughly 150-200 N per horsepower for a small outboard. |
| `propeller_position` | `Vector3` | `Vector3(0, -0.2, -2.2)` | Where the propeller is, in the body's space: at the stern, below the waterline. Thrust only applies while this point is under the water. |
| `propeller_wash_speed` | `float` | `4.0` | Speed (m/s) of the propeller's wash over its leg at full throttle -- what lets the boat steer under power even at a standstill. |
| `reverse_thrust_ratio` | `float` | `0.4` | Thrust astern as a fraction of `max_thrust`. |
| `rudder_strength` | `float` | `15.0` | Side force from water flowing across the propeller's leg (N per (m/s)²). Higher turns more sharply and holds the boat on course more firmly. |
| `steering` | `float` | `0.0` | `-1..1`: positive turns left (as `VehicleBody3D.steering`), turning the propeller up to `max_steer_angle`. |
| `throttle` | `float` | `0.0` | `-1..1`: full astern to full ahead. |

| Method | What it does |
| --- | --- |
| `get_applied_thrust() -> float` | The propeller's thrust this physics tick (N, negative astern); `0` while the propeller is out of the water. |
| `get_forward_speed() -> float` | Speed along the keel (m/s); negative going astern. |

### `PhysXWaterWake3D`

Inherits `Node3D`. The wake and foam a `RigidBody3D` leaves on a `PhysXWaterSurface3D` as it moves.

Add as a child of a `RigidBody3D` -- a boat, usually alongside a `PhysXBuoyancy3D` and a `PhysXBoat3D`. It runs a small ripple simulation on the GPU, centered a little behind the body, that the hull pushes down as it moves: a row of dips along its keel, deeper with speed. The grid is fixed to the water, not the body: as it slides along with the body, the waves and foam stay where they were made and fade out behind, and waves reaching the grid's edge are absorbed rather than reflected back. A boat at speed draws a Kelvin wake. The wake is drawn by the water surface's material and included in `PhysXWaterSurface3D.sample_height`, so other floating bodies ride it -- everywhere there is water, past the surface's simulated square and over its shore ripple grid alike. The body's own `PhysXBuoyancy3D` doesn't float on its own wake. A surface draws up to four wakes.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `border_damping` | `float` | `8.0` | Damping per second at the grid's edge, easing in across the outer tenth of it: waves running into the border are absorbed instead of reflecting back at the body. |
| `bow_foam` | `float` | `8.0` | Hull foam churned in per second at the bow, along the hull's sides, at `reference_speed`; it tapers off toward the stern and scales with speed. |
| `cells` | `int` | `192` | Grid cells per side. With `size` this sets the cell size: keep it around 0.25 m for crisp foam and short wake waves. The cost grows with the square of it; the GPU step is cheap, but the readback for `sample_height` grows the same way. |
| `damping` | `float` | `0.25` | How quickly the wake's waves die out, per second. |
| `foam_persistence` | `float` | `4.0` | Seconds the foam takes to fade to about a third. |
| `foam_slope` | `float` | `0.08` | The wake wave slope past which waves break into hull foam. |
| `foam_slope_gain` | `float` | `4.0` | Foam per second per unit of slope past `foam_slope`. |
| `foam_spread` | `float` | `1.0` | How fast (m/s) the hull foam is pushed out sideways from the hull's line at full speed -- strongest near the hull, fading out over about three beams -- so it opens into two bands behind the boat. |
| `hull_beam` | `float` | `0.0` | The hull's width (m). `0` takes it from the sibling `PhysXBuoyancy3D`'s sample points. |
| `hull_length` | `float` | `0.0` | The hull's length (m) along its `+Z`. `0` takes it from the sibling `PhysXBuoyancy3D`'s sample points. |
| `hull_offset` | `float` | `0.0` | Where the hull's center sits along the body's `+Z` (m), for a hull not centered on the body. Used only with a `hull_length`; the sibling `PhysXBuoyancy3D`'s sample points already say where the hull is. |
| `hull_profile` | `PackedFloat32Array` | `PackedFloat32Array()` | The hull's shape seen from above: 8 half-beam fractions (0 to 1, of `hull_beam`'s half) from bow to stern. The hull foam and the keel's dip follow it, so a pointed bow doesn't churn foam where there's no hull. |
| `propeller_foam` | `float` | `1.0` | Propeller foam churned in per second at full thrust, behind a sibling `PhysXBoat3D`'s propeller or `propeller_position`. `0` turns it off. |
| `propeller_position` | `Vector3` | `Vector3(0, 0, 0)` | Where the propeller of `propeller_thrust` is, local to the body. The foam starts just behind it. |
| `propeller_thrust` | `float` | `0.0` | A propeller's thrust from a script, `0` to `1`, for a body without a sibling `PhysXBoat3D`. With one, the stronger of the two is used. |
| `reference_speed` | `float` | `6.0` | The speed (m/s) at which the hull dips to `wake_depth` and churns `bow_foam`; faster goes up to 1.5 times that. |
| `rest_depth` | `float` | `0.02` | How far (m) the hull pushes the water down at rest. |
| `shore_grid_fade` | `float` | `0.0` | How much the wake fades out over the water surface's simulated shore square: `0` draws it everywhere (open water, an ocean), `1` leaves that square to the body's `PhysXBuoyancy3D` ripples (a lake, where the interactive ripples are worth... |
| `size` | `float` | `48.0` | The grid's side length (m). Going straight, most of it trails behind the body; it has to cover all of a wake to keep it, so a body turning tight circles needs one that holds the circle. Changing it rebuilds the grid. |
| `source_count` | `int` | `5` | How many dips the hull is pushed down as, spread along its keel from bow to stern. |
| `wake_depth` | `float` | `0.18` | How far (m) the hull pushes the water down at the bow at `reference_speed`; shallower toward the stern. |
| `water_surface_path` | `NodePath` | `NodePath("")` | The `PhysXWaterSurface3D` to draw on. Empty uses the sibling `PhysXBuoyancy3D`'s. |
| `wave_speed` | `float` | `2.2` | How fast (m/s) the wake's waves travel. With the body's speed it sets the wake's angle: slower waves give a narrower V. |

| Method | What it does |
| --- | --- |
| `add_foam(world_position: Vector3, radius: float, amount_per_second: float, drift: bool = true) -> void` | Churns foam into the wake's water around `world_position` on the next physics step: `amount_per_second` at the center (1 is fully white), fading out over `radius` meters. |
| `get_grid_origin() -> Vector2` | The world XZ of the grid's corner, as last stepped. The grid spans `size` meters from there along +X and +Z. |
| `get_height_texture() -> Texture2DRD` | The wake's texture, as the water material draws it: red the height (m), green the hull foam, blue the propeller foam (0 to 1). |
| `sample_height(world_pos: Vector3) -> float` | The wake's height (m) at `world_pos`'s XZ, from the last readback (a few frames behind the simulation); `0` outside the grid. The water surface adds it into its own `PhysXWaterSurface3D.sample_height`. |

### `PhysXWaterSpray3D`

Inherits `Node3D`. Drives `GPUParticles3D` spray from a hull moving through a `PhysXWaterSurface3D`.

Add as a child of a `RigidBody3D` (a boat), and point its emitter lists at ordinary `GPUParticles3D` nodes: their look -- the droplet mesh, material, size, colour, gravity -- is authored in the editor as usual. This node only drives them from the body's motion, every physics tick: - `bow_emitters` spray while the hull moves through the water: their rate and launch speed rise with forward speed (from `start_speed` to `reference_speed`), and none where that part of the hull is out of the water (`submerge_depth`). - `stern_emitters` spray with a sibling `PhysXBoat3D`'s propeller thrust, or `propeller_thrust`. - `slam_emitters` fire once (they should be `GPUParticles3D.one_shot`) when the hull drops back onto the water faster than `slam_speed`, scaled with the impact, and emit `slammed`.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `bow_emitters` | `NodePath[]` | `[]` | `GPUParticles3D` nodes that spray with forward speed while their part of the hull is in the water. |
| `collision_fit_radius` | `float` | `3.0` | How far (m) either side of the hull the water is sampled to fit the collision plane to the waves. |
| `collision_margin` | `float` | `0.08` | How far (m) above the collision plane emitters are held with `water_collision` on. A particle born touching a collider loses its speed off the surface at once, so the spray starts clear of it. |
| `collision_size` | `float` | `12.0` | The side length (m) of the water collider around the hull. |
| `collision_smoothing` | `float` | `0.1` | Seconds over which the collision plane eases to the water's fitted height and slope. The collider is fitted each physics tick and moved every frame between the last two fits. |
| `propeller_thrust` | `float` | `0.0` | A propeller's thrust from a script, `0` to `1`, for a body without a sibling `PhysXBoat3D`. With one, the stronger of the two is used. |
| `reference_speed` | `float` | `6.0` | The forward speed (m/s) at which bow spray reaches its full rate and launch speed. |
| `slam_cooldown` | `float` | `0.3` | Seconds before a slam emitter can fire again. |
| `slam_emitters` | `NodePath[]` | `[]` | One-shot `GPUParticles3D` nodes restarted when the hull drops back onto the water. |
| `slam_full_speed` | `float` | `4.0` | The closing speed (m/s) at which a slam fires at full strength. |
| `slam_speed` | `float` | `1.5` | How fast (m/s) the hull has to close on the water as it drops back in for a slam to fire. |
| `slow_velocity_scale` | `float` | `0.4` | The share of an emitter's launch speed used at low speed (or low thrust, for stern emitters), rising to all of it at `reference_speed`. |
| `spray_foam` | `float` | `0.6` | How white (0 to 1) each speck of foam the landing spray leaves starts. `0` turns the spray's foam off. |
| `spray_foam_density` | `float` | `0.3` | The chance, per launch spot per physics tick at full spray, of a speck of foam: lower for sparser, stirred-looking water. |
| `spray_foam_offset` | `float` | `0.4` | How much further out (m) than the spray lands the foam is placed. |
| `start_speed` | `float` | `1.5` | The forward speed (m/s) below which there is no bow spray. |
| `stern_emitters` | `NodePath[]` | `[]` | `GPUParticles3D` nodes that spray with a sibling `PhysXBoat3D`'s propeller thrust, or `propeller_thrust`. |
| `submerge_depth` | `float` | `0.25` | How far (m) above the water an emitter's place on the hull can rise before it stops spraying, easing out over that height. |
| `water_collision` | `bool` | `false` | If `true`, a `GPUParticlesCollisionBox3D` follows the hull with its top on the water, for emitters whose process material collides to land on. |
| `water_surface_path` | `NodePath` | `NodePath("")` | The `PhysXWaterSurface3D` the spray comes off. Empty uses the sibling `PhysXBuoyancy3D`'s. |

| Signal | When it fires |
| --- | --- |
| `slammed(position: Vector3, speed: float)` | Emitted when the hull drops back onto the water hard enough to fire the slam emitters: where, on the water, and how fast (m/s) it closed on it -- for a splash sound, a camera shake. |

<!-- physx-reference:end -->
