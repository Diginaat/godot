# PhysX Module

The PhysX module adds NVIDIA **PhysX 5** to the engine as a full 3D physics backend, with optional **CUDA GPU dynamics**. On top of normal physics it brings
fluids, sand, smoke and fire, cloth, hair, destruction, vehicles, water, boats, active ragdolls and a set of camera and lighting effects.

This section has **eleven pages**. Start here for the big picture, then open the page for what you need.

## PhysX module by Wild Ox Studios

<img src="images/credits/wild-ox-studios.jpg" alt="Wild Ox Studios logo" width="80" align="left">

The PhysX 5 module (`modules/godot_physx`) is made by **Wild Ox Studios** ([uno1982](https://github.com/uno1982) on GitHub).
This fork only vendors and adapts it. All the PhysX work is theirs.

- **YouTube:** [Wild Ox Studios](https://www.youtube.com/@WildOxStudios), for videos of the module in action.
- **Module source:** [uno1982/godot](https://github.com/uno1982/godot/tree/feature/physx5-module) (`feature/physx5-module`)
- **Example project:** [uno1982/godot-physx-example](https://github.com/uno1982/godot-physx-example), demo scenes and benchmarks for the module.

<br clear="left">

Every topic page ends with a **Full reference**: each class's properties, methods, signals and constants, with defaults. Some pages also have a **Deep dive** section with the details that do not fit a table.

## The PhysX pages

| Page | What is in it |
| --- | --- |
| [[PhysX Setup and Settings]] | Turn it on, GPU or CPU, project settings, exporting a game, building, determinism, Optimize Shaders |
| [[PhysX Fluids and Granular]] | `PhysXParticleFluid3D` (PBD and MPM, three render modes), `PhysXGranular3D` sand and snow |
| [[PhysX Smoke and Fire]] | `PhysXFlow3D` (NVIDIA Flow), emitters, combustion, light in gas |
| [[PhysX Cloth and Hair]] | `PhysXCloth3D`, `PhysXSkinnedCloth3D`, GPU soft bodies, `PhysXGroom3D` hair (experimental) |
| [[PhysX Destruction and Debris]] | `PhysXDestructible3D` with Blast and the fracture tool, `PhysXChunkEmitter3D` |
| [[PhysX Vehicles]] | `PhysXVehicle3D`, `PhysXMotorcycle3D`, `PhysXTank3D`, engines and gearboxes |
| [[PhysX Water and Boats]] | `PhysXWaterSurface3D`, buoyancy, boats, wakes and spray |
| [[PhysX Ragdolls and Joints]] | Active ragdolls with joint drives, joint notes |
| [[PhysX Visual Effects]] | Lens dirt and flare, light shafts, sky and day/night, mirrors, `PXTGI3D` (experimental) |
| [[PhysX Limitations and FAQ]] | Known limits, VR, which engine to pick, FAQ |
| [[PhysX Class Index]] | Every class the module documents, with a one-line description and the page that explains it |

## Turn it on

Project Settings > Physics > 3D > Physics Engine = **PhysX**. Every standard 3D physics node keeps working. GPU dynamics start automatically on a CUDA GPU. The log shows
`PhysX 5.10.0 initialized [GPU]`. Without CUDA it runs on the CPU. More in [[PhysX Setup and Settings]].

## When to choose PhysX

| You need | Choose |
| --- | --- |
| Thousands of rigid bodies | PhysX GPU |
| Fluids, cloth, destruction, vehicles with engines, water, boats, Flow smoke | PhysX (nothing else in the engine does these) |
| Deterministic lockstep multiplayer | Jolt |
| A small game with a few bodies | Stock Jolt or GodotPhysics is fine |

## Speed (ms per physics tick, lower is better)

| Preset | Stock Jolt | Stock GodotPhysics3D | PhysX GPU | PhysX CPU |
| --- | --- | --- | --- | --- |
| 2k boxes | 0.98 | 5.30 | 2.07 | 0.73 |
| 8k mixed shapes | 12.6 | 58.3 | 4.87 | 5.93 |
| 30k bodies | 67.8 | 375 | 24.7 | 36.7 |

Small scenes can be faster on the CPU. The GPU wins as the count grows.

## Everything the module adds, at a glance

| Node or feature | What for | Page |
| --- | --- | --- |
| GPU rigid-body dynamics | Thousands of bodies, automatic CPU fallback | Setup |
| `PhysXParticleFluid3D` | Liquid with foam and a surface (particles, mesh or screen space) | Fluids |
| `PhysXGranular3D` | Sand, gravel and snow | Fluids |
| `PhysXFlow3D`, `PhysXFlowEmitter3D`, `PhysXFlowPointEmitter3D` | Smoke, fire and dust with real combustion | Flow |
| `PhysXGas3D` | Smoke and fire | Flow |
| `PhysXCloth3D` | Flags, curtains, banners | Cloth |
| `PhysXSkinnedCloth3D` | Capes, robes and skirts on characters | Cloth |
| GPU soft bodies | The stock `SoftBody3D` on the GPU | Cloth |
| `PhysXGroom3D` (**experimental**) | Strand hair and fur from Alembic grooms | Cloth |
| `PhysXDestructible3D` | Runtime mesh fracture (NVIDIA Blast) and the **Fracture with Blast...** tool | Destruction |
| `PhysXChunkEmitter3D` | Impact debris and bursts of real bodies | Destruction |
| `PhysXVehicle3D`, `PhysXMotorcycle3D`, `PhysXTank3D` | Vehicles with engine, clutch, gearbox and slip-based tires | Vehicles |
| `PhysXWaterSurface3D` | FFT ocean, ripples, beaches, endless sea | Water |
| `PhysXBuoyancy3D`, `PhysXBoat3D`, `PhysXWaterWake3D`, `PhysXWaterSpray3D` | Floating, driving and wakes | Water |
| Active ragdoll joint drives | A ragdoll that follows an animation | Ragdolls |
| `PhysXLensDirt3D`, `PhysXLensFlare3D`, `PhysXLightShafts3D` | Camera effects | Visual Effects |
| `PhysXSkyAtmosphere3D` | Physically based sky, clouds, day and night | Visual Effects |
| `PhysXMirror3D` | A flat mirror with the real render | Visual Effects |
| `PXTGI3D` (**experimental**) | Real-time bounce light with nothing to bake | Visual Effects |
| Optimize Shaders | Merges duplicate shaders in a project | Setup |

Wind from [[Weather and Wind]] moves cloth (`PhysXCloth3D.use_global_wind`).

## Good to know

- **Experimental:** `PXTGI3D` and `PhysXGroom3D`. PhysX GPU on **Linux** is unverified upstream.
- Exported Windows games get the PhysX, Blast and Flow DLLs automatically (`native_runtime/include_physx_libraries`).
- Try the demo scenes in [godot-physx-example](https://github.com/uno1982/godot-physx-example). `cpu/` works everywhere, `gpu/` needs CUDA, `flow/` needs Flow (included in release editors).
- The module's own full documentation is `modules/godot_physx/README.md` in the repository.
