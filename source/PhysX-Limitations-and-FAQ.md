# PhysX: Limitations and FAQ

## Which physics engine should I pick?

| Situation | Pick |
| --- | --- |
| A normal game with modest physics, CPU only | Jolt (also in this fork) |
| Deterministic lockstep multiplayer | Jolt |
| Thousands of rigid bodies | PhysX GPU |
| Fluid, granular, Flow smoke, cloth, hair, Blast destruction, vehicles with engines, water | PhysX |
| You might switch engines later | Stock `VehicleBody3D` and stock nodes. Use module nodes only where you need them |

## Platform notes

- **GPU dynamics** needs an NVIDIA GPU with CUDA. Everything else has a fallback.
- **PhysX GPU on Linux** is unverified upstream.
- **Flow** does not build on macOS.
- **Android** is arm64, CPU only.
- **Experimental:** `PXTGI3D` and `PhysXGroom3D` (hair).

## Known limitations

- **Bounce between two bouncy bodies.** Godot and Jolt add the two bounce values. PhysX can only pick one, so this backend uses the larger one. Exact when one side is 0 (a ball on an
  ordinary floor), but two bouncy bodies bounce less than the sum.
- **Concave (trimesh) shapes** are static and kinematic only. They collide on front faces unless `backface_collision` is on, which doubles their memory.
- **HeightMapShape3D** works, quantized to 16 bits over its height range. Static and kinematic only.
- **Node scale** is baked into the shape. Box, convex, trimesh and height field support non-uniform scale. **Sphere and capsule are uniform-only** (a warning prints once).
- **Cylinders** are approximated by a 16-sided prism.
- **Area-to-area detection** works but costs real per-step work, because PhysX never reports trigger-trigger pairs. Turn `monitoring` off on areas that do not need it.
- **Joint chains** under constant force drift with the default solver (see [[PhysX Ragdolls and Joints]]).
- **Cloth:** `PhysXCloth3D` self-collision is off and tearing is not implemented.
- **Hair:** collides only with up to 16 capsules and spheres. Not with itself.
- **Vehicles:** `Area3D` does not detect them yet.
- **Not yet implemented:** articulations (`PxArticulation`), per-actor solver iteration counts, PhysX collision groups, joint softness, bias and restitution.

## Internal classes

The module also registers a few **test helpers** (`GodotPhysXVehicleProbe`, `GodotPhysXMotorcycleProbe`, `GodotPhysXTankProbe`, `GodotPhysXBlastProbe` and `WaterRippleProbe`). They are bridges for its regression tests. You do not need them in a game. See [[PhysX Class Index]].

## VR and XR

These are computed once with the combined camera, so they are **wrong in a headset**: `PXTGI3D` and Screen Space hair (use Mesh hair in VR). The light shafts, lens effects, Flow gas
and screen-space fluid are drawn correctly per eye.

## FAQ

**Do I have to change my code?** No. Switch the engine in Project Settings and your standard physics nodes keep working.

**Can I use the module nodes with Jolt?** Some work on any backend: `PhysXChunkEmitter3D`, the boat nodes and `PhysXCloth3D` in CPU mode. Others need PhysX.

**Why does my fluid not show in the editor?** The GPU simulation does not run in the editor. Press Play.

**Why is the GPU slower than the CPU in my small scene?** Every step waits for the GPU, so tiny scenes can be faster on the CPU. Turn off `gpu_dynamics` to compare.

**Where do I find demo scenes?** [godot-physx-example](https://github.com/uno1982/godot-physx-example). See [[PhysX Physics]] for credits and links.
