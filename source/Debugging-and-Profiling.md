# Debugging and Profiling

The fork adds tools for finding out what the GPU is doing. This page lists the ones that are new in this fork. Stock Godot's own profiler and monitors still work as usual.

## Command-line flags

| Flag | What it does |
| --- | --- |
| `--gpu-markers` | Emits GPU begin and end event markers, so tools such as NVIDIA GPU Trace and RenderDoc show named passes. Works with Vulkan (debug utils) and Direct3D 12 (PIX events) |
| `--debug-shaders`, `--generate-spirv-debug-info` | Generates SPIR-V debug information (Vulkan only), which allows source-level shader debugging in RenderDoc |
| `--raytracing-validation` | Turns on NVIDIA's ray tracing validation layer (Vulkan only, needs the `VK_NV_ray_tracing_validation` extension) |

Also useful with the usual `--verbose`: the log shows which GPU features started, for example `PhysX 5.10.0 initialized [GPU]`.

## "Validate" project settings

Several GPU-driven features have a switch that **checks the GPU path against the CPU path** while you test. Turn them on when you suspect a rendering bug, and turn them off again for normal play. They print their results to the log.

| Setting | Checks |
| --- | --- |
| `rendering/geometry/gpu_instance_table/validate` | The GPU instance table against the engine's copy, every 30 frames |
| `rendering/geometry/gpu_instances/validate` | The GPU's per-view instance counts against the CPU's |
| `rendering/limits/forward_renderer/threaded_render_lists_validate` | Every threaded render list against the same list built on the render thread (debug and editor builds only, costs about double) |

## Viewport debug draw modes

Set with `Viewport.debug_draw`. Added by the fork:

| Mode | Shows |
| --- | --- |
| `DEBUG_DRAW_CLUSTER_LOD` | Each cluster LOD group in its own color. Geometry drawn without cluster LOD is gray |
| `DEBUG_DRAW_RECONSTRUCTED_DEPTH` | The depth buffer DLSS Ray Reconstruction rebuilt after denoising |
| `DEBUG_DRAW_DLSS_RR_DIFFUSE_ALBEDO`, `..._SPECULAR_ALBEDO`, `..._NORMAL_ROUGHNESS`, `..._SPECULAR_HIT_DIST` | The input buffers handed to DLSS Ray Reconstruction. Only works while Ray Reconstruction is on |

## Path tracer debug views

`Environment.pathtracing_debug_mode` shows what the path tracer sees instead of the final image. The views are:

| Group | Views |
| --- | --- |
| Surface | Albedo, Diffuse albedo, Specular albedo, Emissive, ORM, Metalness, Roughness, Fresnel F0 |
| Normals and shape | Geometry normals, Final normals, View normals, Normal map, Tangent, Bitangent, UV, Front/back face, Depth |
| Shading | Normal and roughness, Diffuse and specular split, Mirror reflection, BRDF rejection, Specular hit distance |

## DDGI and OSC-GI views

- **DDGI** (`DDGIVolume.debug_mode`): indirect light only, probe irradiance, probe distance, probe states, probe update priority, and cascades.
- **OSC-GI** (`rendering/global_illumination/osc_gi/debug_view`): **Islands** and **Cache Entries**. See [[OSC-GI]].

## Monitors and counters

In the Debugger's Monitors tab and from `Performance.get_monitor()`. All of these lag a few frames.

| Monitor | Counts |
| --- | --- |
| GPU culled instances visible | MultiMesh instances drawn by GPU culling in the main viewport (experimental) |
| Cluster LOD triangles visible | Triangles of the cluster cut inside the camera frustum (experimental) |
| HZB triangles occluded | Cluster triangles rejected by occlusion culling (experimental) |
| Cluster streaming memory used | Bytes of streamed cluster indices on the GPU (experimental) |

`Viewport.get_render_info()` also has **ray tracing counters** (only when ray tracing is on): the number of full BLAS builds this frame, BLAS refits, TLAS instances, triangles built and triangles refit.
From script, `RenderingServer.viewport_get_gpu_geometry_statistics()` returns the GPU geometry counts for a viewport.

## Streamline debugging

`rendering/streamline/streamline_log` turns on Streamline logging, and `rendering/streamline/streamline_imgui` shows Streamline's on-screen debug overlay. See [[Path Tracing and DLSS]].

## Frame timing tools in the repository

The repository's `devtools/test` and `devtools/profile` folders hold benchmark and profiling scripts (scene benchmarks, instance benchmarks, GPU interval timing, a CPU sampling profiler that needs no admin rights, and the stock-compare runner). They are for building from source, see [[Maintainers Guide]].
