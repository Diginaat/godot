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

## The PhysX singleton

Script access to the backend as a whole, useful for a game that adapts to the machine it runs on (choosing a fluid solver, or how much debris to spawn):

```gdscript
if PhysX.is_gpu_available():
	print("GPU physics on ", PhysX.get_gpu_device_name())
```

| Call | What it gives you |
| --- | --- |
| `PhysX.is_gpu_available()` | Whether GPU dynamics is running |
| `PhysX.get_gpu_device_name()` | The GPU's name |
| `PhysX.space_get_step_stats(space)` | A dictionary of what the last physics step of a space cost and did, with times in microseconds by stage (force integration, area overrides and more), to find which stage of a slow step takes the time. Call it from `_physics_process()` and it reads the step before |
| `joint_set_slerp_drive(...)` and the other `joint_*` calls | Active-ragdoll drives, see [[PhysX Ragdolls and Joints]] |

## Platforms

| Platform | Status |
| --- | --- |
| **Windows x64** (MSVC) | Built and tested, CPU and GPU, with and without Blast and Flow |
| **Linux x86-64** | Built and tested, CPU and GPU. PhysX GPU on Linux is flagged unverified upstream |
| **Android arm64** | CPU only. See below |
| macOS and web | Not supported by the module yet |

## Shipping a game

Godot's official export templates do not contain this module. A game exports with a template **built with the same options as
the editor** (`physx_gpu`, `blast_sdk`, `flow_sdk`).

- The release downloads for this fork include Windows export templates (standard and .NET). Install the `.tpz` with
  Editor > Manage Export Templates > Install from File.
- The editor copies the PhysX, Blast and Flow libraries next to the exported game (`native_runtime/include_physx_libraries`),
  together with the PhysX license notice. If one is missing, the export warns and says what the game loses.
- The editor copies the libraries from the **folder of the export template** the preset uses, so a Windows editor exporting with a Linux template folder ships the Linux `.so` files.

| Library | If it is missing |
| --- | --- |
| Blast: `NvBlast`, `NvBlastGlobals`, `NvBlastExtAuthoring`, `NvBlastExtShaders` | The game does not start (Blast is linked at load time) |
| `PhysXGpu_64.dll` (`libPhysXGpu_64.so`, about 350 MB) | PhysX runs on the CPU. The game logs which file is missing |
| `nvflow.dll`, `nvflowext.dll` (`libnvflow*.so`) | The Flow nodes stay inert |

Players only need an NVIDIA driver with its CUDA library (`nvcuda.dll` or `libcuda.so.1`), not the CUDA Toolkit.

### Android (arm64, CPU only)

Android games use the CPU PhysX SDK, Blast and Flow, built with the NDK Godot's Android build uses. The build script has `--platform android`. Then point the export preset's
**Custom Template > Debug / Release** at the two built `.apk` files and enable **Rendering > Textures > VRAM Compression > Import ETC2 ASTC**.

Tested on an Android 15 emulator and a Fire HD 8 tablet (Mali-G52): rigid bodies, sleeping, joints, areas, ray casts, vehicles and tanks (Compatibility and Mobile renderers), the MPM fluid on
the Mobile renderer, Blast fracture and `PhysXDestructible3D`, and Flow on the Mobile renderer. **Not available on Android:** GPU dynamics, the PBD fluid (CUDA) and the Alembic importer.
Other CPU-path features are built in but untried there. MPM fluid at desktop particle counts is far too heavy for a low-end mobile GPU.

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

### Build requirements

- Everything a normal Godot Windows or Linux editor build needs, plus **CMake** and **git**.
- **CUDA Toolkit 12.8** for a GPU build only (CUDA 13 works but needs driver R580 or newer and drops `sm_70`, so stay on 12.8).
- **Visual Studio 2026** works without VS 2022 if you add the component "MSVC v143 - VS 2022 C++ x64/x86 build tools".
- On **Linux**, also **clang** (the PhysX SDK builds with clang even when Godot uses GCC). Tested with clang 18 and 22. Build release SDKs on an older distro, because the `.so` files need the glibc of the machine that built them or newer.
- Win64 and Linux x86-64 are tested, and Linux copies the `.so` files next to the binary with an `$ORIGIN` rpath so they are found.

## Determinism and multiplayer

- **GPU dynamics is never deterministic.** Do not use it for lockstep netcode or replays.
- **CPU is deterministic only with `enhanced_determinism`**, on the same binary and platform.
- For deterministic lockstep multiplayer, use the Jolt backend.

## Editor tool: Optimize Shaders

**Project > Tools > Optimize Shaders...** finds shaders in your project that do the same job and merges them. Every shader Godot
compiles becomes render pipelines kept in memory, so duplicates cost time and memory. Imported projects can have hundreds (an Unreal
import had 313 shaders where 192 did the same). Nothing looks different afterwards.

`PhysXShaderOptimizer` is the class behind that dialog. It has script methods (`find_groups()`, `find_materials()`, `merge_group()` and others), so you can run the same merge from a tool script.

## Licenses

- The module's own source is **MIT**, copyright Wild Ox Studios.
- **NVIDIA PhysX 5, Blast and Flow** are BSD-3-Clause. The static PhysX libraries are compiled into the binary, so any binary you distribute must carry the PhysX notice (`PHYSX-LICENSE.md`). The editor ships `PHYSX-LICENSE.txt` next to exported games for you.
- **Alembic and Imath** (hair importer, editor builds only) are BSD-3-Clause. Their notice (`ALEMBIC-LICENSE.md`) is copied next to the editor. Exported games need nothing extra.

The complete list of every component and license is in the [third-party licenses](https://github.com/Diginaat/godot/blob/godot-diginaat-main/THIRD_PARTY_LICENSES.md).

## Where things live in the source

| Folder | Contents |
| --- | --- |
| `godot_physx_server_3d.*` | The `PhysicsServer3D` implementation. Owns the PhysX foundation, CPU dispatcher and CUDA context |
| `objects/`, `shapes/`, `spaces/`, `joints/` | Bodies, areas, GPU fluid, GPU cloth and soft bodies. Collision shapes and mesh cooking. The scene wrapper and area overrides. All joint types |
| `cloth/` | The CPU cloth solver and `PhysXSkinnedCloth3D` with its compute-shader solver (no PhysX needed) |
| `nodes/`, `particles/` | The fluid, granular, cloth and chunk nodes, and the MPM compute solvers |
| `vehicle/`, `water/` | Vehicles and wheels. Water, buoyancy, boats, wakes and spray |
| `flow/`, `blast/` | NVIDIA Flow and Blast. Optional, gated on `flow_sdk=` and `blast_sdk=` |
| `groom/`, `sky/` | Hair, and the sky atmosphere with clouds and aerial perspective |
| `editor/` | Gizmos, the Blast fracture dialog, cloth painting and other editor tools |

All classes are listed in [[PhysX Class Index]]. See also [[PhysX Limitations and FAQ]].
