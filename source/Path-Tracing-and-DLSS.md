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

## Reflex and friends

- **NVIDIA Reflex** lowers input latency: `rendering/streamline/reflex_mode`.
- Streamline plugins for **NIS**, **DeepDVC** and **DLSS Frame Generation** load when their DLLs are present.
- **Nsight Aftermath** GPU crash dumps (build option `use_aftermath=yes`).
- Command-line flags: `--gpu-markers`, `--debug-shaders`, `--raytracing-validation`.

> DLSS files are not in the download. See [[Getting Started]] for the one-click installer. License details are in the [third-party licenses](https://github.com/Diginaat/godot/blob/godot-diginaat-main/THIRD_PARTY_LICENSES.md).
