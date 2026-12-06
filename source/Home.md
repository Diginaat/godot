![Diginaat Engine](images/logo/diginaat-engine-logo-black.png)

# Welcome to Diginaat Engine

**Diginaat Engine** is a community fork of [Godot Engine](https://github.com/godotengine/godot) (based on 4.8-beta) that adds
DDGI, a path tracer, NVIDIA DLSS, PhysX 5 physics, a much faster renderer for big worlds, a native weather
system, and a more comfortable editor.

<sub>*Disclaimer: made in Vibe Code Paradise. I cannot support everyone, so I want developers to fork this, use it as a base to start from, and fix bugs and keep developing it themselves.*</sub>

This wiki teaches you **what each new tool does, how to turn it on, and when it is the right choice.**
It only covers what is in the main branch, `godot-diginaat-main`.

> **Back up your project first.** Opening a project with this fork can break it. Your project may no longer open or work in official
> Godot afterwards. Make a copy of the whole project folder before you open it for the first time.

> New here? Read [[Getting Started]] first, then skim [[What Is Different]]. It is a one-page cheat sheet.

## Pick what you want to do

| I want to... | Read this |
| --- | --- |
| Download it and run it | [[Getting Started]] |
| See every change on one page | [[What Is Different]] |
| Make my scene look better | [[Lighting and Materials]], [[DDGI Global Illumination]], [[Reflections]] |
| Get photo-like images | [[Path Tracing and DLSS]] |
| Fix exposure, colors, sky | [[Color and Tonemapping]], [[Atmosphere and Sky]] |
| Build a huge open world | [[Large Worlds and GPU Rendering]], [[Level Streaming]] |
| Get more FPS | [[Performance Tuning]] |
| Add rain, wind and storms | [[Weather and Wind]] |
| Use GPU physics, cloth, fluids, vehicles | [[PhysX Physics]] (the PhysX section) |
| Work comfortably in the editor | [[Editor Features]] |
| Fix a problem | [[Troubleshooting and FAQ]] |
| Keep the fork updated or make a release | [[Maintainers Guide]] |

## The big picture

The fork combines three sources in one tree, then adds its own work on top.

| Part | From | What it brings |
| --- | --- | --- |
| Godot Engine | [godotengine/godot](https://github.com/godotengine/godot) `master` | The engine itself, kept up to date |
| NVIDIA RTX branch | [NVIDIA-RTX/godot](https://github.com/NVIDIA-RTX/godot) | DLSS, Ray Reconstruction, Reflex, a real-time path tracer |
| PhysX 5 module | [uno1982/godot](https://github.com/uno1982/godot/tree/feature/physx5-module) (Wild Ox Studios) | GPU physics, fluids, cloth, destruction, vehicles, water |
| **This fork's own work** | Diginaat | DDGI, reflections, lighting and color science, atmosphere, GPU-driven rendering, faster scene tree, weather, level streaming, OSC-GI, editor upgrades |

## Licenses

The code is MIT licensed. PhysX, Blast and Flow are BSD-3-Clause, and NVIDIA's DLSS files are not included and stay under NVIDIA's own terms. The Godot logo is copyright 2017 Andrea Calabró, licensed [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). "Godot" is a trademark of the Godot Foundation. Every component and its license is listed in the [third-party licenses](https://github.com/Diginaat/godot/blob/godot-diginaat-main/THIRD_PARTY_LICENSES.md).

## Credits

- <img src="images/credits/godot-icon.svg" alt="Godot Engine logo" width="28" align="absmiddle"> **[Godot Engine](https://godotengine.org)** ([source](https://github.com/godotengine/godot), [documentation](https://docs.godotengine.org)): the engine this fork is built on, made by the Godot Foundation and its contributors.
- **PhysX module:** made by **[Wild Ox Studios](https://www.youtube.com/@WildOxStudios)** ([uno1982](https://github.com/uno1982)). See [[PhysX Physics]] for their links.
- **NVIDIA RTX branch** ([NVIDIA-RTX/godot](https://github.com/NVIDIA-RTX/godot), branch [`nvidia-pt-dlss`](https://github.com/NVIDIA-RTX/godot/tree/nvidia-pt-dlss)): the path tracer, DLSS Super Resolution, DLSS Ray Reconstruction, NVIDIA Reflex and Nsight Aftermath, built on the [NVIDIA Streamline SDK](https://github.com/NVIDIA-RTX/Streamline) ([product page](https://developer.nvidia.com/rtx/streamline)).
- **[Snesmocha](https://github.com/Snesmocha)** (mocha): for all the help with the core optimization of this fork, including the GPU and core engine improvements.

## Experimental features

Some tools are still in development. Their pages or sections start with an **Experimental** notice. Try them, give feedback, but do
not build a shipping game on them yet.

| Feature | Page |
| --- | --- |
| OSC-GI | [[OSC-GI]] |
| Cluster LOD, far-field voxel levels (`VoxelField3D`) | [[Large Worlds and GPU Rendering]] |
| `PXTGI3D` (PhysX global illumination) | [[PhysX Visual Effects]] |
| `PhysXGroom3D` (strand hair) | [[PhysX Cloth and Hair]] |
| Level streaming (`LevelStreamer3D`) | [[Level Streaming]] |

## Fork it and make it yours

> **This is a base for you to build on.** I will not be able to support all the people who use it. I want developers to **fork it, take it as their own starting point, and fix bugs and keep developing it themselves.** It is a good base: ray traced lighting, a path tracer, GPU-driven rendering, PhysX and weather already work together on a recent Godot. Bug reports and pull requests are welcome, but I cannot promise answers or fixes.
>
> To keep your fork current, read the [[Maintainers Guide]].

## Three rules to remember

1. **Most new rendering features need the Forward+ renderer on Vulkan.** New projects already default to Vulkan.
2. **Ray traced features need a GPU with hardware ray tracing** (NVIDIA RTX, and others that support Vulkan ray queries).
3. **Everything is opt-in or safe by default.** Existing scenes still load. When a feature cannot run on your hardware, the
   engine falls back instead of crashing.

*Diginaat Engine is an independent community fork. It is not affiliated with or endorsed by the Godot Foundation or NVIDIA. "Godot" is a trademark of the Godot Foundation; "NVIDIA", "DLSS", "RTX" and "PhysX" are trademarks of NVIDIA Corporation. They are used here only to describe what the fork is based on and works with. All credit for the base features goes to the Godot contributors, NVIDIA's RTX team, and Wild Ox Studios (uno1982).*
