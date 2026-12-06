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

## Deep dive: hair shadows on skin

Hair casts shadows like any mesh, but with Godot's default sun settings (shadow reach 100 m, default bias and normal bias) one shadow-map texel is about a centimeter and the shadow test is pushed out by about as much. Hair lying 0 to 2 cm off the scalp and face falls inside that, so its shadow on the skin does not show. On the shoulders, body or floor it does.

- **Gameplay (default settings):** hair shadows the body and the world, not the skin under it.
- **Close-ups and cinematics:** fit the light's shadow to the shot. The demo's sun uses `directional_shadow_max_distance` 5 m, `shadow_bias` 0.03, `shadow_normal_bias` 0.5 and `shadow_blur` 1.5 (the omni backlight uses bias 0.02 and normal bias 0.5), and then the hair shadows the face and neck.
- Hidden grooms and grooms in the editor are not simulated.

<!-- physx-reference:start -->

## Full reference

Every property, method, signal and constant of the classes on this page, condensed from the PhysX module's own class reference (press F1 in the editor and search a class name for the complete text). The module and its class reference are by Wild Ox Studios (MIT license). Defaults are shown as the editor shows them.

### `PhysXCloth3D`

Inherits `GeometryInstance3D`. A simulated cloth patch, provided by the PhysX module.

Simulates a rectangular grid (or a supplied triangle mesh) as cloth and draws the result as an `ArrayMesh`. The simulation runs on a built-in extended position-based-dynamics (XPBD) solver on the CPU, so it works on any platform; the GPU deformable-surface path is used when the PhysX backend has GPU support available. The cloth collides with the rest of the physics world through `PhysicsDirectSpaceState3D` queries (independent of which 3D physics engine is active) and reacts to the wind of an `Area3D` assigned to `wind_area`. Fix parts of the cloth in place with `pin_mode`, `pinned_vertices` or a moving `anchor_path`.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `anchor_path` | `NodePath` | `NodePath("")` | Optional `Node3D` the pinned vertices follow: as it moves and rotates, so do the pins, so the cloth can hang off an animated object. |
| `bend_stiffness` | `float` | `0.1` | Resistance to folding, from 0 (limp) to 1 (stiff). Low values give soft, drapey cloth. |
| `collision_enabled` | `bool` | `true` | When enabled, each vertex is pushed out of any physics body it overlaps each step. |
| `collision_friction` | `float` | `0.4` | Fraction of a vertex's sideways velocity removed while it is touching a surface, from 0 (frictionless) to 1. Higher values stop the cloth sliding and spinning once it settles. |
| `collision_mask` | `int` | `1` | Physics layers the cloth collides with. |
| `damping` | `float` | `0.03` | Fraction of velocity removed per second. Raises to settle the cloth faster. |
| `density` | `float` | `0.2` | Areal mass in kg/m², used to weight the vertices. Heavier cloth swings less in the wind. |
| `drag` | `float` | `1.0` | How hard air pushes on a triangle face-on. Drives the billow. |
| `grid_columns` | `int` | `24` | Vertices across the generated grid. Ignored when `source_mesh` is set. |
| `grid_rows` | `int` | `24` | Vertices down the generated grid. Ignored when `source_mesh` is set. |
| `grid_size` | `Vector2` | `Vector2(1, 1)` | Size of the generated grid in meters, centered on the node in its local XY plane (facing +Z). |
| `lift` | `float` | `0.2` | Sideways push from air flowing across a triangle, which makes slack cloth ripple. |
| `pin_mode` | `PhysXCloth3D.PinMode` | `1` | A quick way to fix an edge or the corners of a generated grid in place. |
| `pinned_vertices` | `PackedInt32Array` | `PackedInt32Array()` | Extra vertices to fix in place, by index, on top of `pin_mode`. |
| `shear_stiffness` | `float` | `0.4` | Resistance to in-plane skewing, from 0 to 1. |
| `simulating` | `bool` | `true` | When `false` the cloth freezes in place. |
| `simulation_mode` | `PhysXCloth3D.SimulationMode` | `0` | Which solver runs the cloth. `SIM_AUTO` uses the GPU deformable surface when a CUDA device is available and the built-in CPU solver otherwise. The GPU option is hidden in the inspector on machines without CUDA; |
| `source_mesh` | `Mesh` |  | A triangle mesh to simulate instead of a generated grid. Its first surface is used. |
| `stiffness` | `float` | `0.9` | Resistance to stretching along the weave, from 0 (elastic) to 1 (inextensible). |
| `substeps` | `int` | `12` | Solver substeps per physics tick. More substeps make stiff cloth more stable at some CPU cost. |
| `use_global_wind` | `bool` | `true` | If `true` and the weather module is built, the world's wind from `WindServer` is added to `wind` and `wind_area`, sampled at the cloth's position. |
| `wind` | `Vector3` | `Vector3(0, 0, 0)` | A constant world-space air velocity, added on top of any `wind_area`. |
| `wind_area` | `NodePath` | `NodePath("")` | An `Area3D` whose wind settings (force, source, attenuation) drive the cloth. The cloth does not need to be a physics body to use this. |
| `wind_enabled` | `bool` | `true` | Master switch for all air forces (`wind`, `wind_area`, `drag`, `lift`). |
| `wind_turbulence` | `float` | `0.4` | Adds a swirling gust on top of the steady wind, as a fraction of its speed. |

| Method | What it does |
| --- | --- |
| `get_pinned_positions() -> PackedVector3Array` | Returns the current positions of the pinned vertices, in this node's local space, in the order they were pinned. Empty until the cloth has been built. |
| `get_vertex_count() -> int` | Returns the number of simulated vertices. |
| `is_gpu_accelerated() -> bool` | Returns `true` when the GPU deformable-surface path is in use rather than the CPU XPBD fallback. |
| `reset() -> void` | Drops the cloth back to its rest shape at the node's current transform. |

| Constant | Value | Meaning |
| --- | --- | --- |
| `PIN_NONE` | 0 | Nothing is pinned; the cloth falls freely. |
| `PIN_TOP_EDGE` | 1 | The top row of a generated grid is fixed. |
| `PIN_TOP_CORNERS` | 2 | Only the two top corners of a generated grid are fixed. |
| `PIN_LEFT_EDGE` | 3 | The left column of a generated grid is fixed. |
| `PIN_RIGHT_EDGE` | 4 | The right column of a generated grid is fixed. |
| `SIM_AUTO` | 0 | GPU deformable surface when a CUDA device is present, the CPU solver otherwise. |
| `SIM_GPU` | 1 | Force the GPU deformable surface. Falls back to the CPU solver (with a configuration warning) when no CUDA device is available. |
| `SIM_CPU` | 2 | Always use the built-in CPU solver, even when a GPU is available. |

### `PhysXSkinnedCloth3D`

Inherits `Node3D`. Cloth on a region of a character's skinned mesh -- a robe, cape or skirt that moves with the animation and swings and drapes on its own.

Simulates a surface of a skinned `MeshInstance3D` (set `mesh_instance_path`) as cloth driven by the character's animation. Every vertex has a max distance it may stray from where the animation puts it: `0` follows the animation exactly (shoulders, a waistband), larger values swing freely (a hem, the tail of a cape). The distances are painted per vertex with `max_distances`, read from the mesh's vertex colors (`use_vertex_color`), or ramped automatically from `pin_height` down to `max_distance` at the lowest point of the mesh. To paint them in the editor, select the node and press **Paint Cloth** in the 3D viewport toolbar. The garment turns into a heat map of its max distances (blue follows the animation, red swings furthest). Drag with the left mouse button to paint toward **Value**, hold `kbd`Shift[/kbd] to paint toward `0`, or hold `kbd`Ctrl[/kbd] to smooth.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `animation_drive` | `float` | `0.0` | How strongly free cloth is pulled back toward its animated shape: the fraction of the way back per 1/60 s, `0..1`. `0` lets the cloth move freely within its max distances; |
| `backstop` | `float` | `0.02` | How far (meters) the cloth may sink inward past its animated position, measured along the animated surface's normal. Keeps clothing on the outside of the body even where the body capsules don't quite fit. A negative value turns it off. |
| `bend_stiffness` | `float` | `0.3` | Resistance to folding, `0..1`. Low values crease and drape softly; high values keep broad, stiff folds. |
| `body_mesh_path` | `NodePath` | `NodePath("")` | Optional skinned `MeshInstance3D` of the character's body. For the automatic capsules (no physical skeleton), each radius is measured from the body vertices skinned to its bone, so the cloth wraps the actual limbs instead of generic ones. |
| `collide_with_body` | `bool` | `true` | Collide the cloth with the body: the physical bones' shapes or the automatic capsules (see `use_physical_bones`). The capsules from `set_body_capsules` collide either way, so with this off they're the only colliders. |
| `collision_radius_scale` | `float` | `1.0` | Scales the body's colliders: the automatic capsules' radii, and the physical bones' shapes (capsule and sphere radii, box sizes). Raise it if limbs poke through the cloth. Not the capsules from `set_body_capsules`. |
| `damping` | `float` | `0.05` | Fraction of the cloth's motion relative to the animated garment lost per second: settles swinging and jiggle. Moving the character doesn't count, so running doesn't push the cloth back like a headwind. |
| `drag` | `float` | `1.0` | How hard air pushes on the cloth face-on, which makes it billow. It's per unit of cloth area, so a denser mesh blows the same. Only applies with wind. |
| `extra_acceleration` | `Vector3` | `Vector3(0, 0, 0)` | A world-space acceleration added to the gravity, in m/s²: a game's own force field, set every frame from script. It pushes all of the cloth equally: for wind, which depends on how the cloth faces, use `wind`. |
| `fixed_gravity` | `Vector3` | `Vector3(0, -9.8, 0)` | The gravity the cloth uses when `use_world_gravity` is off, in m/s². |
| `lift` | `float` | `0.2` | Sideways push from air flowing across the cloth, which makes slack cloth ripple. Only applies with wind. |
| `max_distance` | `float` | `0.4` | The largest max distance (meters) of the automatic painting: the ramp's value at the mesh's lowest point (it rises linearly from `0` at `pin_height`), and the value a vertex colour of `1` maps to with `use_vertex_color`. |
| `max_distances` | `PackedFloat32Array` | `PackedFloat32Array()` | Painted max distance (meters) per vertex of `surface`, in the mesh's vertex order: how far each vertex may stray from its animated position. `0` follows the animation exactly. |
| `mesh_instance_path` | `NodePath` | `NodePath("")` | The skinned `MeshInstance3D` whose `surface` is simulated. It must have a `Skin` and a `Skeleton3D`. |
| `physical_bone_skip` | `PackedStringArray` | `PackedStringArray()` | Bone names whose physical bones' shapes the cloth doesn't collide with (a hand that would snag the skirt, a ragdoll-only bone). Changing it on a built cloth gathers the colliders again, without a rebuild. |
| `pin_height` | `float` | `1.3` | Automatic painting: vertices at or above this height in the mesh's bind pose (meters) follow the animation exactly. |
| `process_priority` | `int` | `100` |  |
| `render_material` | `ShaderMaterial` |  | Draws the cloth with your own `ShaderMaterial` instead of the built-in look. Its shader must place the vertices from the simulation itself, from these inputs, which the cloth sets on the material: - `CUSTOM0.x`: the particle the vertex is... |
| `self_collision` | `bool` | `false` | Keep the cloth from passing through itself where it folds and gathers: particles closer than `self_collision_thickness` are pushed apart, unless they're that close in the garment itself. |
| `self_collision_thickness` | `float` | `0.02` | How far apart (meters) the cloth keeps its own layers with `self_collision` on. Around the spacing of the mesh's vertices; much smaller lets layers slip between particles, much larger puffs folds up. |
| `simulating` | `bool` | `true` | Pauses the simulation when off (the cloth holds its last shape). |
| `stiffness` | `float` | `0.9` | Resistance to stretching, `0..1`. |
| `substeps` | `int` | `8` | Solver substeps per frame. More is stiffer and more stable under fast motion, at a proportional GPU cost. |
| `surface` | `int` | `0` | Which surface of the mesh is the cloth. While the cloth runs, only that surface of the source `MeshInstance3D` is hidden (its simulated copy draws in its place), so a character imported as one mesh with the body, hair and garments as... |
| `thickness` | `float` | `0.012` | Extra distance (meters) the cloth keeps from the body capsules. |
| `use_physical_bones` | `bool` | `true` | If `true`, the cloth collides with the physical bones' shapes when the skeleton has any (else with the automatic capsules). |
| `use_vertex_color` | `bool` | `false` | When `max_distances` isn't painted, take each vertex's max distance from the red channel of the mesh's vertex colour times `max_distance`, so distances painted in a modeling tool carry over. Ignored if the mesh has no vertex colors. |
| `use_world_gravity` | `bool` | `true` | If `true`, the cloth falls with its world's gravity: the physics space's default (the `physics/3d/default_gravity` project settings, or a change made to the space at run time). If `false`, it uses `fixed_gravity`. |
| `wind` | `Vector3` | `Vector3(0, 0, 0)` | A constant world-space air velocity in m/s, added on top of any `wind_area`. Cloth facing into it billows and cloth edge-on barely moves. |
| `wind_area` | `NodePath` | `NodePath("")` | An `Area3D` whose wind settings (force, source, attenuation) drive the cloth, read wherever the cloth is: the cloth doesn't have to be inside the area. |
| `wind_enabled` | `bool` | `true` | Master switch for `wind`, `wind_area` and `wind_turbulence`. |
| `wind_turbulence` | `float` | `0.4` | Adds a swirling gust on top of the steady wind, as a fraction of its speed. The whole cloth feels the same gust at once. |

| Method | What it does |
| --- | --- |
| `compute_height_ramp() -> PackedFloat32Array` | The automatic max distances, one per vertex of `surface`: `0` at and above `pin_height`, rising linearly to `max_distance` at the mesh's lowest point. Empty if the source mesh can't be found. |
| `get_body_capsules() -> Array` | The colliders the cloth uses, for debugging: one `Dictionary` per collider with `bone_a`, `bone_b`, `radius_a`, `radius_b` (with `collision_radius_scale` applied), `from_physical_bone`, `from_script` and `box` (a box also has `size`; |
| `get_effective_gravity() -> Vector3` | The acceleration the cloth steps with right now, in m/s²: the world's gravity (or `fixed_gravity` when `use_world_gravity` is off) plus `extra_acceleration`. |
| `get_effective_max_distances() -> PackedFloat32Array` | The max distances the cloth will be built with, one per vertex of `surface`: `max_distances` if it has one value per vertex, otherwise the vertex colors if `use_vertex_color` is on and the mesh has them, otherwise `compute_height_ramp`. |
| `get_effective_wind() -> Vector3` | The air velocity the cloth last stepped with, in m/s: `wind`, `wind_area` and `wind_turbulence` together. |
| `get_particle_count() -> int` | The number of simulated particles: the surface's vertices with seams (split UV/normal vertices at the same position) welded together. |
| `get_render_instance() -> MeshInstance3D` | The internal `MeshInstance3D` the simulated surface is drawn through (a sibling of the source mesh), or `null` while the cloth isn't built. It's remade by every build. |
| `get_vertex_particles() -> PackedInt32Array` | For each vertex of the render copy (the source surface's vertices, in order), the particle it's drawn from, as built; empty while the cloth isn't built. |
| `rebuild() -> void` | Rebuilds the cloth from the source mesh on the next frame (after changing the mesh or its painted distances). |
| `reset() -> void` | Puts the cloth back on the animated pose at rest, e.g. after teleporting the character. |
| `set_body_capsules(capsules: Array) -> void` | Your own capsules for the cloth to collide with, on top of the body's colliders (they collide even with `collide_with_body` off): one `Dictionary` each, with its ends `a` and `b` (`Vector3`, world space) and a `radius` (or `radius_a` and... |

### `PhysXGroom3D`

Inherits `GeometryInstance3D`. Draws hair strands: a `PhysXGroom`.

Draws the strands of a `PhysXGroom`, one of two ways (see `render_mode`): as thin ribbons turned toward the camera, an ordinary mesh, or by the module's own compute passes with each strand's exact share of every pixel. Either way the hair casts and receives shadows and takes the scene's lights, and it shades itself with a hair model (see `shading_model`) and the groom's baked self-shadowing (see `self_shadow`). A light only stops at the head when its shadows are on. At a distance it draws fewer strands, wider, so the hair keeps its look while it costs less: as many as keep it under about half a strand segment per pixel of its size on screen. `GeometryInstance3D.lod_bias` keeps more of them (2.0: twice as many), and `max_strands` caps them.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `bend_stiffness` | `float` | `0.5` | How much each strand keeps its groomed bends: curls stay curls, waves stay waves (each point keeps its groomed distance to the points two and three before it). 0 lets the strands hang straight under gravity; 1 keeps their shape stiffly. |
| `collide_with_head` | `bool` | `true` | Keeps the strands off a sphere fitted to their roots, the head they grow from (in the groom's space, following the node). |
| `colliders` | `NodePath[]` | `[]` | Capsule and sphere `CollisionShape3D` nodes the strands stay out of, such as shoulders, neck and hands, as each path finds them: a `CollisionShape3D` itself; a `CollisionObject3D` (its `CollisionShape3D` children); |
| `damping` | `float` | `0.05` | How much of its speed the hair loses every 1/60 s: higher settles sooner and moves as if through thicker air. |
| `gravity_scale` | `float` | `1.0` | Scales the project's default gravity (`ProjectSettings.physics/3d/default_gravity`) on the hair. A groom much larger than life falls slowly at its size: scale it up to match. |
| `groom` | `PhysXGroom` |  | The strands to draw, imported from an Alembic (`.abc`) file. |
| `max_strands` | `int` | `0` | The most strands drawn at any distance, 0 for no limit: a quality setting, as games cap grooms at lower settings. The rest of the strands widen to cover the same area. |
| `root_color` | `Color` | `Color(0.09, 0.055, 0.035, 1)` | The hair's color at the root; it blends to `tip_color` along each strand. |
| `render_mode` | `PhysXGroom3D.RenderMode` | `0` | How the strands are drawn. See `RenderMode`. |
| `roughness` | `float` | `0.35` | How far the highlights spread along the strands: lower is sharper and glossier, higher a softer, wider sheen. Both shading models. |
| `self_shadow` | `float` | `0.6` | How much light each strand between a point and a light takes away: the light is scaled by `exp(-self_shadow)` per strand in its way, as `PhysXGroom.self_shadow` counted them. It also darkens ambient light inside the hair. |
| `shading_model` | `PhysXGroom3D.ShadingModel` | `0` | How the strands are lit: a choice of look more than of cost. `SHADING_MODEL_KAJIYA_KAY` is stylized, bright and saturated with a crisp highlight; |
| `simulate` | `bool` | `true` | Moves the strands in a running game: their roots follow the node (put it under a `BoneAttachment3D` on a character's head) and the rest swing, fall and blow in the wind, on the GPU (compute shaders, Forward+ and Mobile). |
| `stiffness` | `float` | `0.3` | How strongly the strands are pulled back toward the groomed shape: most at the root, none at the tip. Keeps a style (a parting, hair swept back) from collapsing under gravity; 0 lets the hair fall where it will. |
| `tip_color` | `Color` | `Color(0.32, 0.2, 0.11, 1)` | The hair's color at the tip. See `root_color`. |
| `width_scale` | `float` | `1.0` | Scales the strands' widths from the groom's: hair drawn a little thicker than real reads fuller, as groomers often do. |
| `wind` | `Vector3` | `Vector3(0, 0, 0)` | Air velocity on the hair, in m/s: the strands catch it side-on. |
| `wind_area` | `NodePath` | `NodePath("")` | An `Area3D` whose wind settings (`Area3D.wind_force_magnitude`, `Area3D.wind_source_path`, `Area3D.wind_attenuation_factor`) add to `wind`. |

| Method | What it does |
| --- | --- |
| `get_drawn_strand_count() -> int` | Returns how many of the groom's strands are drawn now, after the distance and `max_strands`. |
| `reset_simulation() -> void` | Starts the strands over from the groomed shape, at rest: after a teleport, say, or a cut in a cutscene. Moving the node further than the hair could swing in a frame does it on its own. |

| Constant | Value | Meaning |
| --- | --- | --- |
| `RENDER_MODE_MESH` | 0 | A ribbon per strand, turned to face the camera: an ordinary mesh, in every renderer, with every effect that applies to one. |
| `RENDER_MODE_SCREEN_SPACE` | 1 | The module's own compute passes draw the strands, each with its exact share of every pixel it crosses (as Indiana Jones and the Great Circle does, SIGGRAPH 2025), and the scene's lights and shadows... |
| `SHADING_MODEL_KAJIYA_KAY` | 0 | Two highlights along each strand, the second tinted by the hair's color (Kajiya and Kay's model). Warm, and holds the hair's color in dark grooms. |
| `SHADING_MODEL_MARSCHNER` | 1 | Light reflected off each strand, passed through it, and reflected inside it (Marschner's model, with Karis's real-time approximations): physically based, with the glow of backlit hair. |

### `PhysXGroom`

Inherits `Resource`. Hair strands, drawn by a `PhysXGroom3D`.

A groom: hair or fur as strands, each a polyline of points from root to tip with a width at every point. Made by importing an Alembic (`.abc`) file, the format Blender, Houdini, Maya and Unreal Engine exchange grooms in: every open curve in the file becomes a strand, through its transforms. Closed curves are left out (they're never hair: Blender's braids demo ties its braids with rings). The importer needs an editor built with `alembic_sdk=`; the imported resource itself works in any build and in exported games. The importer shuffles the strands into a random order, the same every import, so that `PhysXGroom3D` can draw fewer of them at a distance by drawing the first ones. It also bakes the groom's self-shadowing (see `self_shadow`); the import options `self_shadow/rays` (0 leaves it out) and `self_shadow/reach` control it.

| Property | Type | Default | What it does |
| --- | --- | --- | --- |
| `points` | `PackedVector3Array` | `PackedVector3Array()` | Every strand's points, one strand after another, each from root to tip. `strand_offsets` says where each starts. |
| `self_shadow` | `PackedFloat32Array` | `PackedFloat32Array()` | Four numbers per point, or empty: how many of the groom's own strands lie between the point and each direction, as an L1 spherical harmonic, so that `PhysXGroom3D` can shade a strand by the hair between it and each light, for every light... |
| `strand_offsets` | `PackedInt32Array` | `PackedInt32Array()` | Where each strand starts in `points`, and one more entry, the point count: strand `i` is `points[strand_offsets*]` up to (not including) `points[strand_offsets[i + 1]]`. |
| `widths` | `PackedFloat32Array` | `PackedFloat32Array()` | Each point's strand width there, a diameter, as Alembic files and Unreal Engine have it. |

| Method | What it does |
| --- | --- |
| `bake_self_shadow(rays: int = 32, reach: float = 0.0) -> void` | Bakes `self_shadow` from the strands as they are now: from each point, `rays` rays count the groom's other strands they pass within `reach` of it (0: 15% of the groom's size). The importer does this; |
| `get_aabb() -> AABB` | Returns the bounding box of the strands, widths included. |
| `get_point_count() -> int` | Returns how many points the strands have in all. |
| `get_strand_count() -> int` | Returns how many strands the groom has. |

<!-- physx-reference:end -->
