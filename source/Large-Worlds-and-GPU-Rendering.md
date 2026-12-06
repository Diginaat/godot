# Large Worlds and GPU Rendering

For open worlds with many meshes, instances and materials, the fork moves work from the CPU to the GPU. Since version **0.10.1**
the main parts are **on by default** for Forward+. This page explains each piece and its project setting.

## The pieces

| Piece | Status | What it does |
| --- | --- | --- |
| GPU instance table and GPU-driven instances | On by default | Ordinary `MeshInstance3D` nodes live in a persistent GPU table, are culled on the GPU and drawn with indirect draws. Shadow casters too |
| HZB occlusion | On by default | Hides things behind other things, using a depth pyramid |
| Material parameter tables | On by default | Thousands of materials can share one draw |
| MultiMesh GPU culling | On by default | Frustum culling, per-instance LOD, distance thinning and optional occlusion for MultiMeshes |
| Cluster LOD (`MeshClusterData`) | **Experimental**, off by default | Detail chosen per mesh cluster, by projected error |
| Far field: `VoxelField3D`, `VoxelProxyBuilder` | **Experimental** | Voxel levels and splat proxies for distant terrain |
| `GrassField3D` | Available | GPU-generated grass with LOD rings, wind-aware |

## What you gain

From the project's stock-compare benchmark (RTX 5070, 720p, Godot 4.7.2 vs this fork):

| Scene | Stock | Fork | Speed-up |
| --- | --- | --- | --- |
| Town: 15k nodes, 300 materials | 3.55 ms | 1.24 ms | 2.9x |
| Forest: 60k nodes | 7.26 ms | 1.65 ms | 4.4x |
| City: 200k nodes, 4,000 materials | 53.6 ms | 8.94 ms | 6.0x |
| 10k meshes, one material each | 6.86 ms | 0.43 ms | 15.9x |

Draw calls fall from tens of thousands to a few thousand. With 10k distinct materials, 8,776 draws became 11. The cost is more
GPU memory (for example +133 MB for the instance table at 200k nodes). Memory is given back after a large scene unloads.

## Settings (`rendering/geometry/`)

| Setting group | Controls |
| --- | --- |
| `gpu_instances/*` | `enabled`, `occlusion`, `occlusion_two_pass`, `shadow_min_casters`, `validate` |
| `gpu_instance_table/*` | `enabled`, `validate` |
| `mesh_occlusion/*` | Occlusion for meshes |
| `multimesh_gpu_culling/*` | `enabled`, `occlusion`, `shadows` |
| `cluster_lod/*` | `enabled`, `error_pixels`, `shadows`, `occlusion_enabled`, `streaming/enabled`, `streaming/budget_mb` |

The `validate` options compare the GPU result with the CPU path while you test. Turn them on if you suspect a rendering bug.

## Every setting, in plain words

All of these live under `rendering/geometry/` and are Forward+ only.

### GPU instances and the instance table

| Setting | Default | What it does |
| --- | --- | --- |
| `gpu_instance_table/enabled` | on | Keeps one record per mesh instance in a persistent GPU buffer (transform, previous transform, flags, layer mask) and uploads only what changed since last frame. The base of everything else here |
| `gpu_instance_table/validate` | off | Debug check: every 30 frames the table is read back and compared with the engine's own copy, and the result is printed |
| `gpu_instances/enabled` | on | Draws eligible `MeshInstance3D` nodes without the CPU render list. Surfaces with the same mesh, material and shader share a bucket, and a compute pass picks what is visible in every camera view and shadow pass |
| `gpu_instances/occlusion` | on | Tests each instance against a depth pyramid and skips hidden ones |
| `gpu_instances/occlusion_two_pass` | on | Saves depth pre-pass work: it first draws only what was visible last time, then re-tests against that depth and draws what the first pass wrongly hid |
| `gpu_instances/shadow_min_casters` | 256 | A shadow pass needs at least this many casters on the GPU path to use it. Smaller passes use the CPU list |
| `gpu_instances/validate` | off | Debug check: compares the GPU's instance counts with the CPU's every 30 frames |

### Meshes that the GPU path does not draw

`mesh_occlusion/enabled` (on) still applies GPU occlusion culling to meshes the other GPU paths skip: lightmapped, VoxelGI-lit, skinned, blend-shape and fading meshes, and meshes with a visibility range.
`mesh_occlusion/two_pass` (on) gives that the same two-pass depth saving.

### MultiMesh

| Setting | Default | What it does |
| --- | --- | --- |
| `multimesh_gpu_culling/enabled` | on | Frustum culls eligible opaque MultiMeshes on the GPU. Transforms, colors, custom data and `INSTANCE_ID` keep working |
| `multimesh_gpu_culling/occlusion` | on | Also hides instances behind other geometry |
| `multimesh_gpu_culling/occlusion_two_pass` | on | The same depth saving as above |
| `multimesh_gpu_culling/shadows` | on | Culls MultiMesh instances in shadow passes against each shadow camera. Dual-paraboloid and cubemap-only omni shadows keep the normal path |

Each MultiMesh also has **distance thinning** (experimental): `distance_thinning_begin` and `distance_thinning_end` (meters). Between the two distances the share of kept instances falls
smoothly from all to none, and a fixed per-instance pattern decides which stay, so thinning does not flicker. Good for grass and distant rocks.

### Cluster LOD

| Setting | Default | What it does |
| --- | --- | --- |
| `cluster_lod/enabled` | off | Draw meshes that have cluster data with cluster LOD. A compute pass picks, per mesh, the coarsest triangle groups whose error stays under `error_pixels` |
| `cluster_lod/error_pixels` | 1.0 | The largest error, in screen pixels, you accept. Higher draws coarser groups and fewer triangles. 0 always draws the most detailed |
| `cluster_lod/mesh_instance_default` | off | Meshes whose `MeshInstance3D.cluster_lod` is "Project default" use cluster LOD, and meshes without cluster data get it generated when they enter the tree |
| `cluster_lod/shadows` | on | Shadow passes use cluster LOD too, each cascade or light face picking its own groups |
| `cluster_lod/shadow_error_texels` | 1.0 | The largest error, in shadow map texels, shadows may show |
| `cluster_lod/occlusion_enabled` | on | Hides groups proven to be behind other geometry, using a depth pyramid built after the depth pre-pass |
| `cluster_lod/occlusion_two_pass` | on (experimental) | The same two-pass idea for cluster groups |
| `cluster_lod/compact_commands` | on | Writes draw commands only for the groups drawn and draws them with a GPU-written count (needs indirect-count draws) |
| `cluster_lod/streaming/enabled` | on (experimental) | Keeps cooked cluster indices in system memory and uploads groups into a shared GPU pool on demand |
| `cluster_lod/streaming/budget_mb` | 64 | Size of that shared GPU pool. Changing it rebuilds the pool |

**Per mesh and per node:**
- `MeshInstance3D.cluster_lod` is **Disabled**, **Enabled** or **Project default**. You can select many nodes and change them all at once.
- `ArrayMesh.cluster_data` holds the cooked hierarchy. `ArrayMesh.generate_cluster_lods()` builds it from the mesh (experimental).
- **At import:** the scene importer's `meshes/generate_cluster_lods` cooks the data for you, and `meshes/cluster_lod_page_files` writes the cluster indices to page files next to the scene, so they can stream.

## Far-field voxel data (experimental)

`VoxelFieldData` is the stored result of the far-field builder: sparse voxel levels of a far field split into **bricks**, made by `VoxelProxyBuilder.build_field()` and drawn by `VoxelField3D`.
The voxel grid is a cube on the longest side of the bounds. Level 0 has `resolution` voxels per edge and every coarser level halves that down to `brick_resolution`, where a brick holds one voxel.
A renderer can pick one level per brick with no gaps or overlaps. Each voxel is 16 bytes and stores its position inside the brick, its color, a normal and a splat size.

## Watching it work

- **Debug view:** `Viewport.DEBUG_DRAW_CLUSTER_LOD` gives every selected cluster group its own color. Geometry drawn without cluster LOD is gray.
- **Monitors** (Debugger > Monitors, and `Performance`), all experimental and a few frames behind: GPU-culled MultiMesh instances visible, cluster LOD triangles visible, triangles rejected by HZB occlusion, and streamed cluster memory in use.
- **GPU statistics:** `RenderingServer.viewport_get_gpu_geometry_statistics()` returns the counts for a viewport from script.
- More tools: [[Debugging and Profiling]].

## Cluster LOD (experimental)

Import cooks a cluster hierarchy for a mesh. The GPU picks clusters by how big their error would look on screen, with HZB
occlusion and a two-pass depth pre-pass. Import also writes `.clodpages` files that stream within a memory budget
(`cluster_lod/streaming/budget_mb`). It is off by default. Turn it on for very dense meshes, test carefully, and report problems.
Meshes with blend shapes, skinning or custom channels fall back to the normal path.

## Far field and grass

- `VoxelProxyBuilder` bakes distant geometry into splat proxies. `VoxelField3D` renders GPU voxel levels (**experimental**).
- `GrassField3D` generates grass on the GPU in LOD rings. Its default material follows the world wind. See [[Weather and Wind]].
- Neither node takes a GPU timestamp per field anymore, so several fields run in parallel (valley frame 10.4 to 7.5 ms).

## Good to know

- Only **eligible** instances take the GPU path. Instances with unsupported materials use the normal CPU path.
- Needs **new export templates** after upgrading from before 0.10.1.
- Everything here is Forward+. Mobile and Compatibility keep the stock path.

Related: [[Performance Tuning]] and [[Level Streaming]].
