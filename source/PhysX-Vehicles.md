# PhysX: Vehicles

Vehicle nodes backed by PhysX's vehicle system (`PxVehicle2`). The stock `VehicleBody3D` and `VehicleWheel3D` also work on this backend and
stay the right choice if your project might switch engines. Use these nodes for what the stock model cannot do: an **engine torque response,
Ackermann steering, a slip-based tire curve** (grip peaks at small slip and falls when sliding), and **per-wheel drive**.

## Set one up

- Add a vehicle node, give it a `CollisionShape3D` child with a `BoxShape3D` for the chassis, and add `PhysXVehicleWheel3D` children.
- A vehicle faces its local **+Z** (like `VehicleBody3D`), with +X on its left. `get_forward()` and `get_forward_speed()` use that axis.
- A wheel's `position` is where it rests under load. A mesh parented under the wheel follows the live suspension, steering and roll with no code.
- Wheels carry suspension (`suspension_stiffness`, `_damping`, `_travel`) and tire (`tire_rest_grip`, `tire_slide_grip`, stiffnesses) settings.

## The three nodes

| Node | Wheels | Drive it with |
| --- | --- | --- |
| **`PhysXVehicle3D`** | 4 (exactly 2 with `use_as_steering`) | `throttle`, `brake` (0 to 1), `steer` (-1 to 1), `reverse` |
| **`PhysXMotorcycle3D`** | 2: front steering, rear traction | The same. **Balance is your script's job** |
| **`PhysXTank3D`** | 2 to 16, skid-steer. Wheels join the left or right track by the sign of their local X | `left_ratio` and `right_ratio` (-1 to 1). Opposite signs pivot in place |

### Car options

- Front and rear **anti-roll bars**, `ackermann_strength`, a custom `center_of_mass`.
- **`drivetrain`:**
  - **Direct** (default): throttle is wheel torque, up to `max_engine_torque`.
  - **Engine:** a real engine (`engine_peak_torque`, `engine_max_rpm`, `engine_idle_rpm`, optional `engine_torque_curve`) through a clutch and gearbox
    (`gear_ratios`, `reverse_gear_ratio`, `final_drive_ratio`, `gear_switch_time`). With `automatic_transmission` on, an autobox shifts for you. Otherwise set `gear`.
    `clutch` goes from 0 (engaged) to 1 (pressed). `differential` is **Open** or **Limited Slip**.
  - Read the state with `get_current_gear()`, `get_target_gear()` and `get_engine_rpm()`.
- **`tire_force_point`** (0 to 1): where the tires push on the chassis. At 0 the body barely pitches. At 1 (like `VehicleBody3D`) braking dives the nose, hard
  acceleration squats the rear, and a high center of mass can roll over in a turn.
- **Handbrake** on the rear wheels. **`tire_grip`** scales every tire's grip live, for ice or mud.

### Motorcycle

PhysX has no balance mechanism. Read `get_roll_angle()` and `get_angular_velocity()` each tick and correct with `apply_torque_impulse()`, like a rider would.
The default engine is a sport bike: 110 N·m to 12,000 RPM, six close gears, about 115 km/h in first. A bike with no rider needs more `tire_friction` on the rear.

## Playing well with the rest of the world

- Vehicles look like bodies to ray casts, shape queries and `CharacterBody3D` motion, and report the vehicle node as the collider. A character can stand on a moving car roof.
- Use `apply_force()`, `apply_impulse()`, `apply_torque()`, `set_linear_velocity()` and `teleport(transform)` as with a `RigidBody3D`.
- `add_collision_exception_with()` stops a vehicle from colliding with a body or another vehicle.
- Vehicles sleep when parked (`can_sleep`) and **only simulate in a running game**, never in the editor.
- `collision_mask` applies to the chassis and the wheels. A wheel only rests on shapes in its mask and never on an `Area3D`.
- `Area3D` does not detect vehicles yet.

## Tips

- Defaults come from PhysX's own samples, which make a quick car. Tame it with `engine_peak_torque` and the gear ratios.
- A car on ice? Lower `tire_grip`. Add water with [[PhysX Water and Boats]].

<!-- physx-reference:start -->

## Full reference

Every property, method, signal and constant of the classes on this page, condensed from the PhysX module's own class reference (press F1 in the editor and search a class name for the complete text). The module and its class reference are by Wild Ox Studios (MIT license). Defaults are shown as the editor shows them.

### `PhysXVehicle3D`

Inherits `Node3D`. A PhysX-specific 4-wheel vehicle, powered by PxVehicle2 -- an alternative to the stock, backend-agnostic `VehicleBody3D`, not a replacement for it.

`VehicleBody3D`/`VehicleWheel3D` work on this module already (no PhysX-specific code needed) and stay the right choice for a project that wants to swap physics backends freely. `PhysXVehicle3D` exists for real PxVehicle2 capability that backend-agnostic model structurally can't offer: a real engine torque response, Ackermann steering correction (inner/outer front wheels turn by different angles in a turn), and a real slip-based tire friction curve (grip peaks at a small amount of wheel slip and falls off once the tire is fully sliding/locked, instead of one flat friction number). Node structure mirrors `VehicleBody3D`/`VehicleWheel3D` on purpose: add a `CollisionShape3D` child with a `BoxShape3D` for the chassis, and exactly 4 `PhysXVehicleWheel3D` children for the wheels -- exactly 2 of them need `PhysXVehicleWheel3D.use_as_steering` enabled (the front axle).

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `ackermann_strength` | `float` | `1.0` | How much Ackermann steering correction to apply to the front (steering) axle, from `0` (both front wheels always turn by the same angle, like `VehicleWheel3D`) to `1` (full correction: the inside wheel of a turn steers more sharply than... |
| `autobox_down_ratio` | `float` | `0.5` | The automatic gearbox shifts down when the engine falls below this fraction of `engine_max_rpm`. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `autobox_latency` | `float` | `2.0` | The least time, in seconds, between two shifts the automatic gearbox makes. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `autobox_up_ratio` | `float` | `0.65` | The automatic gearbox shifts up when the engine passes this fraction of `engine_max_rpm`. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `automatic_transmission` | `bool` | `true` | A control, read every physics tick. If `true`, the automatic gearbox picks the forward gears. While `clutch` is pressed past halfway it holds its gear, so revving against the clutch for a launch doesn't shift up standing still. |
| `brake` | `float` | `0.0` | Brake pedal input, `0` to `1`. Scales up to `max_brake_torque` of braking torque at each wheel. Set every physics tick from script; does not persist on its own the way a real pedal would. |
| `can_sleep` | `bool` | `true` | Whether the vehicle is allowed to sleep after remaining below the PhysX space's configured sleep thresholds. The global `physics/physx_3d/simulation/allow_sleep` project setting can disable sleeping for all PhysX bodies. |
| `center_of_mass` | `Vector3` | `Vector3(0, 0, 0)` | The vehicle center of mass in the vehicle's local coordinates when `center_of_mass_mode` is `Custom`. Lowering the Y coordinate can make the vehicle more resistant to rollover. |
| `center_of_mass_mode` | `PhysXVehicle3D.CenterOfMassMode` | `0` | Whether to derive the center of mass from the chassis `CollisionShape3D` position (`Auto`) or use `center_of_mass` directly (`Custom`). |
| `clutch` | `float` | `0.0` | A control, read every physics tick: 0 engaged, 1 fully pressed (the engine turns freely of the wheels). Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `clutch_assist` | `bool` | `true` | A control, read every physics tick. If `true`, a manual gearbox changes gear as soon as `gear` (or `reverse`) asks, disconnecting the engine for the shift by itself. |
| `clutch_strength` | `float` | `10.0` | How strongly the engaged clutch couples the engine to the wheels. A weak clutch slips longer before the engine and wheels match speed. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `collision_layer` | `int` | `1` | Same meaning as `CollisionObject3D.collision_layer`. Applies to the chassis only -- the wheels do not have their own collision shapes (their ground contact is handled entirely by the suspension, not by a physical wheel shape touching the... |
| `collision_mask` | `int` | `1` | Same meaning as `CollisionObject3D.collision_mask`. Applies to the chassis (see `collision_layer`) and to the wheels' ground raycasts: like a `RayCast3D`, a wheel only rests on a shape whose collision layer is in this mask, and never on an... |
| `differential` | `PhysXVehicle3D.Differential` | `0` | How the engine's torque is shared between the wheels with `PhysXVehicleWheel3D.use_as_traction`. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `drivetrain` | `PhysXVehicle3D.Drivetrain` | `0` | How `throttle` reaches the wheels. `DRIVETRAIN_DIRECT` is wheel torque up to `max_engine_torque`. `DRIVETRAIN_ENGINE` is PhysX's engine drive: an engine, clutch, gearbox and differential, set up with the engine, gearbox and differential... |
| `engine_damping_full_throttle` | `float` | `0.15` | How quickly the engine slows on its own at full throttle. The damping eases between this and the zero-throttle rates as the throttle moves. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_damping_zero_throttle_clutch_disengaged` | `float` | `0.35` | How quickly the engine slows on its own with no throttle and the clutch pressed. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_damping_zero_throttle_clutch_engaged` | `float` | `2.0` | How quickly the engine slows on its own with no throttle and the clutch engaged (engine braking). Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_idle_rpm` | `float` | `0.0` | The engine's idle speed, in revolutions per minute. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_max_rpm` | `float` | `6000.0` | The engine's top speed, in revolutions per minute: it can't rev past it. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_moment_of_inertia` | `float` | `1.0` | The engine's rotational inertia. Lower revs up and down faster. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_peak_torque` | `float` | `500.0` | The engine's torque at the top of `engine_torque_curve`, in newton-meters, before the gearing multiplies it. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_torque_curve` | `Curve` |  | The engine's torque (as a fraction of `engine_peak_torque`) against its speed (as a fraction of `engine_max_rpm`): the curve's domain is mapped to 0..1 of the engine speed. PhysX takes 8 points; |
| `final_drive_ratio` | `float` | `4.0` | The ratio applied after every gear, between the gearbox and the wheels. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `front_anti_roll_stiffness` | `float` | `0.0` | Anti-roll bar stiffness connecting the front-left and front-right wheels. A positive value is a real anti-roll bar: it resists the difference in suspension compression between the two wheels, reducing body roll during cornering. |
| `gear` | `int` | `1` | A control, read every physics tick when `automatic_transmission` is `false`: the gear the gearbox goes to. -1 is reverse, 0 neutral, 1 first gear, up to the number of `gear_ratios`. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `gear_ratios` | `PackedFloat32Array` | `PackedFloat32Array(4, 2, 1.5, 1.1, 1)` | The forward gears' ratios, first gear to top. They must be positive and descending. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `gear_switch_time` | `float` | `0.5` | How long a shift takes, in seconds. The engine is disconnected from the wheels meanwhile. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `handbrake` | `float` | `0.0` | Brake input for the rear wheels only, from `0` to `1`, on top of `brake` (up to `max_brake_torque`): a parking brake, or to lock the rear wheels into a slide. |
| `limited_slip_center_bias` | `float` | `1.3` | With `DIFFERENTIAL_LIMITED_SLIP` and both axles driven: the largest ratio between the front and rear wheels' speeds before torque moves to the slower axle. 0 leaves it open; otherwise it must be greater than `limited_slip_center_target`. |
| `limited_slip_center_target` | `float` | `1.29` | With `DIFFERENTIAL_LIMITED_SLIP`: the speed ratio between the axles that moving torque aims for once `limited_slip_center_bias` is passed. Between 1 and the bias. |
| `limited_slip_front_bias` | `float` | `1.3` | With `DIFFERENTIAL_LIMITED_SLIP` and both front wheels driven: the largest ratio between their speeds before torque moves to the slower wheel. 0 leaves the front axle open; otherwise it must be greater than `limited_slip_front_target`. |
| `limited_slip_front_target` | `float` | `1.29` | With `DIFFERENTIAL_LIMITED_SLIP`: the front wheels' speed ratio that moving torque aims for once `limited_slip_front_bias` is passed. Between 1 and the bias. |
| `limited_slip_rate` | `float` | `10.0` | With `DIFFERENTIAL_LIMITED_SLIP`: how quickly a wheel speed ratio is brought to its target. |
| `limited_slip_rear_bias` | `float` | `1.3` | With `DIFFERENTIAL_LIMITED_SLIP` and both rear wheels driven: the largest ratio between their speeds before torque moves to the slower wheel. 0 leaves the rear axle open; otherwise it must be greater than `limited_slip_rear_target`. |
| `limited_slip_rear_target` | `float` | `1.29` | With `DIFFERENTIAL_LIMITED_SLIP`: the rear wheels' speed ratio that moving torque aims for once `limited_slip_rear_bias` is passed. Between 1 and the bias. |
| `mass` | `float` | `1500.0` | Total mass of the vehicle, in kg. |
| `max_brake_torque` | `float` | `6000.0` | The braking torque applied to each wheel when `brake` is `1`. Higher values stop the wheel's own rotation faster, but do not by themselves determine whether the tire skids once locked -- see `PhysXVehicleWheel3D.tire_friction` for that. |
| `max_engine_torque` | `float` | `700.0` | The drive torque applied to every wheel with `PhysXVehicleWheel3D.use_as_traction` enabled when `throttle` is `1` (a real direct-drive response, unlike `VehicleBody3D.engine_force` which is a raw force value with no torque curve). |
| `max_steer_angle` | `float` | `0.6` | The steering angle, in radians, applied to the front axle when `steer` is `1` or `-1`. The default (~34°) is a realistic maximum for a real car's front wheels. |
| `moment_of_inertia` | `Vector3` | `Vector3(2000, 2200, 1000)` | The vehicle's own rotational inertia around its X/Y/Z axes. Higher values resist rotation (pitch/yaw/roll) more -- tune the Y (yaw) component if the car turns too eagerly or too sluggishly for its size. |
| `physics_material_override` | `PhysicsMaterial` |  | The contact material of the chassis box: what the vehicle feels like when its body, not its wheels, touches something -- on its roof or side after a flip, grinding along a wall, bottoming out. |
| `rear_anti_roll_stiffness` | `float` | `0.0` | Same as `front_anti_roll_stiffness`, connecting the rear-left and rear-right wheels instead. Tuning front and rear independently changes handling balance: a stiffer (more positive) front bar relative to the rear tends toward understeer,... |
| `reverse` | `bool` | `false` | Switches the drivetrain's gear between forward and reverse -- a real gear change (PxVehicle2 has no neutral-coast/instant-reverse shortcut), so `throttle` in reverse gear still needs to first bring the car to a stop if it was moving... |
| `reverse_gear_ratio` | `float` | `4.0` | The reverse gear's ratio, as a positive number. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `steer` | `float` | `0.0` | Steering input, `-1` to `1`. Scales up to `max_steer_angle` on the front (steering) axle, modified by `ackermann_strength`. Set every physics tick from script. |
| `throttle` | `float` | `0.0` | Throttle input, `0` to `1`. Scales up to `max_engine_torque` of drive torque at each traction wheel, in whichever direction `reverse` currently selects. Set every physics tick from script. |
| `tire_force_point` | `float` | `0.0` | Where the tire forces push on the chassis, from `0` to `1`. At `0` (PhysX's own default) they act at the suspension mount, usually above the center of mass, so the body barely pitches or rolls under them. |
| `tire_grip` | `float` | `1.0` | A live multiplier on every tire's grip: below `1` for ice, mud or wet roads, above for sticky tires. It takes effect at once, without rebuilding the vehicle (the wheels' own `tire_*` properties rebuild it), so it can follow the ground the... |

| Method | What it does |
| --- | --- |
| `add_collision_exception_with(body: Node) -> void` | Stops the car and `body` (a `PhysicsBody3D` or another PhysX vehicle) colliding: they pass through each other, its wheels included, as with `PhysicsBody3D.add_collision_exception_with`. |
| `apply_central_force(force: Vector3) -> void` | Applies a world-space force at the chassis's center of mass for this physics step (call it every step to keep pushing), as `RigidBody3D.apply_central_force`. For autopilot steering and docking assists, wind, gravity wells. |
| `apply_central_impulse(impulse: Vector3) -> void` | Applies a one-off world-space impulse at the center of mass, as `RigidBody3D.apply_central_impulse`: the velocity changes by `impulse` / `mass` at once. |
| `apply_force(force: Vector3, position: Vector3 = Vector3(0, 0, 0)) -> void` | Applies a world-space force at `position` for this physics step, as `RigidBody3D.apply_force`: `position` is an offset from the car's origin, in world axes. Off the center of mass it also turns the car. |
| `apply_impulse(impulse: Vector3, position: Vector3 = Vector3(0, 0, 0)) -> void` | Applies a one-off world-space impulse at `position` (an offset from the car's origin, in world axes), as `RigidBody3D.apply_impulse`. |
| `apply_torque(torque: Vector3) -> void` | Applies a world-space torque for this physics step, as `RigidBody3D.apply_torque`. |
| `apply_torque_impulse(impulse: Vector3) -> void` | Applies a one-off world-space angular impulse, as `RigidBody3D.apply_torque_impulse`. |
| `get_actor_position() -> Vector3` | The real PhysX actor's own world-space origin -- for comparing against this node's own `Node3D.global_position` (which tracks the same point) when diagnosing a suspension/placement issue. |
| `get_angular_velocity() -> Vector3` | The chassis's world-space angular velocity, in radians per second. |
| `get_collision_exceptions() -> Node[]` | The bodies and vehicles this car has collision exceptions with. |
| `get_current_gear() -> int` | The gear engaged now, numbered as `gear`: -1 reverse, 0 neutral, 1 and up forward. It reads 0 while a shift is under way. With `DRIVETRAIN_DIRECT`, 1, or -1 with `reverse`. |
| `get_engine_rpm() -> float` | The engine speed in revolutions per minute. 0 with `DRIVETRAIN_DIRECT`. |
| `get_forward() -> Vector3` | Current world-space forward direction of the chassis: its local +Z axis, the same forward as `VehicleBody3D` (`Vector3.MODEL_FRONT`). |
| `get_forward_speed() -> float` | Current speed along the car's own forward axis, in m/s. Positive while driving forward, negative while rolling backward -- a simple way to decide when it is safe to switch `reverse` on (a real gear should only engage once the car has... |
| `get_linear_velocity() -> Vector3` | The chassis's world-space linear velocity. It reads the chassis itself, so a velocity just set with `set_linear_velocity` or changed by an impulse reads back at once. |
| `get_rid() -> RID` | The car's identity in the physics server: a raycast or shape query that hits it, or a `CharacterBody3D` that bumps into it, reports this RID as the collider's (and the car node as the collider). |
| `get_target_gear() -> int` | The gear the gearbox is shifting to, numbered as `gear` (the current gear when no shift is under way). A new gear is taken only once the current shift has finished (`gear_switch_time`). |
| `get_wheel_jounce(wheel: int) -> float` | How compressed wheel `wheel`'s suspension is right now, from `0` (fully extended / max droop) to that wheel's own `PhysXVehicleWheel3D.suspension_travel` (fully compressed / bottomed out). |
| `get_wheel_separation(wheel: int) -> float` | `0` when wheel `wheel` can reach the ground within its suspension travel. A negative value means the wheel is penetrating the ground even at full compression -- `PhysXVehicleWheel3D.suspension_travel` is too short for the current ride... |
| `is_sleeping() -> bool` | Returns whether the underlying PhysX vehicle actor is currently sleeping. |
| `remove_collision_exception_with(body: Node) -> void` | Removes an exception added with `add_collision_exception_with`. |
| `set_angular_velocity(velocity: Vector3) -> void` | Sets the chassis's world-space angular velocity (radians per second) directly. |
| `set_linear_velocity(velocity: Vector3) -> void` | Sets the chassis's world-space linear velocity directly. `get_linear_velocity` reads it back at once. |
| `teleport(transform: Transform3D, keep_velocity: bool = false) -> void` | Moves the car to `transform` at once, without rebuilding it (the same chassis, wheels and settings carry on). Unless `keep_velocity` is `true`, it arrives at rest, its wheels no longer spinning. |

| Constant | Value | Meaning |
| --- | --- | --- |
| `CENTER_OF_MASS_MODE_AUTO` | 0 | The center of mass is the position of the chassis `CollisionShape3D` child. |
| `CENTER_OF_MASS_MODE_CUSTOM` | 1 | The center of mass is `center_of_mass`. |
| `DIFFERENTIAL_OPEN` | 0 | The engine's torque is split evenly between the traction wheels, whatever each one does: a wheel on ice spins and the others get no more. |
| `DIFFERENTIAL_LIMITED_SLIP` | 1 | PhysX's four-wheel-drive differential: torque moves away from a wheel spinning faster than its partner on the same axle, or from the faster axle, past the `limited_slip_*` biases. |
| `DRIVETRAIN_DIRECT` | 0 | Throttle is wheel torque, up to `max_engine_torque`, forward or in reverse. |
| `DRIVETRAIN_ENGINE` | 1 | PhysX's engine drive: an engine with a torque curve drives the traction wheels through a clutch, a gearbox (automatic or manual) and a differential. |

### `PhysXMotorcycle3D`

Inherits `Node3D`. A PhysX-specific 2-wheel vehicle (motorcycle-style), powered by PxVehicle2 -- the same real per-wheel suspension/tire/drivetrain composition `PhysXVehicle3D` offers for 4 wheels, ported to a 2-wheel layout `PhysXVehicle3D` itself can't represent.

PxVehicle2 has no built-in balancing mechanism for a 2-wheel vehicle -- staying upright is left entirely to the caller. This node does not attempt to balance itself; a script (e.g. one attached to this node) is expected to read the orientation/velocity getters below every physics tick and correct `set_angular_velocity` or apply forces via `apply_torque_impulse`/`apply_force_at_local_position` to keep it up, the same way a rider actively balances a real bike. Node structure mirrors `PhysXVehicle3D`: add a `CollisionShape3D` child with a `BoxShape3D` for the chassis, and exactly 2 `PhysXVehicleWheel3D` children -- one with `PhysXVehicleWheel3D.use_as_steering` enabled (the front) and one with `PhysXVehicleWheel3D.use_as_traction` enabled (the rear, matching a real motorcycle's rear-wheel-drive convention).

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `autobox_down_ratio` | `float` | `0.5` | The automatic gearbox shifts down when the engine falls below this fraction of `engine_max_rpm`. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `autobox_latency` | `float` | `2.0` | The least time, in seconds, between two shifts the automatic gearbox makes. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `autobox_up_ratio` | `float` | `0.65` | The automatic gearbox shifts up when the engine passes this fraction of `engine_max_rpm`. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `automatic_transmission` | `bool` | `true` | A control, read every physics tick. If `true`, the automatic gearbox picks the forward gears. While `clutch` is pressed past halfway it holds its gear, so revving against the clutch for a launch doesn't shift up standing still. |
| `brake` | `float` | `0.0` | Brake pedal input, `0` to `1`. Scales up to `max_brake_torque` of braking torque at each wheel. Set every physics tick from script; does not persist on its own the way a real pedal would. |
| `can_sleep` | `bool` | `true` | Whether the vehicle is allowed to sleep after remaining below the PhysX space's configured sleep thresholds. The global `physics/physx_3d/simulation/allow_sleep` project setting can disable sleeping for all PhysX bodies. |
| `center_of_mass` | `Vector3` | `Vector3(0, 0, 0)` | The vehicle center of mass in the vehicle's local coordinates when `center_of_mass_mode` is `Custom`. In `Auto` mode, the center of mass follows the chassis `CollisionShape3D` child position. |
| `center_of_mass_mode` | `PhysXMotorcycle3D.CenterOfMassMode` | `0` | Whether to derive the center of mass from the chassis `CollisionShape3D` position (`Auto`) or use `center_of_mass` directly (`Custom`). |
| `clutch` | `float` | `0.0` | A control, read every physics tick: 0 engaged, 1 fully pressed (the engine turns freely of the wheels). Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `clutch_assist` | `bool` | `true` | A control, read every physics tick. If `true`, a manual gearbox changes gear as soon as `gear` (or `reverse`) asks, disconnecting the engine for the shift by itself. |
| `clutch_strength` | `float` | `10.0` | How strongly the engaged clutch couples the engine to the wheels. A weak clutch slips longer before the engine and wheels match speed. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `collision_layer` | `int` | `1` | Same meaning as `CollisionObject3D.collision_layer`. Applies to the chassis only -- the wheels do not have their own collision shapes (their ground contact is handled entirely by the suspension, not by a physical wheel shape touching the... |
| `collision_mask` | `int` | `1` | Same meaning as `CollisionObject3D.collision_mask`. Applies to the chassis (see `collision_layer`) and to the wheels' ground raycasts: like a `RayCast3D`, a wheel only rests on a shape whose collision layer is in this mask, and never on an... |
| `drivetrain` | `PhysXMotorcycle3D.Drivetrain` | `0` | How `throttle` reaches the rear wheel. `DRIVETRAIN_DIRECT` is wheel torque up to `max_engine_torque`. `DRIVETRAIN_ENGINE` is PhysX's engine drive, as on `PhysXVehicle3D`: an engine, clutch and gearbox, set up with the engine and gearbox... |
| `engine_damping_full_throttle` | `float` | `0.02` | How quickly the engine slows on its own at full throttle. The damping eases between this and the zero-throttle rates as the throttle moves. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_damping_zero_throttle_clutch_disengaged` | `float` | `0.04` | How quickly the engine slows on its own with no throttle and the clutch pressed. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_damping_zero_throttle_clutch_engaged` | `float` | `0.25` | How quickly the engine slows on its own with no throttle and the clutch engaged (engine braking). Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_idle_rpm` | `float` | `0.0` | The engine's idle speed, in revolutions per minute. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_max_rpm` | `float` | `12000.0` | The engine's top speed, in revolutions per minute: it can't rev past it. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_moment_of_inertia` | `float` | `0.15` | The engine's rotational inertia. Lower revs up and down faster. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_peak_torque` | `float` | `110.0` | The engine's torque at the top of `engine_torque_curve`, in newton-meters, before the gearing multiplies it. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `engine_torque_curve` | `Curve` |  | The engine's torque (as a fraction of `engine_peak_torque`) against its speed (as a fraction of `engine_max_rpm`): the curve's domain is mapped to 0..1 of the engine speed. PhysX takes 8 points; |
| `final_drive_ratio` | `float` | `4.5` | The ratio applied after every gear, between the gearbox and the wheels. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `gear` | `int` | `1` | A control, read every physics tick when `automatic_transmission` is `false`: the gear the gearbox goes to. -1 is reverse, 0 neutral, 1 first gear, up to the number of `gear_ratios`. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `gear_ratios` | `PackedFloat32Array` | `PackedFloat32Array(2.6, 1.9, 1.55, 1.3, 1.15, 1.05)` | The forward gears' ratios, first gear to top. They must be positive and descending. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `gear_switch_time` | `float` | `0.15` | How long a shift takes, in seconds. The engine is disconnected from the wheels meanwhile. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `handbrake` | `float` | `0.0` | Brake input for the rear wheel only, from `0` to `1`, on top of `brake` (up to `max_brake_torque`): a parking brake, or to lock the rear wheel into a slide. |
| `mass` | `float` | `220.0` | Total mass of the motorcycle, in kg. |
| `max_brake_torque` | `float` | `1200.0` | The braking torque applied to each wheel when `brake` is `1`. Higher values stop the wheel's own rotation faster, but do not by themselves determine whether the tire skids once locked -- see `PhysXVehicleWheel3D.tire_friction` for that. |
| `max_engine_torque` | `float` | `250.0` | The drive torque applied to the rear (traction) wheel when `throttle` is `1` -- the drivetrain is fixed rear-only regardless of `PhysXVehicleWheel3D.use_as_traction`'s value on either wheel; |
| `max_steer_angle` | `float` | `0.5` | The steering angle, in radians, applied to the front wheel when `steer` is `1` or `-1`. |
| `moment_of_inertia` | `Vector3` | `Vector3(40, 55, 20)` | The vehicle's own rotational inertia around its X/Y/Z axes. Higher values resist rotation (pitch/yaw/roll) more -- a real motorcycle's roll inertia is much lower than a car's, so this defaults far smaller than... |
| `physics_material_override` | `PhysicsMaterial` |  | The contact material of the chassis box: what the vehicle feels like when its body, not its wheels, touches something -- on its roof or side after a flip, grinding along a wall, bottoming out. |
| `reverse` | `bool` | `false` | Switches the drivetrain's gear between forward and reverse -- a real gear change (PxVehicle2 has no neutral-coast/instant-reverse shortcut), so `throttle` in reverse gear still needs to first bring the bike to a stop if it was moving... |
| `reverse_gear_ratio` | `float` | `2.6` | The reverse gear's ratio, as a positive number. Only with `drivetrain` set to `DRIVETRAIN_ENGINE`. |
| `steer` | `float` | `0.0` | Steering input, `-1` to `1`. Scales up to `max_steer_angle` on the front wheel. Set every physics tick from script. |
| `throttle` | `float` | `0.0` | Throttle input, `0` to `1`. Scales up to `max_engine_torque` of drive torque at the rear wheel, in whichever direction `reverse` currently selects. Set every physics tick from script. |
| `tire_grip` | `float` | `1.0` | A live multiplier on every tire's grip: below `1` for ice, mud or wet roads, above for sticky tires. It takes effect at once, without rebuilding the vehicle (the wheels' own `tire_*` properties rebuild it), so it can follow the ground the... |

| Method | What it does |
| --- | --- |
| `add_collision_exception_with(body: Node) -> void` | Stops the motorcycle and `body` (a `PhysicsBody3D` or another PhysX vehicle) colliding: they pass through each other, its wheels included, as with `PhysicsBody3D.add_collision_exception_with`. |
| `apply_central_force(force: Vector3) -> void` | Applies a world-space force at the chassis's center of mass for this physics step (call it every step to keep pushing), as `RigidBody3D.apply_central_force`. For autopilot steering and docking assists, wind, gravity wells. |
| `apply_central_impulse(impulse: Vector3) -> void` | Applies a one-off world-space impulse at the center of mass, as `RigidBody3D.apply_central_impulse`: the velocity changes by `impulse` / `mass` at once. |
| `apply_force(force: Vector3, position: Vector3 = Vector3(0, 0, 0)) -> void` | Applies a world-space force at `position` for this physics step, as `RigidBody3D.apply_force`: `position` is an offset from the motorcycle's origin, in world axes. Off the center of mass it also turns the motorcycle. |
| `apply_force_at_local_position(force: Vector3, local_position: Vector3) -> void` | Applies a continuous world-space `force` at `local_position` (in the body's own local/rotated frame, e.g. `Node3D.position` of a wheel child) -- useful for a script-side balance controller to push at a specific wheel's contact point, such... |
| `apply_impulse(impulse: Vector3, position: Vector3 = Vector3(0, 0, 0)) -> void` | Applies a one-off world-space impulse at `position` (an offset from the motorcycle's origin, in world axes), as `RigidBody3D.apply_impulse`. |
| `apply_torque(torque: Vector3) -> void` | Applies a world-space torque for this physics step, as `RigidBody3D.apply_torque`. |
| `apply_torque_impulse(impulse: Vector3) -> void` | Applies a one-off world-space angular impulse, as `RigidBody3D.apply_torque_impulse`. |
| `get_actor_position() -> Vector3` | The real PhysX actor's own world-space origin -- for comparing against this node's own `Node3D.global_position` (which tracks the same point) when diagnosing a suspension/placement issue. |
| `get_angular_velocity() -> Vector3` | The chassis's world-space angular velocity, in radians per second. |
| `get_collision_exceptions() -> Node[]` | The bodies and vehicles this motorcycle has collision exceptions with. |
| `get_current_gear() -> int` | The gear engaged now, numbered as `gear`: -1 reverse, 0 neutral, 1 and up forward. It reads 0 while a shift is under way. With `DRIVETRAIN_DIRECT`, 1, or -1 with `reverse`. |
| `get_engine_rpm() -> float` | The engine speed in revolutions per minute. 0 with `DRIVETRAIN_DIRECT`. |
| `get_forward() -> Vector3` | Current world-space forward direction of the chassis: its local +Z axis, the same forward as `VehicleBody3D` (`Vector3.MODEL_FRONT`). |
| `get_forward_speed() -> float` | Current speed along the bike's own forward axis, in m/s. Positive while driving forward, negative while rolling backward -- a simple way to decide when it is safe to switch `reverse` on (a real gear should only engage once the bike has... |
| `get_linear_velocity() -> Vector3` | The chassis's world-space linear velocity. It reads the chassis itself, so a velocity just set with `set_linear_velocity` or changed by an impulse reads back at once. |
| `get_rid() -> RID` | The motorcycle's identity in the physics server: a raycast or shape query that hits it, or a `CharacterBody3D` that bumps into it, reports this RID as the collider's (and the motorcycle node as the collider). |
| `get_roll_angle() -> float` | The chassis's current lean/roll angle, in radians, isolating rotation about the forward axis regardless of yaw (exact when pitch is small, the practical case a lean controller cares about). |
| `get_target_gear() -> int` | The gear the gearbox is shifting to, numbered as `gear` (the current gear when no shift is under way). A new gear is taken only once the current shift has finished (`gear_switch_time`). |
| `get_up() -> Vector3` | Current world-space up direction of the chassis. |
| `get_wheel_camber_angle(wheel: int) -> float` | Current camber angle of wheel `wheel`, in radians. `wheel` is the child index among this node's `PhysXVehicleWheel3D` children, in the order they were added. |
| `get_wheel_jounce(wheel: int) -> float` | How compressed wheel `wheel`'s suspension is right now, from `0` (fully extended / max droop) to that wheel's own `PhysXVehicleWheel3D.suspension_travel` (fully compressed / bottomed out). |
| `get_wheel_lateral_direction(wheel: int) -> Vector3` | The world-space direction PxVehicle2's own tire model currently treats as "lateral" (sideways) for wheel `wheel` -- a ground-truth diagnostic for checking a balance controller's own assumptions against the real tire model. |
| `get_wheel_lateral_force(wheel: int) -> float` | The raw PxVehicle2 tire lateral force PhysX itself computed for wheel `wheel` this tick, projected onto the chassis's own current right vector. |
| `get_wheel_lateral_force_vector(wheel: int) -> Vector3` | Same as `get_wheel_lateral_force`, but as a full world-space vector instead of a scalar projected onto the chassis's right axis. |
| `get_wheel_lateral_speed(wheel: int) -> float` | The sideways (lateral) slip speed of wheel `wheel`'s contact patch, as PxVehicle2's own tire model computes it. |
| `get_wheel_lateral_velocity(wheel: int) -> Vector3` | Same as `get_wheel_lateral_speed`, but as a full world-space velocity vector. |
| `get_wheel_separation(wheel: int) -> float` | `0` when wheel `wheel` can reach the ground within its suspension travel. A negative value means the wheel is penetrating the ground even at full compression -- `PhysXVehicleWheel3D.suspension_travel` is too short for the current ride... |
| `is_sleeping() -> bool` | Returns whether the underlying PhysX vehicle actor is currently sleeping. |
| `remove_collision_exception_with(body: Node) -> void` | Removes an exception added with `add_collision_exception_with`. |
| `set_angular_velocity(velocity: Vector3) -> void` | Sets the chassis's world-space angular velocity (radians per second) directly. |
| `set_linear_velocity(velocity: Vector3) -> void` | Sets the chassis's world-space linear velocity directly. `get_linear_velocity` reads it back at once. |
| `teleport(transform: Transform3D, keep_velocity: bool = false) -> void` | Moves the motorcycle to `transform` at once, without rebuilding it (the same chassis, wheels and settings carry on). Unless `keep_velocity` is `true`, it arrives at rest, its wheels no longer spinning. |

| Constant | Value | Meaning |
| --- | --- | --- |
| `CENTER_OF_MASS_MODE_AUTO` | 0 | The center of mass is the position of the chassis `CollisionShape3D` child. |
| `CENTER_OF_MASS_MODE_CUSTOM` | 1 | The center of mass is `center_of_mass`. |
| `DRIVETRAIN_DIRECT` | 0 | Throttle is wheel torque, up to `max_engine_torque`, forward or in reverse. |
| `DRIVETRAIN_ENGINE` | 1 | PhysX's engine drive: an engine with a torque curve drives the rear wheel through a clutch and a gearbox (automatic or manual). |

### `PhysXTank3D`

Inherits `Node3D`. A PhysX-specific tracked (tank-style) vehicle, powered by PxVehicle2 -- the same real per-wheel suspension/tire/drivetrain composition `PhysXVehicle3D` and `PhysXMotorcycle3D` offer, driven entirely by skid-steer instead of a throttle+steer pair.

PxVehicle2 has no track/tank primitive of its own. Every wheel is driven and none steer; instead, each wheel's own throttle response is set independently every tick from `left_ratio`/`right_ratio`, so the two sides of the vehicle can spin in genuinely opposite directions at once for a real pivot turn. Node structure mirrors `PhysXVehicle3D`/`PhysXMotorcycle3D`: add a `CollisionShape3D` child with a `BoxShape3D` for the hull, and 2 to 16 `PhysXVehicleWheel3D` children. Which track a wheel belongs to is inferred automatically from its own local X position sign (positive = left, negative = right: the hull faces local +Z, the same forward as `VehicleBody3D`) -- there is no explicit per-wheel track-side property, and `PhysXVehicleWheel3D.use_as_steering`/`PhysXVehicleWheel3D.use_as_traction` are unused on a tank's wheels.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `brake` | `float` | `0.0` | Brake pedal input, `0` to `1`. Scales up to `max_brake_torque` of braking torque at each wheel, on both tracks at once. Set every physics tick from script; does not persist on its own the way a real pedal would. |
| `can_sleep` | `bool` | `true` | Whether the vehicle is allowed to sleep after remaining below the PhysX space's configured sleep thresholds. The global `physics/physx_3d/simulation/allow_sleep` project setting can disable sleeping for all PhysX bodies. |
| `center_of_mass` | `Vector3` | `Vector3(0, 0, 0)` | The vehicle center of mass in the vehicle's local coordinates when `center_of_mass_mode` is `Custom`. In `Auto` mode, the center of mass follows the hull `CollisionShape3D` child position. |
| `center_of_mass_mode` | `PhysXTank3D.CenterOfMassMode` | `0` | Whether to derive the center of mass from the hull `CollisionShape3D` position (`Auto`) or use `center_of_mass` directly (`Custom`). |
| `collision_layer` | `int` | `1` | Same meaning as `CollisionObject3D.collision_layer`. Applies to the hull only -- the wheels do not have their own collision shapes (their ground contact is handled entirely by the suspension, not by a physical wheel shape touching the... |
| `collision_mask` | `int` | `1` | Same meaning as `CollisionObject3D.collision_mask`. Applies to the hull (see `collision_layer`) and to the wheels' ground raycasts: like a `RayCast3D`, a wheel only rests on a shape whose collision layer is in this mask, and never on an... |
| `left_ratio` | `float` | `0.0` | Drive input for the left track, `-1` to `1`. Scales up to `max_engine_torque` of drive torque, split evenly across the left track's own wheels; sign is direction, not a separate reverse gear. Set every physics tick from script. |
| `mass` | `float` | `4000.0` | Total mass of the tank, in kg. |
| `max_brake_torque` | `float` | `8000.0` | The braking torque applied to each wheel when `brake` is `1`. Higher values stop the wheel's own rotation faster, but do not by themselves determine whether the tire skids once locked -- see `PhysXVehicleWheel3D.tire_friction` for that. |
| `max_engine_torque` | `float` | `4000.0` | The total drive torque a fully-throttled track produces, split evenly across that track's own wheels -- see `left_ratio`/`right_ratio`. |
| `moment_of_inertia` | `Vector3` | `Vector3(8000, 9000, 9000)` | The vehicle's own rotational inertia around its X/Y/Z axes. Higher values resist rotation (pitch/yaw/roll) more. |
| `physics_material_override` | `PhysicsMaterial` |  | The contact material of the hull box: what the vehicle feels like when its body, not its wheels, touches something -- on its roof or side after a flip, grinding along a wall, bottoming out. |
| `right_ratio` | `float` | `0.0` | Drive input for the right track, `-1` to `1`. Same convention as `left_ratio`, applied to the right track's own wheels. Setting `left_ratio` and `right_ratio` to opposite signs pivots the vehicle in place. |
| `tire_grip` | `float` | `1.0` | A live multiplier on every tire's grip: below `1` for ice, mud or wet roads, above for sticky tires. It takes effect at once, without rebuilding the vehicle (the wheels' own `tire_*` properties rebuild it), so it can follow the ground the... |

| Method | What it does |
| --- | --- |
| `add_collision_exception_with(body: Node) -> void` | Stops the tank and `body` (a `PhysicsBody3D` or another PhysX vehicle) colliding: they pass through each other, its wheels included, as with `PhysicsBody3D.add_collision_exception_with`. |
| `apply_central_force(force: Vector3) -> void` | Applies a world-space force at the chassis's center of mass for this physics step (call it every step to keep pushing), as `RigidBody3D.apply_central_force`. For autopilot steering and docking assists, wind, gravity wells. |
| `apply_central_impulse(impulse: Vector3) -> void` | Applies a one-off world-space impulse at the center of mass, as `RigidBody3D.apply_central_impulse`: the velocity changes by `impulse` / `mass` at once. |
| `apply_force(force: Vector3, position: Vector3 = Vector3(0, 0, 0)) -> void` | Applies a world-space force at `position` for this physics step, as `RigidBody3D.apply_force`: `position` is an offset from the tank's origin, in world axes. Off the center of mass it also turns the tank. |
| `apply_impulse(impulse: Vector3, position: Vector3 = Vector3(0, 0, 0)) -> void` | Applies a one-off world-space impulse at `position` (an offset from the tank's origin, in world axes), as `RigidBody3D.apply_impulse`. |
| `apply_torque(torque: Vector3) -> void` | Applies a world-space torque for this physics step, as `RigidBody3D.apply_torque`. |
| `apply_torque_impulse(impulse: Vector3) -> void` | Applies a one-off world-space angular impulse, as `RigidBody3D.apply_torque_impulse`. |
| `get_actor_position() -> Vector3` | The real PhysX actor's own world-space origin -- for comparing against this node's own `Node3D.global_position` (which tracks the same point) when diagnosing a suspension/placement issue. |
| `get_angular_velocity() -> Vector3` | The chassis's world-space angular velocity, in radians per second. |
| `get_collision_exceptions() -> Node[]` | The bodies and vehicles this tank has collision exceptions with. |
| `get_forward() -> Vector3` | Current world-space forward direction of the hull: its local +Z axis, the same forward as `VehicleBody3D` (`Vector3.MODEL_FRONT`). |
| `get_forward_speed() -> float` | Current speed along the hull's own forward axis, in m/s. Positive while driving forward, negative while driving backward. |
| `get_linear_velocity() -> Vector3` | The chassis's world-space linear velocity. It reads the chassis itself, so a velocity just set with `set_linear_velocity` or changed by an impulse reads back at once. |
| `get_rid() -> RID` | The tank's identity in the physics server: a raycast or shape query that hits it, or a `CharacterBody3D` that bumps into it, reports this RID as the collider's (and the tank node as the collider). |
| `get_up() -> Vector3` | Current world-space up direction of the hull. |
| `get_wheel_jounce(wheel: int) -> float` | How compressed wheel `wheel`'s suspension is right now, from `0` (fully extended / max droop) to that wheel's own `PhysXVehicleWheel3D.suspension_travel` (fully compressed / bottomed out). |
| `get_wheel_separation(wheel: int) -> float` | `0` when wheel `wheel` can reach the ground within its suspension travel. A negative value means the wheel is penetrating the ground even at full compression -- `PhysXVehicleWheel3D.suspension_travel` is too short for the current ride... |
| `is_sleeping() -> bool` | Returns whether the underlying PhysX vehicle actor is currently sleeping. |
| `remove_collision_exception_with(body: Node) -> void` | Removes an exception added with `add_collision_exception_with`. |
| `set_angular_velocity(velocity: Vector3) -> void` | Sets the chassis's world-space angular velocity (radians per second) directly. |
| `set_linear_velocity(velocity: Vector3) -> void` | Sets the chassis's world-space linear velocity directly. `get_linear_velocity` reads it back at once. |
| `teleport(transform: Transform3D, keep_velocity: bool = false) -> void` | Moves the tank to `transform` at once, without rebuilding it (the same chassis, wheels and settings carry on). Unless `keep_velocity` is `true`, it arrives at rest, its wheels no longer spinning. |

| Constant | Value | Meaning |
| --- | --- | --- |
| `CENTER_OF_MASS_MODE_AUTO` | 0 | The center of mass is the position of the hull `CollisionShape3D` child. |
| `CENTER_OF_MASS_MODE_CUSTOM` | 1 | The center of mass is `center_of_mass`. |

### `PhysXVehicleWheel3D`

Inherits `Node3D`. One wheel of a `PhysXVehicle3D` or `PhysXMotorcycle3D`. Add exactly 4 as children of a `PhysXVehicle3D`, or 2 of a `PhysXMotorcycle3D`, the same way `VehicleWheel3D` children work on a `VehicleBody3D`.

This node's own `Node3D.position` is where the wheel rests under its own static share of the vehicle's weight -- the same convention `VehicleWheel3D`'s own position uses. It is not a separate offset property, so a `MeshInstance3D` parented under it lines up with the real, live wheel motion (suspension jounce, steering angle, roll) automatically, with no manual transform syncing, and the Inspector's own gizmo shows the wheel sitting exactly where Play will settle it -- no separate editor-time-vs-runtime estimate involved. Exactly 2 of a `PhysXVehicle3D`'s 4 wheels (the front axle), or 1 of a `PhysXMotorcycle3D`'s 2 (the front wheel), must have `use_as_steering` enabled -- the vehicle shows a configuration warning if that is not the case.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `damping_rate` | `float` | `0.25` | Damping applied to the wheel's own spin (rotation around its axle), independent of the tire's road grip -- resists the wheel spinning up or down, similar to driveline/bearing friction. |
| `half_width` | `float` | `0.15` | Half the wheel's thickness, in meters. |
| `radius` | `float` | `0.35` | The wheel's radius, in meters -- also the size the suspension raycast uses to place the wheel above the ground, so this should match whatever wheel mesh is parented under this node. |
| `suspension_damping` | `float` | `5200.0` | How strongly the suspension resists the *rate* of compression change, separate from `suspension_stiffness`'s resistance to compression itself -- higher values settle bounces (from a bump, or landing after a jump) faster, with less... |
| `suspension_stiffness` | `float` | `22000.0` | The suspension spring's stiffness, in N/m. The default matches PhysX's own reference vehicle scaled to this node's default `PhysXVehicle3D.mass` (same stiffness-to-sprung-mass ratio, roughly a 1.2Hz natural frequency) -- too high and... |
| `suspension_travel` | `float` | `0.22` | How far the suspension can move from full droop to full compression, in meters -- matches PhysX's own reference vehicle. `Node3D.position` (the resting point) sits somewhere inside this range, not at either end, so raising this alone does... |
| `tire_camber_stiffness` | `float` | `0.0` | How much lateral force the tire develops from camber angle. This is useful for leaned motorcycle tires; zero disables camber-generated force. |
| `tire_friction` | `float` | `1.0` | The tire's peak grip coefficient, reached at ~10% wheel slip. Grip below and above that point is scaled by `tire_rest_grip` and `tire_slide_grip` -- a real tire (and `VehicleWheel3D`'s own simpler single-coefficient model) grips less once... |
| `tire_lateral_stiffness` | `float` | `20000.0` | How much sideways (cornering) force the tire develops per unit of lateral slip angle. Higher values corner more sharply for the same steering input, at the cost of feeling less forgiving/more twitchy. |
| `tire_longitudinal_stiffness` | `float` | `20000.0` | How much forward/backward (acceleration or braking) force the tire develops per unit of longitudinal slip. Higher values put down power more directly for the same throttle/brake input, at the cost of feeling less forgiving/more twitchy. |
| `tire_rest_grip` | `float` | `0.9` | Grip at zero wheel slip, as a fraction of `tire_friction`. Lower than `1.0` so grip still ramps up toward the peak at ~10% slip rather than starting there. |
| `tire_slide_grip` | `float` | `0.7` | Grip once the tire is fully sliding/locked (100% wheel slip), as a fraction of `tire_friction`. Lower values make a locked wheel (hard braking) or a spun-out wheel (hard throttle) slide/skid more readily instead of gripping like a rolling... |
| `use_as_steering` | `bool` | `false` | Whether this wheel steers (the front axle, or a motorcycle's front wheel). Exactly 2 of a `PhysXVehicle3D`'s 4 wheels, or 1 of a `PhysXMotorcycle3D`'s 2, must have this enabled -- the vehicle shows a configuration warning otherwise. |
| `use_as_traction` | `bool` | `true` | Whether this wheel of a `PhysXVehicle3D` receives engine torque from `PhysXVehicle3D.throttle`. All 4 wheels default to `true` (all-wheel drive) -- disable on the rear (or front) pair for front-wheel (or rear-wheel) drive instead. |
| `wheel_mass` | `float` | `20.0` | The wheel's own mass, in kg -- affects how quickly it spins up/down under engine torque or braking, independent of the vehicle's own `PhysXVehicle3D.mass`. |
| `wheel_moment_of_inertia` | `float` | `1.2` | The wheel's own rotational inertia around its axle -- higher values make its spin speed change more sluggishly under engine torque or braking. |

<!-- physx-reference:end -->
