<p align="center">
  <img src="docs/images/logo/diginaat-engine-logo-black.png" width="560" alt="Diginaat Engine logo">
</p>

# Diginaat Engine

A community fork of **[Godot Engine](https://github.com/godotengine/godot)** with DDGI, a path tracer, NVIDIA DLSS, PhysX 5, a GPU-driven renderer for big worlds, native weather and a sharper editor.

<sub>*Disclaimer: made in Vibe Code Paradise. I cannot support everyone, so I want developers to fork this, use it as a base to start from, and fix bugs and keep developing it themselves.*</sub>

**[Documentation](https://diginaat.github.io/godot/)** · **[Wiki](https://github.com/Diginaat/godot/wiki)** · **[Download](https://github.com/Diginaat/godot/releases)** · **[Third-party licenses](THIRD_PARTY_LICENSES.md)**

> [!WARNING]
> **Back up your project first.** Opening a project with this engine can break it, and it may no longer open or work in official Godot afterwards. The project manager warns you, but it does not make a backup. Copy your whole project folder before you open it for the first time.

![The editor with the Modern Compact theme: the game runs in the split panel and the 3D editor follows it with the Live Runtime view](docs/images/editor/split_live_subway.jpg)

<sub>The editor: the Modern Compact theme, the game in the split workspace, and the 3D editor following it with the Live Runtime view. Scene: the Godot 4 Overgrown Subway demo (ivy assets by Jaanus Jaggo, CC BY-NC).</sub>

<p align="center">
  <a href="https://godotengine.org">
    <img src="misc/logo/logo_outlined.svg" width="300" alt="Godot Engine logo">
  </a>
  <br>
  <sub>Built on <a href="https://godotengine.org">Godot Engine</a>. Godot logo &copy; 2017 Andrea Calabr&oacute;, <a href="https://creativecommons.org/licenses/by/4.0/">CC BY 4.0</a>. "Godot" is a trademark of the Godot Foundation.</sub>
</p>

Diginaat Engine is a fork of [Godot Engine](https://github.com/godotengine/godot) (`master`, 4.8) that combines three things in one source tree and adds its own work on top:

| Part | Source | What it adds |
| --- | --- | --- |
| Godot Engine | [godotengine/godot](https://github.com/godotengine/godot) `master` | The engine itself, kept up to date with upstream |
| NVIDIA RTX branch | [NVIDIA-RTX/godot](https://github.com/NVIDIA-RTX/godot) `nvidia-pt-dlss` | DLSS through NVIDIA Streamline, a real-time path tracer, Ray Reconstruction, Reflex and Nsight Aftermath |
| PhysX 5 module | [uno1982/godot](https://github.com/uno1982/godot/tree/feature/physx5-module) `feature/physx5-module` | `modules/godot_physx`: NVIDIA PhysX 5 with CUDA GPU dynamics, fluids, cloth, destruction, vehicles and water |

All credit for those features goes to their authors (see [Credits](#credits)). This project is not affiliated with or endorsed by the Godot Foundation or NVIDIA.

## What it adds

Everything is documented on the [documentation site](https://diginaat.github.io/godot/) and the [wiki](https://github.com/Diginaat/godot/wiki). Press **F1** on a class in the editor and its help links to the matching page.

| Area | What you get | Docs |
| --- | --- | --- |
| Ray traced lighting | `DDGIVolume` bounce light with baking, `PlanarReflector3D` mirrors, automatic reflections | [DDGI](https://diginaat.github.io/godot/wiki/DDGI-Global-Illumination.html), [Reflections](https://diginaat.github.io/godot/wiki/Reflections.html) |
| Path tracing and DLSS | A real-time path tracer, DLSS Super Resolution, Ray Reconstruction, Frame Generation, Reflex | [Path Tracing and DLSS](https://diginaat.github.io/godot/wiki/Path-Tracing-and-DLSS.html) |
| Lighting, color and sky | Energy-correct shading, sized lights, contact shadows from all lights, ACES Reference and Piecewise tonemappers, histogram exposure, physical atmosphere | [Lighting](https://diginaat.github.io/godot/wiki/Lighting-and-Materials.html), [Color](https://diginaat.github.io/godot/wiki/Color-and-Tonemapping.html), [Atmosphere](https://diginaat.github.io/godot/wiki/Atmosphere-and-Sky.html) |
| Big worlds and speed | GPU-driven instances, GPU culling, a faster scene tree, fewer shader variants, cached shadows | [Large Worlds](https://diginaat.github.io/godot/wiki/Large-Worlds-and-GPU-Rendering.html), [Performance](https://diginaat.github.io/godot/wiki/Performance-Tuning.html) |
| PhysX 5 | GPU physics, fluids, Flow smoke and fire, cloth, hair, destruction, vehicles, water, boats, ragdolls, sky and camera effects | [PhysX module](https://diginaat.github.io/godot/wiki/PhysX-Physics.html) |
| Weather and wind | One world wind, local wind zones, and weather that drives sky, rain, fog, lightning and sound | [Weather and Wind](https://diginaat.github.io/godot/wiki/Weather-and-Wind.html) |
| Editor | Modern Compact theme, split workspace, Live Runtime view, one-click DLSS installer | [Editor Features](https://diginaat.github.io/godot/wiki/Editor-Features.html) |
| Debugging | GPU markers, shader debug info, ray tracing validation, debug views and monitors | [Debugging and Profiling](https://diginaat.github.io/godot/wiki/Debugging-and-Profiling.html) |

**Experimental** means a feature works but is still being developed, and its settings and results may change: OSC-GI ([docs](https://diginaat.github.io/godot/wiki/OSC-GI.html)), level streaming ([docs](https://diginaat.github.io/godot/wiki/Level-Streaming.html)), cluster LOD and far-field voxel levels ([docs](https://diginaat.github.io/godot/wiki/Large-Worlds-and-GPU-Rendering.html)), `PXTGI3D` and PhysX hair ([docs](https://diginaat.github.io/godot/wiki/PhysX-Visual-Effects.html)).

New to the fork? Start with [Getting Started](https://diginaat.github.io/godot/wiki/Getting-Started.html) and [What Is Different](https://diginaat.github.io/godot/wiki/What-Is-Different.html).

## Benchmark: Diginaat Engine vs stock Godot

<p align="center">
  <img src="docs/benchmarks/stock-compare.png" width="100%" alt="Stock Godot 4.7.2 against this fork: frame time, many instances and physics">
</p>

Same scenes, RTX 5070, 1280x720. More: [Performance Tuning](https://diginaat.github.io/godot/wiki/Performance-Tuning.html) and [`docs/benchmarks/`](docs/benchmarks/stock-compare.md).

## DDGI global illumination: before and after

The same frames rendered four ways with this build's ray traced DDGI
(Forward+, Vulkan, quality High, 1280x720, RTX 3060). Rows: an outdoor street
in sun and sky, a closed house lit only through one window (exposure 6, DDGI
bounce energy 1.5), and the classic color bleeding test room. Without GI the
sky ambient lights every surface the same, even inside the closed house;
DDGI lights it from the window and the sunlit floor, and carries the red and
green walls onto the floor and ceiling.

| No GI | DDGI | DDGI + SSAO, SSIL, SSR | + DLSS Quality |
| --- | --- | --- | --- |
| ![Outdoor street, no GI](docs/images/ddgi/outdoor_off.jpg) | ![Outdoor street, DDGI](docs/images/ddgi/outdoor_ddgi.jpg) | ![Outdoor street, DDGI, SSAO, SSIL and SSR](docs/images/ddgi/outdoor_ddgi_fx.jpg) | ![Outdoor street, DDGI, screen-space effects and DLSS Quality](docs/images/ddgi/outdoor_ddgi_fx_dlss.jpg) |
| ![Interior lit through one window, no GI](docs/images/ddgi/interior_off.jpg) | ![Interior lit through one window, DDGI](docs/images/ddgi/interior_ddgi.jpg) | ![Interior lit through one window, DDGI, SSAO, SSIL and SSR](docs/images/ddgi/interior_ddgi_fx.jpg) | ![Interior lit through one window, DDGI, screen-space effects and DLSS Quality](docs/images/ddgi/interior_ddgi_fx_dlss.jpg) |
| ![Test room, no GI](docs/images/ddgi/room_off.jpg) | ![Test room, DDGI](docs/images/ddgi/room_ddgi.jpg) | ![Test room, DDGI, SSAO, SSIL and SSR](docs/images/ddgi/room_ddgi_fx.jpg) | ![Test room, DDGI, screen-space effects and DLSS Quality](docs/images/ddgi/room_ddgi_fx_dlss.jpg) |

The scenes come from [`misc/ddgi_test_project`](misc/ddgi_test_project);
each row shares one exposure. Details and benchmarks: [DDGI.md](DDGI.md).

The same comparison in a game scene, an overgrown train station under an open
roof. Without GI the sky ambient lights the covered platforms as brightly as
the tracks in the sun; with DDGI they fall into shade, and the light that
reaches them bounces off the sunlit tracks, grass and vines.

| No GI | DDGI |
| --- | --- |
| ![Overgrown train station, no GI](docs/images/ddgi/station_off.jpg) | ![Overgrown train station, DDGI](docs/images/ddgi/station_ddgi.jpg) |

## Downloads

Prebuilt Windows editors and export templates (standard and .NET) are on the
[**Releases page**](https://github.com/Diginaat/godot/releases).
Each release names the Godot version it's based on and this build's own
version: `godot4.8-beta-diginaat-physx-v0.10.3` is build 0.10.3, on Godot
4.8-beta. Releases before 0.9.0 are tagged `...-nvidia-rt-dlss-physx-v...`.

> [!IMPORTANT]
> **The downloads work out of the box. You only need the NVIDIA Streamline SDK
> if you want DLSS.**
>
> NVIDIA DLSS is not included in this repository or in the release downloads,
> because NVIDIA's license doesn't allow redistributing the DLSS, Ray
> Reconstruction, Frame Generation and Reflex runtime files this way.
> The editor, the path tracer, PhysX GPU, Blast and Flow all work without them.
>
> **Only if you want DLSS** (or Ray Reconstruction, Frame Generation or Reflex),
> either:
>
> - click **Get NVIDIA DLSS...** in the editor's menu bar (after Help). It
>   explains each step, asks you to accept NVIDIA's license terms and to confirm
>   the download from GitHub, checks the file's SHA-256, installs the DLLs next
>   to the editor and offers to restart; or
> - download the [NVIDIA Streamline SDK 2.10.0](https://github.com/NVIDIA-RTX/Streamline/releases/tag/v2.10.0)
>   yourself and copy its DLLs next to the editor ([Getting Started](https://diginaat.github.io/godot/wiki/Getting-Started.html)).

**Platform:** the prebuilt downloads are for Windows 10/11 x64 with an NVIDIA RTX GPU. DLSS, Ray Reconstruction and the path tracer need an RTX card, and PhysX GPU dynamics need an NVIDIA GPU with CUDA. Everything else falls back gracefully (PhysX runs on the CPU, rendering without DLSS). Linux x86-64 builds from source, see [Building](#building).
## Building

The setup script checks your tools, builds the PhysX SDK once, writes your `custom.py` and builds the editor. Run it from PowerShell or cmd:

```
git clone -b godot-diginaat-main https://github.com/Diginaat/godot.git godot-diginaat
cd godot-diginaat
powershell -ExecutionPolicy Bypass -File devtools\setup\setup_dev_windows.ps1 -Build
```

On **Linux x86-64**, build the PhysX SDK once (`python modules/godot_physx/misc/build_physx.py --gpu --blast --flow`, put the printed paths in `custom.py`), then:

```
scons -j"$(nproc)" platform=linuxbsd production=yes lto=none target=editor
```

Use `target=template_release` or `template_debug` for export templates, and add `module_mono_enabled=yes` for the C# (.NET) editor.

Full steps, requirements, the optional DLSS files, the .NET editor and packaging: [Getting Started](https://diginaat.github.io/godot/wiki/Getting-Started.html), [PhysX Setup](https://diginaat.github.io/godot/wiki/PhysX-Setup-and-Settings.html) and [`devtools/README.md`](devtools/README.md).

## Demo projects

- **[godot-physx-example](https://github.com/uno1982/godot-physx-example)** by Wild Ox Studios: PhysX scenes (rigid bodies, GPU fluids, Flow smoke and fire).
- **[GameKitDemoGDScript](https://github.com/Diginaat/GameKitDemoGDScript)** and **[GameKitDemoCSharp](https://github.com/Diginaat/GameKitDemoCSharp)**: a playable first-person map with an FPS controller, interaction, weather and PhysX water.

They need this engine. Stock Godot cannot run the PhysX nodes.

## Fork it and make it yours

I will not be able to support all the people who use this, so I want developers to **fork it and take it as their own base**. It is a good place to start from: ray traced lighting, a path tracer, GPU-driven rendering, PhysX and weather already work together on a recent Godot. Fix the bugs you find, add what you need, and keep developing it yourself. Bug reports and pull requests are welcome, but I cannot promise answers or fixes.

The fork tracks three upstreams. The update procedure, conflict rules and smoke tests are in [`CUSTOM_BUILD.md`](CUSTOM_BUILD.md) and the [Maintainers Guide](https://diginaat.github.io/godot/wiki/Maintainers-Guide.html).

## Credits

<img src="misc/logo/icon.svg" alt="Godot Engine logo" width="48" align="left">

- **[Godot Engine](https://godotengine.org)** ([source](https://github.com/godotengine/godot), [documentation](https://docs.godotengine.org)): the engine this fork is built on, made by the Godot Foundation and hundreds of contributors.

<br clear="left">

- **[Wild Ox Studios](https://www.youtube.com/@WildOxStudios)** ([uno1982](https://github.com/uno1982)): the PhysX 5 module (`modules/godot_physx`). This fork only vendors and adapts it. All the PhysX work is theirs. [Module source](https://github.com/uno1982/godot/tree/feature/physx5-module), [example project](https://github.com/uno1982/godot-physx-example).
- **NVIDIA RTX branch** ([NVIDIA-RTX/godot](https://github.com/NVIDIA-RTX/godot), branch [`nvidia-pt-dlss`](https://github.com/NVIDIA-RTX/godot/tree/nvidia-pt-dlss)): the path tracer, DLSS Super Resolution, DLSS Ray Reconstruction, NVIDIA Reflex and Nsight Aftermath, built on the [NVIDIA Streamline SDK](https://github.com/NVIDIA-RTX/Streamline) ([product page](https://developer.nvidia.com/rtx/streamline)). NVIDIA, DLSS, RTX and PhysX are trademarks of NVIDIA Corporation.
- **[Snesmocha](https://github.com/Snesmocha)** (mocha): for all the help with the core optimization of this fork, including the GPU and core engine improvements.

## Licenses

All components and their licenses are listed in
[**`THIRD_PARTY_LICENSES.md`**](THIRD_PARTY_LICENSES.md). In short:

- Godot Engine and this fork's changes: MIT, see [`LICENSE.txt`](LICENSE.txt)
  and [`COPYRIGHT.txt`](COPYRIGHT.txt).
- NVIDIA PhysX, Blast and Flow: BSD-3-Clause, see
  [`modules/godot_physx/PHYSX-LICENSE.md`](modules/godot_physx/PHYSX-LICENSE.md)
  and [`misc/dist/licenses/`](misc/dist/licenses/) (Blast also uses Boost and
  V-HACD, licenses there too).
- NVIDIA Streamline SDK headers: MIT, see
  [`thirdparty/streamline/LICENSE.txt`](thirdparty/streamline/LICENSE.txt).
- NVIDIA DLSS, Reflex and the Streamline runtime DLLs: **not included**.
  They're under NVIDIA's own license terms, which come with the
  [SDK download](https://github.com/NVIDIA-RTX/Streamline/releases/tag/v2.10.0).
- Microsoft DirectX Agility SDK (`D3D12Core.dll`, `d3d12SDKLayers.dll`, in the
  release zips only): Microsoft DirectX license, see
  [`misc/dist/licenses/`](misc/dist/licenses/).

This fork is not affiliated with or endorsed by the Godot Foundation or
NVIDIA. For general Godot documentation, see
[docs.godotengine.org](https://docs.godotengine.org), and for the upstream
project README, see
[godotengine/godot](https://github.com/godotengine/godot#readme).
