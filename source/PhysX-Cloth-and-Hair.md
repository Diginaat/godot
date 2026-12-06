# PhysX: Cloth, Soft Bodies and Hair

Four tools for things that bend and flow: a cloth patch, clothing on characters, soft blobs, and strand-based hair.

## PhysXCloth3D: a cloth patch

A flag, curtain, banner or tarp. Make it from a generated grid or your own triangle mesh. It is simulated and drawn as an `ArrayMesh` with a
normal `material_override`.

| `simulation_mode` | How | Needs |
| --- | --- | --- |
| **GPU** | PhysX deformable surface on CUDA. High vertex counts, proper draping, two-way contact with rigid bodies | `physx_gpu=yes` and a CUDA device |
| **CPU** | A built-in solver. Collision through physics queries, works with any physics engine | Nothing |
| **Auto** (default) | GPU when it can, else CPU, transparently | |

`is_gpu_accelerated()` tells you which ran.

- **Pinning:** `pin_mode` (an edge, the corners, or `pinned_vertices`), or attach the pins to a moving `Node3D` with `anchor_path`.
- **Wind:** an assigned `wind_area` (`Area3D`) plus a constant `wind` vector. `drag`, `lift` and `wind_turbulence` shape the response.
  Turn on `use_global_wind` to follow the [[Weather and Wind|world wind]].
- The node has a gizmo: the rest-grid outline with size handles, a marker on each pin, and a wind arrow.
- **Limits:** self-collision is off (it can pass through itself), and tearing is not implemented.

## PhysXSkinnedCloth3D: clothing on a character

A robe, cape or skirt that follows the animation and also swings and drapes on its own.

1. Point `mesh_instance_path` at the skinned `MeshInstance3D` (needs a `Skin` and a `Skeleton3D`) and pick the `surface`. That surface becomes
   the cloth. The source mesh is hidden and drawn from the simulated positions.
2. Decide how freely each vertex may move. Each vertex has a **max distance** from where the animation puts it: `0` follows exactly (shoulders,
   waistband), larger values swing (a hem, a cape tail).
3. Paint it: select the node and press **Paint Cloth**. The garment shows as a heat map. Drag to paint, `Shift` toward 0, `Ctrl` to smooth.
   Or use vertex colors (`use_vertex_color`), or let `pin_height` and `max_distance` ramp it from the waist down.

**Collision with the body.** Run **Skeleton3D > Create Physical Skeleton**, and every capsule, sphere or box on the `PhysicalBone3D`s becomes a
collider (the bones do not have to simulate). Without it, capsules are placed automatically between hips, spine, legs and arms. Add your own
with `set_body_capsules()` (a held shield, say). Collisions are swept across substeps so fast limbs do not pass through. Self-collision is opt-in.

### Drawing and running it

- It runs on **compute shaders** (no CUDA, any GPU the renderer supports), **only in a running game**, and after the animation each frame (`process_priority` 100).
- By default the cloth is drawn with a built-in material that takes the source material's albedo texture, albedo color and roughness.
- To draw it your own way (your character shader, normal maps, vertex colors), set **`render_material`** to a `ShaderMaterial` whose shader places the vertices from the simulation. `CUSTOM0.x` is the vertex's particle, and the cloth sets `cloth_positions`,
  `cloth_normals`, `texture_width` and `normal_sign` on it. The class reference has a `vertex()` to start from. UV, UV2, COLOR, TANGENT and CUSTOM1 to 3 come along.
- Each build draws with its own copy of the material, so one material can be shared by several garments.
- A build (on entering the tree, `rebuild()`, or a new `mesh_instance_path`) prepares the garment on the CPU. The demo's 2,048-particle skirt takes about 9 ms. Shaders compile once per run.
- A script that draws the garment itself can use `get_render_instance()` and `get_vertex_particles()`.
- `animation_drive` pulls the cloth back toward its authored shape (useful for long robes).

## Soft bodies: the stock SoftBody3D

The stock `SoftBody3D` works on this backend with no extra node. Its gizmo for pinning vertices and its inspector all apply.

| Path | How | Notes |
| --- | --- | --- |
| **GPU** | A PhysX deformable volume (tetrahedral FEM) on CUDA | Soft bodies collide with **each other** (firmly under TGS) |
| **CPU** | The same solver as CPU cloth | `pressure_coefficient > 0` keeps a closed mesh from collapsing. No body-to-body collision (same as Jolt and Godot Physics) |

`physics/physx_3d/soft_body/mode` picks `Auto` (default, decided per body), `CPU` or `GPU`. Override one body with node metadata
`physx_soft_mode` = `"cpu"` or `"gpu"`.

## PhysXGroom3D: hair and fur (experimental)

> **Experimental.** Its look, settings, simulation and cost may still change.

Real strands, from the **Alembic (`.abc`) grooms** that Blender, Houdini and Maya export, the kind Unreal Engine imports.

**Quick start:** drop an `.abc` file into the project (it imports as a `PhysXGroom`), add a `PhysXGroom3D`, and set its `groom`. On a character,
put it under a `BoneAttachment3D` on the head bone. Grooms must be in meters and life size for gravity and wind to look right.

- **Self-shadowing is baked at import** (13 to 20 seconds for a full head), so hair is dark inside and bright on the surface at no cost per frame.
- **Two ways to draw it** (`render_mode`):

| Mode | Look | GPU cost (head, 720p) | Use for |
| --- | --- | --- | --- |
| **Mesh** (default) | A ribbon per strand. Works in every renderer | 0.7 to 1.4 ms | Mobile, VR, and when cheap matters. Pair with TAA, SMAA or FXAA |
| **Screen Space** | Exact share of every pixel, no anti-aliasing needed | 1.8 to 3.0 ms close up | Forward+ when you want the smoothest hair |

- **Two shading models:** **Kajiya-Kay** (stylized, bright, crisp highlight) and **Marschner** (realistic, soft sheen, glow through backlit hair).
- **Simulation:** every strand moves on the GPU (`simulate`, on by default). `gravity_scale`, `wind` or `wind_area`, `stiffness`, `bend_stiffness`
  and `damping` shape it. Strands stay off a head sphere (`collide_with_head`) and off capsules and spheres in `colliders`, including a
  skeleton's physical bones. About 0.16 ms for 11,000 strands.
- **Distance LOD:** far heads draw fewer, wider strands. `lod_bias` keeps more, `max_strands` caps them.
- **Lights only stop at the head if their shadows are on.**
- **Limits:** strands collide only with capsules and spheres (up to 16), not with each other. In VR use Mesh mode.
- Needs the Alembic importer in the editor (`--alembic` build option). Exported games do not need it.
