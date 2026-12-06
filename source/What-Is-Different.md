# What Is Different in Diginaat Engine

A one-page cheat sheet of everything this fork adds to stock Godot, with **when to reach for it**.
Each row links to a full page.

> **Experimental** means the feature works but is still being developed. Settings and results may change, and it may have
> rough edges. Try it, but do not build a shipping game on it yet.

> **Back up your project first.** Opening a project with this fork can break it. Your project may no longer open or work in official
> Godot afterwards. Make a copy of the whole project folder before you open it for the first time.

## Rendering and looks

| Tool | What it does | Use it when | Page |
| --- | --- | --- | --- |
| Path tracer | Real-time ray traced image, light computed per pixel | You want reference-quality shots, glass, accurate bounces | [[Path Tracing and DLSS]] |
| DLSS and Ray Reconstruction | Upscaling and denoising by NVIDIA | You want more FPS or a cleaner path traced image | [[Path Tracing and DLSS]] |
| `DDGIVolume` | Ray traced bounce light for the normal renderer | Rooms, caves and interiors look flat or unlit | [[DDGI Global Illumination]] |
| OSC-GI (**experimental**) | Another ray traced GI, stored on surfaces | You want to test a probe-free GI | [[OSC-GI]] |
| `PlanarReflector3D` | Exact mirror and floor reflections | Mirrors, polished floors, water | [[Reflections]] |
| Sized lights and energy-correct shading | Lights with a size shape the highlight; plastic no longer glows at grazing angles | Always on. Set `light_size` for soft, realistic highlights | [[Lighting and Materials]] |
| Contact shadows for all lights | Small shadows where objects touch the ground | Small props look like they float | [[Lighting and Materials]] |
| ACES Reference and Piecewise tonemappers | Film-like color curves | You want a filmic look with control over toe and shoulder | [[Color and Tonemapping]] |
| Histogram auto exposure | Exposure that ignores small bright spots | Auto exposure jumps around when a lamp or the sun enters view | [[Color and Tonemapping]] |
| Physical atmosphere | Planet-scale sky, sunsets, aerial haze | Outdoor scenes with a real sun path | [[Atmosphere and Sky]] |

## World size and speed

| Tool | What it does | Use it when | Page |
| --- | --- | --- | --- |
| GPU-driven instances (on by default) | Draws are culled and built on the GPU | Many meshes, many materials | [[Large Worlds and GPU Rendering]] |
| MultiMesh GPU culling (on by default) | Culls and thins MultiMesh instances on the GPU | Foliage, rocks, debris | [[Large Worlds and GPU Rendering]] |
| Cluster LOD (**experimental**, off by default) | Per-cluster detail chosen on the GPU | Very dense meshes, if you are willing to test | [[Large Worlds and GPU Rendering]] |
| `VoxelField3D` (**experimental**), `GrassField3D` | Far-field voxel levels and GPU grass | Open worlds | [[Large Worlds and GPU Rendering]] |
| Faster scene tree | Node, group and transform work reworked, same API | 10k to 100k+ nodes | [[Performance Tuning]] |
| Fewer shader variants | Compile only the shader variants a material needs | Long first-load stalls, high memory | [[Performance Tuning]] |
| Cached far shadow cascades | Far sun shadows update every few frames | Large outdoor scenes | [[Performance Tuning]] |
| `LevelStreamer3D` (**experimental**) | Loads and unloads parts of a level around the player | Levels too big to hold in memory | [[Level Streaming]] |

## Gameplay systems

| Tool | What it does | Use it when | Page |
| --- | --- | --- | --- |
| PhysX 5 (`PXTGI3D` and hair are **experimental**) | GPU physics, fluid, cloth, destruction, vehicles, water, Flow smoke, sky and camera effects | Heavy or special physics. Eleven pages in the PhysX section | [[PhysX Physics]] |
| `Weather`, `WindServer`, `WindZone3D` | One world wind, plus weather that drives sky, rain, fog, sound | Living outdoor scenes | [[Weather and Wind]] |

## Editor

| Tool | What it does | Page |
| --- | --- | --- |
| Modern Compact theme | New default look and font | [[Editor Features]] |
| Split workspace | Two main panels side by side or stacked | [[Editor Features]] |
| Live Runtime view | The editor viewport follows the running game | [[Editor Features]] |
| Get NVIDIA DLSS... | One-click DLSS installer | [[Getting Started]] |
| Project open warning | Warns that a project may stop working in stock Godot | [[Troubleshooting and FAQ]] |

## Changes you will notice without doing anything

- New projects use **Vulkan**.
- The engine calls itself **Godot Diginaat**.
- Shader caches from older builds are rejected and rebuilt (container version 6). This is normal.
- Auto exposure now meters with a **histogram** by default. Set metering to *Average* for the old look.
- GPU-driven instances and MultiMesh GPU culling are **on by default** (since 0.10.1).
- New export templates are needed after upgrading across 0.10.1.
