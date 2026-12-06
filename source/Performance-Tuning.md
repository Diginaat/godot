# Performance Tuning

Besides [[Large Worlds and GPU Rendering]], the fork speeds up other parts of the engine. Most of it is automatic. This page
lists what changed, what to expect, and the few knobs worth knowing.

## Stock Godot against this fork

![Stock Godot 4.7.2 against the fork: frame time, many instances and physics](images/benchmarks/stock-compare.png)

Measured on 2026-11-27 on an RTX 5070 at 1280x720, with each engine running its own copy of the same test scenes. The raw numbers
are in `docs/benchmarks/` in the repository.

## Faster scene tree and nodes

Groups, the children cache, Node3D transform propagation and the process loop were reworked **inside the existing node
structures**. The API did not change, so your scripts keep working. At 100k nodes:

| Operation | Result |
| --- | --- |
| Instancing a scene | 10.7x faster |
| Freeing and adding nodes in groups | 11.4x faster |
| Moving every node of a tree | 41 % faster |
| 100k processing nodes | 44 % faster |

Big moves also propagate on worker threads. Nothing to set. You just get headroom for bigger scenes.

## Fewer shader and pipeline permutations

In Forward+, scene shaders compile **per feature group**, only when a feature is first used (motion vectors, lightmaps, VoxelGI,
SDFGI, baking, multiview, and so on). Each material skips variants it can never draw, and unused transparent pipelines are no
longer precompiled.

With 120 new materials in one frame (RTX 3060):

| Measure | Before | After |
| --- | --- | --- |
| Compiled variants | 3,556 | 472 |
| First-load stall (Vulkan) | 146 s | 95 s |
| Cached stall | 2.4 s | 0.65 s |
| Memory | 353 MB | 84 MB |

Images do not change. The renderer also waits for missing pipelines together, and the setting
`rendering/shader_compiler/low_priority_ubershaders` controls compile priority.

## Threaded render lists

Forward+ fills its render lists and instance data on worker threads (`threaded_render_lists`). Automatic.
`..._validate` checks it against the single-thread result if you suspect a bug.

## Shadows

| Setting | Default | Effect |
| --- | --- | --- |
| `directional_shadow/far_cascade_update_interval` | 4 | Far sun cascades update every few frames, staggered. Valley scene 3.53 to 2.03 ms |
| `mesh_lod/lod_change/shadow_threshold_scale` | 4 | Distant shadow casters use coarser LODs. 2.02 to 1.62 ms |
| `directional_shadow/receiver_culling` | | Skip casters that cannot reach a visible receiver |

If you see shadows lag behind fast-moving objects, lower the far cascade interval to 1.

## Core containers

Under the hood: lock-free RID ownership checks, one allocation per `HashSet`, a faster `String` key hash, and SSE-accelerated
`DynamicBVH`. Automatic.

## Physics

PhysX on the GPU can run tens of thousands of bodies. See [[PhysX Physics]] and the benchmark table there.

## Measure it yourself

- The stock-compare runner: `devtools/test/stock_compare.ps1`, results in `docs/benchmarks/`.
- Scene benchmarks: `devtools/test/scene_bench.ps1`, `instance_bench.ps1`.
- Profiling without admin rights: `devtools/profile/profile.ps1`.
- In game: `RenderingServer.viewport_get_measured_render_time_gpu()` and the Debugger monitors.

## Quick checklist

1. Use Forward+ and Vulkan.
2. Keep GPU instances, instance table and MultiMesh culling on (default).
3. Use `MultiMesh` or `GrassField3D` for thousands of identical objects.
4. Share materials where you can; it still helps, even if less than before.
5. Use [[Level Streaming]] for levels that do not fit in memory.
6. Drop DDGI or DLSS quality before dropping the whole feature.
