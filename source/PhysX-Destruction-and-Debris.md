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

<!-- physx-reference:start -->

## Full reference

Every property, method, signal and constant of the classes on this page, condensed from the PhysX module's own class reference (press F1 in the editor and search a class name for the complete text). The module and its class reference are by Wild Ox Studios (MIT license). Defaults are shown as the editor shows them.

### `PhysXDestructible3D`

Inherits `Node3D`. A mesh that fractures into real rigid-body debris at runtime, provided by the PhysX module's NvBlast integration.

Author one by right-clicking a `MeshInstance3D` in the Scene tree dock (or a `Mesh` resource in the FileSystem dock) and picking **Fracture with Blast...** -- a live in-viewport dialog lets you pick a fracture pattern and Accept replaces the node with a `PhysXDestructible3D` using the result, saved as a `blast_asset` resource next to the scene. Script-side authoring goes through `PhysXBlastAuthoring.fracture_mesh`, or `PhysXBlastAuthoring.fracture_mesh_async` to fracture in the background. While intact, it renders and collides as the whole unfractured mesh through one `PhysicsServer3D` body. `apply_radial_damage` breaks it explicitly -- an explosion, a weapon hit -- and each newly detached piece becomes its own real rigid body with a cooked convex collision hull, kicked outward from the damage origin at `shatter_speed`.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `anchor` | `PhysXDestructible3D.Anchor` | `0` | Only used when `dynamic` is `false`: which of the remaining pieces stay in place once the object breaks. Single-chunk debris always falls. |
| `asset_path` | `String` | `""` | Legacy loading path: a `.asset` file (raw `NvBlastAsset` bytes), paired with `chunks_path`. Prefer `blast_asset` for anything authored through the in-editor fracture dialog; |
| `auto_mass` | `bool` | `true` | When `true`, `mass` is recomputed from the intact mesh's real volume (times its node scale) every time the asset (re)loads, and shown read-only in the Inspector -- "here's what this object would actually weigh." Uncheck it for a true,... |
| `blast_asset` | `PhysXBlastAsset` |  | The fractured mesh data to use, saved by the in-editor fracture dialog (or `PhysXBlastAuthoring` directly). Preferred over `asset_path` / `chunks_path` when set. |
| `cast_shadow` | `PhysXDestructible3D.ShadowCastingSetting` | `1` | Shadow-casting behavior for every piece's render mesh, the same four settings as `GeometryInstance3D.cast_shadow`. Applies uniformly, intact or fractured -- changing it re-pushes to every already-existing piece immediately. |
| `chunks_path` | `String` | `""` | Legacy loading path: a `.chunks` text file (per-chunk render-mesh triangle soup), paired with `asset_path`. See `asset_path`'s own note. |
| `collision_layer` | `int` | `1` | Physics layers this object (intact or fractured) occupies, same meaning as `CollisionObject3D.collision_layer`. Applies to every body this class creates -- changing this after pieces already exist immediately updates all of them, the same... |
| `collision_mask` | `int` | `1` | Physics layers this object (intact or fractured) collides with, same meaning as `CollisionObject3D.collision_mask`. See `collision_layer`'s own note on when a change takes effect. |
| `dynamic` | `bool` | `false` | When `true`, the intact object is a real falling/colliding rigid body instead of a fixed prop, and a hard enough physical collision auto-fractures it (see `impact_strength` / `impact_damage_scale` / `impact_radius`). |
| `extra_cull_margin` | `float` | `0.0` | Widens the bounds used for frustum culling on every piece, the same as `GeometryInstance3D.extra_cull_margin`. Raise it if a fast-moving piece pops in/out of view near the screen edge. |
| `freeze_when_asleep` | `bool` | `false` | When `true`, this object's moving pieces become kinematic once all of them have settled and PhysX has put them to sleep (all at once, so freezing one doesn't disturb the others while they settle): each stays exactly where it landed and... |
| `gi_mode` | `PhysXDestructible3D.GIMode` | `1` | Controls VoxelGI baking for every piece's render mesh, the same two settings as `GeometryInstance3D.gi_mode`. Defaults to `GI_MODE_STATIC`, matching a plain `MeshInstance3D`'s default. |
| `health` | `float` | `1.0` | How much cumulative damage each bond in the fracture structure can absorb before it breaks -- see the class description's "How damage, health, and radius actually interact" section for the full picture. |
| `ignore_occlusion_culling` | `bool` | `false` | When `true`, every piece is exempt from occlusion culling, the same as `GeometryInstance3D.ignore_occlusion_culling`. |
| `impact_damage_scale` | `float` | `1.0` | `dynamic`-only. Once a collision's impulse clears `impact_strength`, this scales how much extra damage the excess produces: `damage = (impulse - impact_strength) * impact_damage_scale` (before the `health` × 1.5 floor -- see... |
| `impact_radius` | `float` | `5.0` | `dynamic`-only. The `max_radius` passed to the auto-triggered `apply_radial_damage` call on a qualifying impact, centered on the contact point (`min_radius` is always `0` for this path -- full damage right at the contact, falling off to... |
| `impact_strength` | `float` | `5.0` | `dynamic`-only. The minimum contact impulse (roughly mass × velocity change, in Godot's physics units) that counts as an impact worth reacting to at all -- landing softly or a gentle bump below this is ignored entirely, no damage applied. |
| `interior_material` | `Material` |  | Material for the faces a fracture cut, the inside of the mesh. Without one they use `material_override` like the rest, or without that the first source surface's material. |
| `kill_y` | `float` | `-1000.0` | A piece (fractured debris, or the intact body itself if `dynamic`) whose world-space Y position falls below this is freed automatically. |
| `lod_bias` | `float` | `1.0` | Mesh LOD selection bias for every piece, the same as `GeometryInstance3D.lod_bias`. Higher values keep more detail at a distance. |
| `mass` | `float` | `1.0` | The whole intact object's mass, same meaning as `RigidBody3D.mass`. Read-only while `auto_mass` is on (see its own note). Once fractured, each piece gets a share of this proportional to its own volume -- a large remaining chunk and a tiny... |
| `material_overlay` | `Material` |  | A second material layered on top of every piece's render mesh, the same as `GeometryInstance3D.material_overlay` -- decals, damage overlays, and the like, without replacing the base material the way `material_override` does. |
| `material_override` | `Material` |  | Material applied to every piece's render mesh, intact or fractured, in place of the asset's `PhysXBlastAsset.surface_materials` (each source surface's own). |
| `piece_lifetime` | `float` | `0.0` | Seconds a moving piece lives after it breaks off before it's removed, so debris doesn't pile up forever. `0` (the default) keeps pieces until they pass `kill_y`. |
| `piece_shrink_time` | `float` | `0.0` | With a `piece_lifetime`, the last this-many seconds of a piece's life it shrinks to nothing instead of popping out of existence. |
| `shatter_speed` | `float` | `8.0` | Speed (m/s, before falloff) each newly detached piece is kicked away from the damage origin -- see `apply_radial_damage`'s own note on the exact direction/falloff shape. |
| `transparency` | `float` | `0.0` | Transparency of every piece's render mesh, 0.0 (opaque) to 1.0 (fully invisible) -- the same value `RenderingServer.instance_geometry_set_transparency` takes. |
| `visibility_range_begin` | `float` | `0.0` | Distance from the camera at which every piece starts being visible, the same as `GeometryInstance3D.visibility_range_begin`. `0.0` disables the near limit. |
| `visibility_range_begin_margin` | `float` | `0.0` | Fade transition distance for `visibility_range_begin`, the same as `GeometryInstance3D.visibility_range_begin_margin`. With `visibility_range_fade_mode` at `VISIBILITY_RANGE_FADE_DISABLED`, it is a hysteresis distance instead: pieces... |
| `visibility_range_end` | `float` | `0.0` | Distance from the camera beyond which every piece stops being visible, the same as `GeometryInstance3D.visibility_range_end`. `0.0` disables the far limit. |
| `visibility_range_end_margin` | `float` | `0.0` | Fade transition distance for `visibility_range_end`, the same as `GeometryInstance3D.visibility_range_end_margin`. See `visibility_range_begin_margin`'s own note. |
| `visibility_range_fade_mode` | `PhysXDestructible3D.VisibilityRangeFadeMode` | `0` | How pieces fade in/out at the edges of `visibility_range_begin`/`visibility_range_end`, the same as `GeometryInstance3D.visibility_range_fade_mode`. |

| Method | What it does |
| --- | --- |
| `apply_radial_damage(world_position: Vector3, damage: float, min_radius: float, max_radius: float) -> int` | Applies `damage` to every bond within `max_radius` of `world_position`, at full strength inside `min_radius` and falling off linearly to zero at `max_radius`. A bond breaks once its cumulative received damage reaches `health`; |
| `get_piece_chunk(index: int) -> int` | Returns which chunk of `blast_asset` the live piece at `index` (`0` to `get_piece_count` minus one) is. A piece that is several chunks still held together gives its lowest chunk. Returns `4294967295` for an index out of range. |
| `get_piece_count() -> int` | Returns how many pieces are live right now: `1` while intact (the chunk-0 placeholder), then one per still-simulating piece, dropping as debris passes `kill_y` or reaches its `piece_lifetime`. |
| `get_piece_transform(index: int) -> Transform3D` | Returns where the live piece at `index` (`0` to `get_piece_count` minus one) is in the world right now, as the physics simulates it, with the node's scale. Index `0` is the intact object until it breaks. |
| `is_fractured() -> bool` | Returns `true` once a hit has broken anything off this object. It stays `true` from then on, even after every piece is gone. See also `fractured`. |

| Signal | When it fires |
| --- | --- |
| `fractured(new_pieces: int)` | Emitted every time a hit breaks pieces off (the first break and each later one), with how many new pieces that hit made -- the same number `apply_radial_damage` returns, and also for breaks from... |

| Constant | Value | Meaning |
| --- | --- | --- |
| `GI_MODE_DISABLED` | 0 | Pieces aren't baked into GI, but still receive the indirect light and reflections of `VoxelGI` and SDFGI, as with `GeometryInstance3D.GI_MODE_DISABLED`. |
| `GI_MODE_STATIC` | 1 | Pieces are treated as static geometry for GI purposes, matching a plain `MeshInstance3D`'s default. The default for `gi_mode`. |
| `GI_MODE_DYNAMIC` | 2 | Pieces are tracked as dynamic objects by a `VoxelGI` as they move. See `gi_mode`'s own note on the cost tradeoff before enabling this broadly. |
| `SHADOW_CASTING_SETTING_OFF` | 0 | Pieces don't cast shadows. |
| `SHADOW_CASTING_SETTING_ON` | 1 | Pieces cast normal shadows. The default for `cast_shadow`. |
| `SHADOW_CASTING_SETTING_DOUBLE_SIDED` | 2 | Pieces cast shadows from both faces, as if double-sided, regardless of the mesh's actual winding. |
| `SHADOW_CASTING_SETTING_SHADOWS_ONLY` | 3 | Pieces are invisible themselves but still cast shadows. |
| `VISIBILITY_RANGE_FADE_DISABLED` | 0 | No fade -- pieces simply pop in/out at `visibility_range_begin`/`visibility_range_end`. The default for `visibility_range_fade_mode`. |
| `VISIBILITY_RANGE_FADE_SELF` | 1 | Each piece fades its own alpha in/out at the visibility range edges. |
| `VISIBILITY_RANGE_FADE_DEPENDENCIES` | 2 | As `GeometryInstance3D.VISIBILITY_RANGE_FADE_DEPENDENCIES`: the pieces don't fade themselves, the nodes whose `Node3D.visibility_parent` they are fade in. |
| `ANCHOR_FRAMED` | 0 | Pieces still touching the bottom, top, left or right edge stay in place; a piece cut free of all four falls. |
| `ANCHOR_GROUNDED` | 1 | Only pieces still touching the bottom stay in place. For a freestanding wall, a pillar, a statue or a fence: cut through, the upper part falls. |
| `ANCHOR_NONE` | 2 | Static only until the first break: every remaining piece then falls. |

### `PhysXBlastAsset`

Inherits `Resource`. A fractured mesh, ready to drive a `PhysXDestructible3D`.

Produced by the editor's **Fracture with Blast...** dialog (right-click a `MeshInstance3D` in the Scene tree dock or a `Mesh` in the FileSystem dock), or by `PhysXBlastAuthoring` for scripted or offline authoring, and saved as a normal `.tres`/`.res` file next to the scene. Assign it to a `PhysXDestructible3D`'s `PhysXDestructible3D.blast_asset` to use it -- there's nothing to configure on the asset itself once it's authored.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `asset_bytes` | `PackedByteArray` | `PackedByteArray()` | The raw NvBlast asset data (bond/chunk support-graph structure) -- a single relocatable memory block per NvBlast's own design, stored here as-is. Not meaningful to edit by hand. |
| `chunk_hulls` | `Array` | `[]` | Each chunk's collision hull, cooked ahead of time from its `chunk_points`: one `PackedByteArray` per chunk, empty where a chunk had too few points to cook. |
| `chunk_interior_starts` | `PackedInt32Array` | `PackedInt32Array()` | For each chunk, the index in its `chunk_points` where its interior (cut) faces start. The faces of the source mesh come first. Not meaningful to edit by hand. |
| `chunk_normals` | `Array` | `[]` | Per-chunk vertex normals, one `PackedVector3Array` per chunk, aligned with `chunk_points`. Empty in an asset fractured before these were kept: fracture the mesh again to get them. Not meaningful to edit by hand. |
| `chunk_points` | `Array` | `[]` | Per-chunk render-mesh triangle-soup positions, in the source mesh's local space -- one `PackedVector3Array` per chunk, index-matched to `asset_bytes`' own chunk indices. Not meaningful to edit by hand. |
| `chunk_surface_starts` | `Array` | `[]` | For each chunk, a `PackedInt32Array` with one entry per source surface: the index in its `chunk_points` where that surface's faces start, in surface order, before the interior faces (see `chunk_interior_starts`). |
| `chunk_uvs` | `Array` | `[]` | Per-chunk vertex UVs, one `PackedVector2Array` per chunk, aligned with `chunk_points`. Empty in an asset fractured before these were kept: fracture the mesh again to get them. Not meaningful to edit by hand. |
| `hull_format` | `String` | `""` | Which build cooked `chunk_hulls`: the PhysX version, followed by `gpu` when the hulls carry the data GPU dynamics needs (for example `PhysX 5.10.0 gpu`). A GPU build uses only hulls with that data; a CPU build uses either. |
| `surface_materials` | `Material[]` | `[]` | The source mesh's material for each of its surfaces, `null` where a surface had none. A `PhysXDestructible3D` draws each surface's faces with its material, and the cut faces with the first one unless `PhysXDestructible3D.interior_material`... |

| Method | What it does |
| --- | --- |
| `cook_hulls() -> int` | Cooks every chunk's collision hull with this build and stores it in `chunk_hulls`, with `hull_format`. The pieces and how they break stay the same. Fracturing already does this; |
| `get_chunk_count() -> int` | Returns how many chunks this asset has, including chunk `0` (the whole unfractured mesh) -- so this is always one more than the number of pieces a full fracture actually produces. |
| `get_hull_status() -> int` | Whether this build can use the stored hulls: `HULLS_COOKED` if so, `HULLS_NONE` if there are none, `HULLS_OUT_OF_DATE` if they were cooked by another PhysX version (or without the GPU data a GPU build needs), or don't match the chunks. |

| Constant | Value | Meaning |
| --- | --- | --- |
| `HULLS_NONE` | 0 | The asset has no stored hulls. |
| `HULLS_COOKED` | 1 | The stored hulls are usable by this build. |
| `HULLS_OUT_OF_DATE` | 2 | The stored hulls can't be used by this build (another PhysX version, missing GPU data, or not one per chunk); they're cooked at runtime instead. |

### `PhysXBlastAuthoring`

Inherits `RefCounted`. Script-callable Blast fracture authoring: turns a `Mesh` into a `PhysXBlastAsset` at runtime or in headless tool scripts.

Runs the same NVIDIA Blast authoring pipeline as the editor's in-viewport fracture dialog (the one behind right-clicking a `MeshInstance3D` in the Scene tree or a `Mesh` in the FileSystem dock), but callable from any script -- useful for batch asset generation, CI-authored test assets, or in-game procedural destruction authoring. Needs the module built with `blast_sdk=`. The result carries the cooked NvBlast asset plus the per-chunk render geometry; feed it to a `PhysXDestructible3D` via its `PhysXDestructible3D.blast_asset` property.

| Method | What it does |
| --- | --- |
| `fracture_mesh(mesh: Mesh, site_count: int, seed: int, pattern: int = 0, cutout_pattern: Texture2D = null) -> PhysXBlastAsset` | Fractures `mesh` and returns the finished `PhysXBlastAsset`, or a null reference on failure: a null mesh; a surface whose indices aren't whole triangles or point past its vertices, or a NaN or infinite vertex; |
| `fracture_mesh_async(mesh: Mesh, site_count: int, seed: int, pattern: int = 0, cutout_pattern: Texture2D = null) -> PhysXBlastFractureTask` | The same fracture as `fracture_mesh`, with the same result, on a worker thread: `mesh` and `cutout_pattern` are read before this returns, the rest runs in the background while the game or editor keeps running. |
| `get_last_error() -> String` | Why the last `fracture_mesh` call failed, the same text it printed as an error (for example "index 500 points past the mesh's 8 vertices."). Empty if it succeeded. |
| `get_last_warnings() -> PackedStringArray` | What the last `fracture_mesh` call warned about, the same text it printed as warnings: for example, that the mesh cleaner dropped parts of the mesh that weren't a closed solid. Empty if it warned about nothing. |

| Constant | Value | Meaning |
| --- | --- | --- |
| `PATTERN_VORONOI` | 0 | Random Voronoi cells -- organic, rock-like chunks. The default. |
| `PATTERN_SLICING` | 1 | Evenly spaced cutting planes per axis -- regular, brick-like pieces. Good for crates and walls. |
| `PATTERN_CUTOUT` | 2 | Extrudes a caller-supplied grayscale texture (`fracture_mesh`'s `cutout_pattern`) through the mesh -- glass/tile-style breaks. |

### `PhysXBlastFractureTask`

Inherits `RefCounted`. A Blast fracture running in the background.

Returned by `PhysXBlastAuthoring.fracture_mesh_async`. The fracture goes through six stages (see `get_stage`); the task reports each one as it starts, and finishes with the asset. Its signals are emitted on the main thread. Blast can't stop partway through a stage, so how far along a stage is can't be known, and `cancel` takes effect when the running stage ends. For a detailed mesh, cleaning it up (stage 2) takes most of the time.

| Method | What it does |
| --- | --- |
| `cancel() -> void` | Stops the fracture once the stage it's on ends (at once, between hulls): `finished` is then emitted with `null`, and `is_cancelled` is `true`. |
| `get_asset() -> PhysXBlastAsset` | The fractured asset once finished, the same one `finished` gave; `null` while running, on failure, or if cancelled. |
| `get_last_error() -> String` | Why the fracture failed, once finished: the same text `PhysXBlastAuthoring.get_last_error` gives for `PhysXBlastAuthoring.fracture_mesh`, or `"Cancelled."`. Empty if it succeeded. |
| `get_last_warnings() -> PackedStringArray` | What the fracture warned about, once finished, as `PhysXBlastAuthoring.get_last_warnings`. |
| `get_stage() -> int` | The stage it's on, from `1` to `get_stage_count`; `0` before the first starts. In order: checking the mesh, cleaning it up, fracturing, finalizing the pieces, building bonds and collision, cooking the pieces' collision hulls. |
| `get_stage_count() -> int` | How many stages there are: `6`. |
| `get_stage_description() -> String` | The stage it's on, as `stage_changed` last described it (for example `"Cooking collision hulls (12 of 64)"`). |
| `is_cancelled() -> bool` | Whether it finished because `cancel` stopped it. |
| `is_running() -> bool` | Whether it hasn't finished yet: `false` once `finished` is emitted. |

| Signal | When it fires |
| --- | --- |
| `finished(asset: PhysXBlastAsset)` | Emitted once, when the fracture ends: with the asset, or `null` if it failed or was cancelled (see `get_last_error`). |
| `stage_changed(stage: int, stage_count: int, description: String)` | Emitted when a stage starts, and again for each piece while their collision hulls are cooked. `description` names the stage, for example `"Cleaning up the mesh"` or `"Cooking collision hulls (12 of... |

### `PhysXChunkEmitter3D`

Inherits `GeometryInstance3D`. A general-purpose burst of small rigid-body chunks, provided by the PhysX module.

Call `spawn_at` for a one-off burst of small chunks -- impact debris (a bullet hit, an explosion, a footstep), an exploding crate, a rockslide, confetti that actually collides -- anything that wants many small solid things flying and settling for real. Bias the burst toward a surface with its `direction` argument set to the surface normal, or pass `spread_degrees` of `180` for an omnidirectional explosion. Turn on `emitting` instead for a steady stream from the node's own position (hail, falling debris). The chunks are real `PhysicsServer3D` rigid bodies, not a particle effect, so they land on slopes, pile up, and collide with (or are blocked by) the rest of the world through the normal `collision_layer` / `collision_mask` rules. Drawn as a single `MultiMesh`, with no per-chunk node.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `angular_damp` | `float` | `0.0` | Angular damping applied to every chunk. Raise it so round chunks (spheres) stop rolling instead of coasting indefinitely. |
| `bounce` | `float` | `0.0` | Restitution of every chunk. 0 = no bounce (the default); raise for bouncier debris. |
| `chunk_count` | `int` | `14` | Chunks spawned per `spawn_at` call, unless overridden by its `count` argument. |
| `chunk_mesh` | `Mesh` |  | Mesh drawn for each chunk, shared by every instance via one `MultiMesh`. Defaults to a unit box or sphere matching `chunk_shape` when unset. |
| `chunk_shape` | `PhysXChunkEmitter3D.ChunkShape` | `0` | Collision shape (and default `chunk_mesh`) used for every chunk. |
| `chunk_size_max` | `float` | `0.16` | Upper bound of a chunk's random size, in meters (edge length for `SHAPE_BOX`, diameter for `SHAPE_SPHERE`). |
| `chunk_size_min` | `float` | `0.06` | Lower bound of a chunk's random size, in meters. |
| `collision_layer` | `int` | `1` | Physics layers the chunks occupy. |
| `collision_mask` | `int` | `1` | Physics layers the chunks collide with. |
| `density` | `float` | `1200.0` | Chunk density in kg/m³, used with each chunk's random size to derive its mass. |
| `emission_direction` | `Vector3` | `Vector3(0, 1, 0)` | World-space direction chunks are biased toward while `emitting`, within a `spread_degrees` cone. |
| `emission_rate` | `float` | `10.0` | Chunks spawned per second while `emitting`. |
| `emitting` | `bool` | `false` | When `true`, continuously spawns chunks from the node's own position at `emission_rate`, instead of (or alongside) calling `spawn_at` for one-off bursts. |
| `friction` | `float` | `0.5` | Surface friction of every chunk (matches the space's default material). Raise it so chunks pile and stop instead of skittering away -- snow or gravel want this well above 1.0. |
| `impulse_max` | `float` | `8.0` | Upper bound of a chunk's initial speed, in m/s. |
| `impulse_min` | `float` | `3.0` | Lower bound of a chunk's initial speed, in m/s. |
| `lifetime` | `float` | `5.0` | Seconds a chunk lives before it is recycled, even if `max_active` has not been reached. |
| `linear_damp` | `float` | `0.0` | Linear damping applied to every chunk, on top of friction. Useful to keep a pile from creeping. |
| `max_active` | `int` | `200` | Hard cap on chunks alive at once, across every burst and continuous emission from this emitter. Once reached, the oldest chunks are freed to make room for new ones. |
| `shrink_time` | `float` | `0.0` | Seconds before a chunk's natural `lifetime` end during which it scales down to nothing instead of popping. 0 = pop (the default). |
| `spin_impulse` | `float` | `6.0` | Upper bound of a chunk's random initial angular velocity, in rad/s. |
| `spread_degrees` | `float` | `55.0` | Half-angle, in degrees, of the cone chunks fly out in around the burst direction. `180` scatters them in every direction. |

| Method | What it does |
| --- | --- |
| `clear() -> void` | Immediately frees every active chunk. |
| `get_active_chunk_count() -> int` | Returns the number of chunks currently alive. |
| `spawn_at(world_position: Vector3, direction: Vector3, count: int = -1) -> void` | Bursts `count` chunks (or `chunk_count` when `count` is negative) from `world_position`, scattered within a `spread_degrees` cone around `direction` -- pass a surface normal for an impact, or use a wide `spread_degrees` for a... |

| Constant | Value | Meaning |
| --- | --- | --- |
| `SHAPE_BOX` | 0 | Chunks are boxes. |
| `SHAPE_SPHERE` | 1 | Chunks are spheres. |

<!-- physx-reference:end -->
