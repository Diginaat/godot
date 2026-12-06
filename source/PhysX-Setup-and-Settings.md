# PhysX: Setup and Settings

Everything you need to switch the PhysX module on, tune it, and ship a game with it.

## Choosing the backend

Project Settings > Physics > 3D > **Physics Engine** = `PhysX`. Or in `project.godot`:

```
[physics]
3d/physics_engine="PhysX"
```

The choice is **project-wide** and applied at startup. You cannot switch per scene or at runtime. Every standard 3D physics node
(`RigidBody3D`, `CharacterBody3D`, `Area3D`, joints, `RayCast3D`, and so on) works against it unchanged.

## GPU or CPU?

| | GPU dynamics | CPU |
| --- | --- | --- |
| Needs | NVIDIA GPU with CUDA, and a build with `physx_gpu=yes` (release editors have it) | Nothing special |
| Best for | Many bodies (thousands) | Small and medium scenes |
| Notes | Falls back to CPU by itself when CUDA is missing | On the CPU alone, Jolt is also a good choice |

The log shows `PhysX 5.10.0 initialized [GPU]` when the GPU path is active. Ask from script with `PhysX.is_gpu_available()`.

## Project settings

Under `physics/physx_3d/simulation/`:

| Setting | Default | What it does |
| --- | --- | --- |
| `solver_type` | `PGS` | `PGS` is the classic solver. `TGS` is steadier for joint chains under constant force (wind, thrusters) |
| `enhanced_determinism` | off | Makes CPU runs repeatable on the same binary and platform. Costs speed. Not cross-platform |
| `gpu_dynamics` | on | Off means no CUDA context and the CPU solver. Sometimes faster for small scenes |
| `allow_sleep` | on | Off means no body ever sleeps (debugging) |
| `stabilization` | on | Piles settle and sleep instead of jittering |
| `max_depenetration_velocity` | 0 (unlimited) | Cap (about 4 m/s) so bodies that spawn inside each other ease apart |
| `jointed_position_iterations`, `jointed_velocity_iterations` | 8, 2 | Solver work for bodies with joints. Fewer is cheaper but joints stretch |
| `cpu_worker_threads` | 0 (auto) | CPU task pool. Small when the GPU does the work |

Also `physics/physx_3d/soft_body/mode` (`Auto`, `CPU`, `GPU`) for soft bodies, see [[PhysX Cloth and Hair]].
The standard sleep settings (`sleep_threshold_linear`, `sleep_threshold_angular`, `time_before_sleep`) still apply.

### Physics on its own thread

The standard `physics/3d/run_on_separate_thread` setting works. The PhysX step runs on the physics thread while the main thread
prepares the next frame. The module's own nodes follow the same rules as stock bodies.

## Area3D, characters and debris

- **Areas** detect rigid, kinematic and static bodies, moving areas included. A **passive area** (monitoring off, no overrides) costs the
  step nothing, so turn `monitoring` off on areas that only need to be hit by ray casts.
- **Area overrides** work on rigid bodies: gravity (directional or point), linear and angular damping, and **wind**. Stock Godot and Jolt
  apply area wind only to `SoftBody3D`. PhysX also applies it to rigid bodies.
- **Characters on debris piles.** A `CharacterBody3D` rides the floor it stands on, so a shifting box under its feet shoves it around.
  Put debris on its own collision layer, include that layer in the character's `collision_mask`, and leave it out of the character's
  `platform_floor_layers`. The character walks over and kicks the debris without riding it.

## Shipping a game

Godot's official export templates do not contain this module. A game exports with a template **built with the same options as
the editor** (`physx_gpu`, `blast_sdk`, `flow_sdk`).

- The release downloads for this fork include Windows export templates (standard and .NET). Install the `.tpz` with
  Editor > Manage Export Templates > Install from File.
- The editor copies the PhysX, Blast and Flow libraries next to the exported game (`native_runtime/include_physx_libraries`),
  together with the PhysX license notice. If one is missing, the export warns and says what the game loses.
- **Android (arm64, CPU only)** is supported.

## Building the module yourself

Most people do not need this. The setup script builds the PhysX SDK for you, see [[Getting Started]]. By hand:

```
python modules/godot_physx/misc/build_physx.py --gpu --blast --flow
```

| Option | Adds |
| --- | --- |
| `--gpu` | CUDA GPU dynamics (needs the CUDA Toolkit 12.8) |
| `--blast` | NVIDIA Blast, for destruction |
| `--flow` | NVIDIA Flow, for smoke and fire |
| `--alembic` | Alembic importer for hair grooms (editor only) |

## Determinism and multiplayer

- **GPU dynamics is never deterministic.** Do not use it for lockstep netcode or replays.
- **CPU is deterministic only with `enhanced_determinism`**, on the same binary and platform.
- For deterministic lockstep multiplayer, use the Jolt backend.

## Editor tool: Optimize Shaders

**Project > Tools > Optimize Shaders...** finds shaders in your project that do the same job and merges them. Every shader Godot
compiles becomes render pipelines kept in memory, so duplicates cost time and memory. Imported projects can have hundreds (an Unreal
import had 313 shaders where 192 did the same). Nothing looks different afterwards.

See also [[PhysX Limitations and FAQ]].
