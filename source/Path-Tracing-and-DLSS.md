# Path Tracing and DLSS

These come from NVIDIA's RTX branch. The fork keeps them working against the latest Godot and adds to the path tracer.

## Path tracer

**What it is.** A real-time path tracer inside the Forward+ renderer. Instead of approximating light, it shoots rays
from the camera and follows them as they bounce. You get accurate shadows, reflections, glass and indirect light.

**When to use it.**
- Reference images and screenshots.
- Scenes with glass, emissive lights or complex bounce light.
- Checking how close your raster lighting (DDGI, SSAO, etc.) is to "the truth".

**When not to.** It is heavy and noisy. For gameplay on a wide range of hardware, use [[DDGI Global Illumination]]
with the normal renderer.

**Requirements.** Forward+ renderer, **Vulkan** driver, hardware ray tracing GPU. D3D12 has no ray tracing, so the
engine shows a warning and falls back to normal rendering.

### Turn it on

1. Add a `WorldEnvironment`.
2. In its `Environment`, enable **Pathtracing**.
3. Tune the settings:

| Property | Meaning |
| --- | --- |
| `pathtracing_enabled` | On or off |
| `pathtracing_samples_per_pixel` | More samples means less noise and more cost |
| `pathtracing_max_bounces` | How many times light may bounce |
| `pathtracing_denoiser` | `0` none, `1` DLSS Ray Reconstruction |
| `pathtracing_debug_mode` | 22 debug views to inspect what the tracer sees |
| `rendering/pathtracing/max_diffuse_bounces` | Project setting that caps diffuse bounces |

### What it renders (added by this fork)

| Feature | Notes |
| --- | --- |
| StandardMaterial3D albedo, roughness, metallic, normal maps | Supported |
| Emission | Emissive meshes act as **mesh lights** and light the scene |
| Omni, spot, directional lights | With soft shadows from light size |
| Alpha scissor, alpha blend | Traced |
| Refraction (glass) | Traced, with Fresnel. IOR is `1 + 10 x refraction_scale`, so `0.05` gives 1.5 |
| Custom shaders | `fragment()` works through custom hit groups. `vertex()` displacement works if it does not sample textures |
| Depth, height and volumetric fog, `FogVolume` | Supported |
| Custom alpha-blend, additive, billboards | Drawn as a raster overlay on top |

### Try it with the test project

`misc/pathtracer_test_project` builds its test areas in code. Keys: `1` to `7` switch views, `P` toggles the
path tracer, `D` cycles debug modes, `R` toggles Ray Reconstruction, `F` toggles volumetric fog.

## DLSS Super Resolution

**What it is.** NVIDIA's AI upscaler. The game renders at a lower resolution and DLSS rebuilds a sharp full-size image.

**How.** Project Settings > Rendering > Scaling 3D > Mode = **DLSS**. Choose a scale (`0.67` is the Quality preset).
Pick a preset with `rendering/streamline/dlss_preset`.

**When.** Whenever you are GPU bound and have an RTX card. It pairs well with the path tracer and DDGI.

## DLSS Ray Reconstruction

An AI **denoiser** built for ray traced images. Set `Environment.pathtracing_denoiser = 1`. It is the best way to get a
clean image from a low sample count. Preset: `rendering/streamline/dlss_ray_reconstruction_preset`.

## Frame Generation

`Viewport.frame_generation` turns on **DLSS Frame Generation** for a viewport, when available (DLSS 3, NVIDIA only). Needs the Frame Generation DLL, see [[Getting Started]].

## Path tracer settings

Under `rendering/pathtracing/`. Most are caches and speed switches:

| Setting | Default | What it does |
| --- | --- | --- |
| `async_shader_compilation` | on | Compiles ray hit shaders in the background, so a new shader variant does not stall the frame. A fallback shader may show for a moment |
| `use_shader_execution_reordering` | on | NVIDIA Shader Execution Reordering: regroups ray shader work so GPU threads run similar materials together |
| `use_simple_shadows` | off | Shadow rays use cheaper Ray Queries. Fast, but materials with generated or animated alpha can get wrong shadows |
| `deformed_mesh_cache_ttl_frames` | 60 | How long a skinned or displaced mesh's acceleration structure stays cached after it was last visible |
| `multimesh_blas_cache_ttl_frames` | 3600 | The same for merged MultiMesh structures (about a minute at 60 fps) |
| `multimesh_merged_blas_max_triangles` | 65,536 | A MultiMesh surface up to this many triangles (instances times triangles) uses one merged structure. Larger ones fall back to a structure per instance |
| `multimesh_cache_cpu_transforms` | off | Keeps a CPU copy of MultiMesh transforms so the tracer can read them without a GPU readback. Uses more memory |

## Streamline settings

| Setting | Default | What it does |
| --- | --- | --- |
| `rendering/streamline/reflex_frame_limit_us` | 0 (off) | NVIDIA Reflex frame limiter, in microseconds. 60 fps is 16,667 |
| `rendering/streamline/streamline_log` | off | Streamline logging, for debugging |
| `rendering/streamline/streamline_imgui` | off | Streamline's on-screen debug overlay |

The **`Streamline` singleton** gives script access: `get_capability()` asks what Streamline features the machine supports, and `set_parameter()` sets Streamline options.

## Adaptive variable rate shading

`Viewport.vrs_mode` has a fork-added **Adaptive** mode. The GPU picks a shading rate per tile (usually 8x8 or 16x16 pixels) each frame from the previous frame's image: where neighboring pixels are alike, it shades at 2x1, 1x2, 2x2
or up to 4x4 pixels per sample. `rendering/vrs/adaptive_threshold` (default 0.1) sets how large a difference between neighbors it accepts before shading at a lower rate. Higher shades more of the screen at a lower rate. Ignored if the hardware has no VRS.

## Procedural ray traced shapes: RTProceduralInstance3D

A node that adds **axis-aligned boxes** to the path tracer's scene as **procedural geometry**. It has no triangles: a custom intersection shader decides what a ray hits inside each box. It is invisible outside ray tracing, which makes it useful for
spheres, volumes, fractals and other shapes defined by math.

| Property | Meaning |
| --- | --- |
| `bounds` | A list of boxes. Each one is a primitive that intersection shaders see as `gl_PrimitiveID` |
| `size` | If `bounds` is empty, one box of this size centered at the origin |
| `custom_enclosing_aabb`, `expose_aabb_bounds` | Control the box that encloses all of them for culling |
| `is_multi_aabb()` | Whether it uses a list of boxes |

Needs a GPU with hardware ray tracing and path tracing on in the `Environment`. For scripts that build ray tracing structures themselves, `RDAccelerationStructureGeometry` can now describe **AABB geometry** (`TYPE_AABBS`) as well as triangles.

## Debug views

See [[Debugging and Profiling]] for the path tracer's debug modes and the DLSS Ray Reconstruction buffers.

## Reflex and friends

- **NVIDIA Reflex** lowers input latency: `rendering/streamline/reflex_mode`.
- Streamline plugins for **NIS**, **DeepDVC** and **DLSS Frame Generation** load when their DLLs are present.
- **Nsight Aftermath** GPU crash dumps (build option `use_aftermath=yes`).
- Command-line flags: `--gpu-markers`, `--debug-shaders`, `--raytracing-validation`.

> DLSS files are not in the download. See [[Getting Started]] for the one-click installer. License details are in the [third-party licenses](https://github.com/Diginaat/godot/blob/godot-diginaat-main/THIRD_PARTY_LICENSES.md).
