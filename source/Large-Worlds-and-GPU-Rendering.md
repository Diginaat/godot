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
