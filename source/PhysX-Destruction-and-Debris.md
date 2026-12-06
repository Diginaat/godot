# PhysX: Destruction and Debris

## PhysXDestructible3D: things that break

Real **runtime mesh fracture**, powered by NVIDIA Blast (needs the `blast_sdk` build, which the release editors include).

### Make one

1. Right-click a `MeshInstance3D` in the Scene dock (or a mesh file in the FileSystem dock).
2. Choose **Fracture with Blast...**. A live dialog opens in the viewport.
3. Pick a pattern, tune it, drag **Explode** to pull the pieces apart and see their shapes.
4. Press Accept. The node is replaced by a `PhysXDestructible3D`.

| Fracture pattern | Look |
| --- | --- |
| **Voronoi** (default) | Random cells, like shattered stone |
| **Slicing** | Brick-like, evenly spaced planes per axis |
| **Cutout** | A grayscale pattern texture extruded through the mesh. Glass or tile-style breaks. The cracks must reach the image edge |

The same pipeline works from script as `PhysXBlastAuthoring.fracture_mesh()`.

### Materials and assets

- Each piece keeps the source mesh's UVs and normals through the cuts, and has tangents for normal maps. Every piece draws its own surface's material (the dialog uses the `MeshInstance3D`'s surface override materials where it has them).
- `material_override` replaces all materials. **`interior_material`** gives the cut faces their own look: rock inside a painted wall, splinters inside a plank. Cut-face UVs are 1 UV per unit, so `uv1_scale` sets the tiling.
- The result is stored in a **`PhysXBlastAsset`** resource. It also stores each piece's collision hull, so a break does not cook hulls on the main thread. An older asset shows a warning and has a **Cook Hulls** button in the Inspector. An asset saved before UVs were kept still works, flat-shaded: fracture the mesh again.
- **Fracturing runs in the background.** The dialog shows which of its six stages it is on, with a **Stop** button. From script use `PhysXBlastAuthoring.fracture_mesh_async()`, which returns a **`PhysXBlastFractureTask`**. A detailed mesh takes seconds, mostly cleaning the mesh up first (Godot's `SphereMesh` and `TorusMesh` repeat vertices along their UV seams).

### How it behaves

- While intact, it renders and collides as the whole mesh.
- `apply_radial_damage(world_position, damage, min_radius, max_radius)` breaks it (an explosion, a weapon hit).
- A break splits it into connected pieces. What is still held together moves as one body, so a small hit chips a few chunks and the rest stands.
- `dynamic = true`: the intact object falls and collides like a rigid body, and breaks from a hard enough impact (`impact_strength`,
  `impact_damage_scale`). `dynamic = false` (default) is a fixed prop that only breaks from `apply_radial_damage()`.
- **`anchor`** decides what stays put on a fixed prop:

| Anchor | Keeps | Good for |
| --- | --- | --- |
| **Framed** (default) | Any piece touching the bottom, top, left or right edge | Walls in a building, doors, windows |
| **Grounded** | Only pieces touching the bottom | Free-standing walls and pillars |
| **None** | Nothing: everything falls at the first break | |

- `mass` is computed from the mesh volume (turn off `auto_mass` to override) and shared across pieces by volume.
- Debris below `kill_y` is removed for good.
- Every surface is fractured, and each piece keeps its own surface's material.
- Set `gi_mode` to Dynamic only when needed: a fracture can spawn many pieces at once.
- Blast chunks do not take part in [[PhysX Visual Effects|PXTGI]] bounce light yet.

## PhysXChunkEmitter3D: debris and bursts

Call `spawn_at(position, direction)`, usually from a ray cast hit, and a burst of small rigid-body chunks flies out, bounces and settles.
They are **real physics bodies**, not a particle effect, so they land on slopes and pile up. Drawn as one `MultiMesh`.

**Use it for:** impact debris ("shoot the ground and chunks fly"), an exploding crate (`spread_degrees = 180` scatters in every direction), a
rockslide (`emitting` and `emission_rate` for a stream), confetti that collides.

| Property | Meaning |
| --- | --- |
| `chunk_count` | How many per burst |
| `chunk_shape`, `chunk_mesh` | Box or sphere chunks, or any mesh |
| `max_active` | A hard budget. Past it, the oldest chunks are freed |
| `lifetime` | Recycle a chunk after this long, so nothing lingers |

It talks to `PhysicsServer3D` generically, so it works on any backend. On the PhysX GPU path a high `chunk_count` is affordable, because the
whole space runs on the GPU. Lower the numbers on the CPU path.
