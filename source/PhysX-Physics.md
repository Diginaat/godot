# PhysX Physics

The PhysX 5 module (`modules/godot_physx`) is made by **Wild Ox Studios** ([uno1982](https://github.com/uno1982)). The fork
vendors and adapts it. It is an NVIDIA PhysX 5 physics server with optional CUDA GPU dynamics.

## PhysX module by Wild Ox Studios

<img src="images/credits/wild-ox-studios.jpg" alt="Wild Ox Studios logo" width="80" align="left">

The PhysX 5 module (`modules/godot_physx`) is made by **Wild Ox Studios** ([uno1982](https://github.com/uno1982) on GitHub).
This fork only vendors and adapts it. All the PhysX work is theirs.

- **YouTube:** [Wild Ox Studios](https://www.youtube.com/@WildOxStudios), for videos of the module in action.
- **Module source:** [uno1982/godot](https://github.com/uno1982/godot/tree/feature/physx5-module) (`feature/physx5-module`)
- **Example project:** [uno1982/godot-physx-example](https://github.com/uno1982/godot-physx-example), demo scenes and benchmarks for the module.

<br clear="left">

## Turn it on

Project Settings > Physics > 3D > Physics Engine = **PhysX**. Every standard 3D physics node keeps working. GPU dynamics start
automatically on a CUDA GPU. The log shows `PhysX 5.10.0 initialized [GPU]`. Without CUDA it runs on the CPU.

## When to choose PhysX

| You need | Choose |
| --- | --- |
| Thousands of rigid bodies | PhysX GPU |
| Fluids, cloth, destruction, vehicles, water, boats | PhysX (nothing else in the engine does these) |
| A small game with a few bodies | Stock Jolt or GodotPhysics is fine |

## Speed (ms per physics tick, lower is better)

| Preset | Stock Jolt | Stock GodotPhysics3D | PhysX GPU | PhysX CPU |
| --- | --- | --- | --- | --- |
| 2k boxes | 0.98 | 5.30 | 2.07 | 0.73 |
| 8k mixed shapes | 12.6 | 58.3 | 4.87 | 5.93 |
| 30k bodies | 67.8 | 375 | 24.7 | 36.7 |

Small scenes can be faster on the CPU. The GPU wins as the count grows.

## What it adds

| Node | What for |
| --- | --- |
| `PhysXParticleFluid3D` | GPU fluid with surface meshing |
| `PhysXGranular3D` | Sand and snow |
| `PhysXGas3D` | Smoke and fire |
| `PhysXCloth3D`, `PhysXSkinnedCloth3D` | Cloth, also on animated characters, with wind |
| GPU soft bodies | The stock `SoftBody3D` runs on the GPU |
| `PhysXDestructible3D` | Runtime mesh fracture with NVIDIA Blast. Right-click a mesh and choose **Fracture with Blast...** |
| `PhysXChunkEmitter3D` | Debris |
| `PhysXFlow3D`, `PhysXFlowEmitter3D` | NVIDIA Flow sparse-grid smoke, fire and dust |
| `PhysXVehicle3D`, `PhysXMotorcycle3D`, `PhysXTank3D` | Vehicles with engine drives |
| `PhysXWaterSurface3D` | FFT ocean, caustics |
| `PhysXBuoyancy3D`, `PhysXBoat3D` | Floating, boats, wakes and spray |
| Active ragdolls | Joint drives pull a ragdoll toward an animated pose |
| `PhysXLensDirt3D`, `PhysXLensFlare3D`, `PhysXLightShafts3D` | Camera effects |
| `PXTGI3D` (**experimental**) | Global illumination from the module, with emissive surfaces as lights |

Wind from [[Weather and Wind]] moves cloth (`PhysXCloth3D.use_global_wind`).

## Good to know

- **Experimental:** `PXTGI3D`. PhysX GPU on **Linux** is unverified upstream.
- Exported Windows games get the PhysX, Blast and Flow DLLs automatically (`native_runtime/include_physx_libraries`).
- Try the demo scenes in [godot-physx-example](https://github.com/uno1982/godot-physx-example). `cpu/` works everywhere, `gpu/` needs
  CUDA, `flow/` needs Flow (included in release editors).
- Full docs: `modules/godot_physx/README.md`.
