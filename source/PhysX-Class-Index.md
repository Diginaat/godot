# PhysX: Class Index

Every class the PhysX module documents, with the one-line description from the module's own class reference, and the page that explains it. The same descriptions appear in the editor's built-in help (press F1 and search for the class name).

The module documents **39 classes**.

## Backend

| Class | Inherits | What it is | Page |
| --- | --- | --- | --- |
| `PhysX` | `Object` | Script access to the PhysX physics backend: GPU queries and active-ragdoll joint drives. | [[PhysX Setup and Settings]] |
| `PhysXShaderOptimizer` | `RefCounted` | Finds the shaders a project's materials use that could be one shader, and merges them (the editor's Project > Tools > Optimize Shaders), provided by the PhysX module. | [[PhysX Setup and Settings]] |

## Fluids

| Class | Inherits | What it is | Page |
| --- | --- | --- | --- |
| `PhysXGranular3D` | `PhysXParticleFluid3D` | A GPU granular volume simulated by the PhysX physics backend -- sand, gravel or snow. | [[PhysX Fluids and Granular]] |
| `PhysXParticleFluid3D` | `GeometryInstance3D` | A GPU position-based fluid simulated by the PhysX physics backend. | [[PhysX Fluids and Granular]] |

## Smoke and fire

| Class | Inherits | What it is | Page |
| --- | --- | --- | --- |
| `PhysXFlow3D` | `Node3D` | NVIDIA Flow smoke, fire and dust, provided by the PhysX module. | [[PhysX Smoke and Fire]] |
| `PhysXFlowEmitter3D` | `Node3D` | A source of smoke, heat and fuel for a `PhysXFlow3D`, or a solid in it. | [[PhysX Smoke and Fire]] |
| `PhysXFlowPointEmitter3D` | `Node3D` | A cloud of points that feed smoke, heat and fuel into a `PhysXFlow3D`. | [[PhysX Smoke and Fire]] |

## Cloth and hair

| Class | Inherits | What it is | Page |
| --- | --- | --- | --- |
| `PhysXCloth3D` | `GeometryInstance3D` | A simulated cloth patch, provided by the PhysX module. | [[PhysX Cloth and Hair]] |
| `PhysXGroom` | `Resource` | Hair strands, drawn by a `PhysXGroom3D`. | [[PhysX Cloth and Hair]] |
| `PhysXGroom3D` | `GeometryInstance3D` | Draws hair strands: a `PhysXGroom`. | [[PhysX Cloth and Hair]] |
| `PhysXSkinnedCloth3D` | `Node3D` | Cloth on a region of a character's skinned mesh -- a robe, cape or skirt that moves with the animation and swings and drapes on its own. | [[PhysX Cloth and Hair]] |

## Destruction

| Class | Inherits | What it is | Page |
| --- | --- | --- | --- |
| `PhysXBlastAsset` | `Resource` | A fractured mesh, ready to drive a `PhysXDestructible3D`. | [[PhysX Destruction and Debris]] |
| `PhysXBlastAuthoring` | `RefCounted` | Script-callable Blast fracture authoring: turns a `Mesh` into a `PhysXBlastAsset` at runtime or in headless tool scripts. | [[PhysX Destruction and Debris]] |
| `PhysXBlastFractureTask` | `RefCounted` | A Blast fracture running in the background. | [[PhysX Destruction and Debris]] |
| `PhysXChunkEmitter3D` | `GeometryInstance3D` | A general-purpose burst of small rigid-body chunks, provided by the PhysX module. | [[PhysX Destruction and Debris]] |
| `PhysXDestructible3D` | `Node3D` | A mesh that fractures into real rigid-body debris at runtime, provided by the PhysX module's NvBlast integration. | [[PhysX Destruction and Debris]] |

## Vehicles

| Class | Inherits | What it is | Page |
| --- | --- | --- | --- |
| `PhysXMotorcycle3D` | `Node3D` | A PhysX-specific 2-wheel vehicle (motorcycle-style), powered by PxVehicle2 -- the same real per-wheel suspension/tire/drivetrain composition `PhysXVehicle3D` offers for 4 wheels, ported to a 2-wheel layout `PhysXVehicle3D` itself can't represent. | [[PhysX Vehicles]] |
| `PhysXTank3D` | `Node3D` | A PhysX-specific tracked (tank-style) vehicle, powered by PxVehicle2 -- the same real per-wheel suspension/tire/drivetrain composition `PhysXVehicle3D` and `PhysXMotorcycle3D` offer, driven entirely by skid-steer instead of a throttle+steer pair. | [[PhysX Vehicles]] |
| `PhysXVehicle3D` | `Node3D` | A PhysX-specific 4-wheel vehicle, powered by PxVehicle2 -- an alternative to the stock, backend-agnostic `VehicleBody3D`, not a replacement for it. | [[PhysX Vehicles]] |
| `PhysXVehicleWheel3D` | `Node3D` | One wheel of a `PhysXVehicle3D` or `PhysXMotorcycle3D`. Add exactly 4 as children of a `PhysXVehicle3D`, or 2 of a `PhysXMotorcycle3D`, the same way `VehicleWheel3D` children work on a `VehicleBody3D`. | [[PhysX Vehicles]] |

## Water and boats

| Class | Inherits | What it is | Page |
| --- | --- | --- | --- |
| `PhysXBoat3D` | `Node3D` | Drives its parent `RigidBody3D` as a powered boat. | [[PhysX Water and Boats]] |
| `PhysXBuoyancy3D` | `Node3D` | Floats its parent `RigidBody3D` on a `PhysXWaterSurface3D`. | [[PhysX Water and Boats]] |
| `PhysXWaterSpray3D` | `Node3D` | Drives `GPUParticles3D` spray from a hull moving through a `PhysXWaterSurface3D`. | [[PhysX Water and Boats]] |
| `PhysXWaterSurface3D` | `Node3D` | A real animated water surface: a GPU FFT ocean spectrum layer plus a local ripple layer that bodies can disturb, rendered as a displaced mesh. | [[PhysX Water and Boats]] |
| `PhysXWaterWake3D` | `Node3D` | The wake and foam a `RigidBody3D` leaves on a `PhysXWaterSurface3D` as it moves. | [[PhysX Water and Boats]] |

## Camera, sky and lighting

| Class | Inherits | What it is | Page |
| --- | --- | --- | --- |
| `PXTGI3D` | `Node3D` | Real-time global illumination traced against the physics shapes (PXTGI), provided by the PhysX module. | [[PhysX Visual Effects]] |
| `PXTGIEmissionMeter` | `RefCounted` | Measures how brightly materials glow and what share of light they reflect, for `PXTGI3D`'s `pxtgi_emission` and `pxtgi_albedo` tags. | [[PhysX Visual Effects]] |
| `PhysXLensDirt3D` | `Node3D` | Lens dirt lit by the frame's bright light, provided by the PhysX module. | [[PhysX Visual Effects]] |
| `PhysXLensFlare3D` | `Node3D` | A camera lens flare from the frame's bright light, provided by the PhysX module. | [[PhysX Visual Effects]] |
| `PhysXLensFlareSettings` | `Resource` | How a `PhysXLensFlare3D` looks, provided by the PhysX module. | [[PhysX Visual Effects]] |
| `PhysXLightShafts3D` | `Node3D` | Screen-space light shafts (god rays) from a `DirectionalLight3D`, provided by the PhysX module. | [[PhysX Visual Effects]] |
| `PhysXMirror3D` | `Node3D` | A flat mirror drawn by a scene capture, provided by the PhysX module. | [[PhysX Visual Effects]] |
| `PhysXSkyAtmosphere3D` | `Node3D` | A physically based sky with a day and night cycle, a moon, stars and a cheap cloud layer. | [[PhysX Visual Effects]] |

## Rendering helper for Flow

| Class | Inherits | What it is | Page |
| --- | --- | --- | --- |
| `PhysXFlowRenderEffect` | `CompositorEffect` | Draws every `PhysXFlow3D` into the frame. |  |

## Internal test helpers

| Class | Inherits | What it is | Page |
| --- | --- | --- | --- |
| `GodotPhysXBlastProbe` | `RefCounted` | Internal test bridge for NVIDIA Blast runtime fracture. |  |
| `GodotPhysXMotorcycleProbe` | `RefCounted` | Internal test bridge for a PhysX two-wheel vehicle. |  |
| `GodotPhysXTankProbe` | `RefCounted` | Internal test bridge for a PhysX tracked vehicle. |  |
| `GodotPhysXVehicleProbe` | `RefCounted` | Internal test bridge for a PhysX four-wheel vehicle. |  |
| `WaterRippleProbe` | `RefCounted` | Internal test bridge for the GPU water solver. |  |

The **internal test helpers** are bridges the module's own regression tests use. You do not need them in a game.
