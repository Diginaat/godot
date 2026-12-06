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
