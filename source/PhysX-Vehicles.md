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
