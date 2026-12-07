# Godot fork Diginaat

A community fork of **[Godot Engine](https://github.com/godotengine/godot)** with real-time ray tracing, DDGI, NVIDIA DLSS, PhysX 5, GPU-driven rendering, and native weather. The current source is based on Godot 4.8 RC. The editor identifies itself as **Godot Engine**.

**[Downloads](https://github.com/Diginaat/godot/releases)** · **[Documentation site](https://diginaat.github.io/godot/)** · **[GitHub Wiki](https://github.com/Diginaat/godot/wiki)** · **[Build from source](#building)** · **[Third-party licenses](THIRD_PARTY_LICENSES.md)**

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

This fork brings together three upstreams in one source tree:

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
| Ray-traced lighting | `DDGIVolume` bounce light with baking and dynamic updates, `PlanarReflector3D` mirrors, automatic reflections | [DDGI](https://diginaat.github.io/godot/wiki/DDGI-Global-Illumination.html), [Reflections](https://diginaat.github.io/godot/wiki/Reflections.html) |
| Path tracing and DLSS | A real-time path tracer, DLSS Super Resolution, Ray Reconstruction, Frame Generation, Reflex | [Path Tracing and DLSS](https://diginaat.github.io/godot/wiki/Path-Tracing-and-DLSS.html) |
| Lighting, color and sky | Sized lights, local contact shadows, ACES Reference and Piecewise tone mappers, histogram auto exposure, specular occlusion, physical atmosphere | [Lighting](https://diginaat.github.io/godot/wiki/Lighting-and-Materials.html), [Color](https://diginaat.github.io/godot/wiki/Color-and-Tonemapping.html), [Atmosphere](https://diginaat.github.io/godot/wiki/Atmosphere-and-Sky.html) |
| Large worlds and performance | GPU-driven instances and MultiMesh culling, hierarchical depth occlusion, threaded Forward+ render lists, fewer shader variants, faster node processing and transform updates | [Large Worlds](https://diginaat.github.io/godot/wiki/Large-Worlds-and-GPU-Rendering.html), [Performance](https://diginaat.github.io/godot/wiki/Performance-Tuning.html) |
| PhysX 5.10 | CPU or CUDA GPU rigid bodies, Blast destruction, Flow smoke and fire, particles and fluids, cloth, hair, vehicles, water, ragdolls, and camera and sky effects | [PhysX module](https://diginaat.github.io/godot/wiki/PhysX-Physics.html) |
| Weather and wind | One world wind, local wind zones, and weather that drives sky, rain, fog, lightning and sound | [Weather and Wind](https://diginaat.github.io/godot/wiki/Weather-and-Wind.html) |
| Editor | Modern Compact theme, split workspace, Live Runtime view, one-click DLSS installer | [Editor Features](https://diginaat.github.io/godot/wiki/Editor-Features.html) |
| Debugging | GPU markers, shader debug info, ray tracing validation, debug views and monitors | [Debugging and Profiling](https://diginaat.github.io/godot/wiki/Debugging-and-Profiling.html) |

**Experimental** means a feature works but is still being developed, and its settings and results may change: OSC-GI ([docs](https://diginaat.github.io/godot/wiki/OSC-GI.html)), level streaming ([docs](https://diginaat.github.io/godot/wiki/Level-Streaming.html)), cluster LOD and far-field voxel levels ([docs](https://diginaat.github.io/godot/wiki/Large-Worlds-and-GPU-Rendering.html)), `PXTGI3D` and PhysX hair ([docs](https://diginaat.github.io/godot/wiki/PhysX-Visual-Effects.html)).

New to the fork? Start with [Getting Started](https://diginaat.github.io/godot/wiki/Getting-Started.html) and [What Is Different](https://diginaat.github.io/godot/wiki/What-Is-Different.html).

## Benchmark: this fork vs stock Godot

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

The [**Releases page**](https://github.com/Diginaat/godot/releases) has Windows x64 editors and export templates for standard (GDScript) and .NET (C#) projects. The [v0.11.0 prerelease](https://github.com/Diginaat/godot/releases/tag/Godot4.8-beta-Diginaat-Physx-v0.11.0) includes PhysX GPU, Blast and Flow. Its editor ZIPs say `4.8-RC`, and the binaries report `4.8.rc`; the GitHub tag retains the `4.8-beta` label.

Extract the whole ZIP so the runtime DLLs stay next to the editor. Install the matching `.tpz` through **Editor → Manage Export Templates → Install from File**. Use the .NET editor and .NET 10 SDK for C# project development.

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

**Hardware:** an NVIDIA GPU is optional for general editor use. The path tracer needs Vulkan and hardware ray tracing; DLSS needs compatible NVIDIA RTX hardware and the optional runtime. PhysX GPU dynamics requires a supported CUDA-capable NVIDIA GPU and driver; CPU rigid-body simulation is available as a fallback. Linux x86-64 builds from source.

## Building

### Choose the PhysX build profile

| Profile | SDK build flags | What runs on which processor |
| --- | --- | --- |
| PhysX CPU + Blast + Flow | `--blast --flow` | PhysX rigid bodies and Blast fracture run on the CPU. Flow still uses GPU compute via Godot's RenderingDevice. No CUDA Toolkit is needed. |
| PhysX GPU + Blast + Flow | `--gpu --blast --flow` | Adds CUDA PhysX dynamics and CUDA-only PhysX features, with CPU fallback for rigid bodies. Blast fracture remains on the CPU; PhysX can simulate the fragments on the GPU. Flow still uses RenderingDevice compute. |

`--gpu` controls PhysX only. Blast and Flow use the same SDK builds in both profiles. Flow needs a compatible compute renderer (Vulkan or D3D12 here) and has no CPU simulation mode in this module.

### Windows x64: guided setup

Install **Git**, **Python 3**, **CMake**, **Ninja**, and **Visual Studio 2022** or its Build Tools with **Desktop development with C++** and a Windows SDK. With **Visual Studio 2026**, also install the **MSVC v143 (VS 2022) x64/x86 build tools** for the PhysX and Flow SDKs; use a CMake version that supports your Visual Studio installation. For GPU PhysX, install the **CUDA Toolkit 12.8** and reopen the terminal. For C#, install the **.NET 10 SDK**.

Use an x64 Visual Studio developer shell. To run these PowerShell commands from an **x64 Native Tools Command Prompt**, start `powershell` inside it so it inherits the compiler environment. Check `where.exe cl`, `where.exe cmake`, and `where.exe ninja`. If Visual Studio's bundled Ninja is installed but not on `PATH`, add it from that developer shell:

```powershell
$ninja = Join-Path $env:VSINSTALLDIR 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja'
$env:PATH = "$ninja;$env:PATH"
```

```powershell
git clone -b godot-diginaat-main https://github.com/Diginaat/godot.git godot-dn-main
cd godot-dn-main

# GPU PhysX + Blast + Flow
powershell -ExecutionPolicy Bypass -File devtools\setup\setup_dev_windows.ps1 -Build

# Or: CPU PhysX + Blast + Flow
powershell -ExecutionPolicy Bypass -File devtools\setup\setup_dev_windows.ps1 -Build -NoGpu
```

Run the line for the profile you want. Setup installs SCons, the D3D12 dependencies and AccessKit, builds the SDKs out of tree, and writes their paths and `physx_gpu` into your gitignored `custom.py`. Without CUDA, setup defaults to CPU PhysX. Add `-Mono` to the setup command to also build the .NET editor and C# assemblies. To switch profiles, rerun setup with the desired flags; both PhysX presets can coexist in the same SDK checkout.

For subsequent builds from the repository root:

```powershell
.\devtools\build\build.ps1 -KeepGoing                # Standard editor
.\devtools\build\build.ps1 -Mono -KeepGoing          # .NET editor and assemblies
.\devtools\build\build.ps1 -Target templates         # Standard release and debug templates
.\devtools\build\build.ps1 -Target templates -Mono   # .NET release and debug templates
.\devtools\build\build.ps1 -Target release           # Both editors, all four templates and C# assemblies
```

The editor and templates land in `bin\`. Close any editor running from there before rebuilding. See [the release runbook](devtools/README.md#release) for Windows ZIP and `.tpz` packaging.

### Build the SDKs manually on Windows or Linux

The [SDK helper](modules/godot_physx/misc/build_physx.py) clones NVIDIA's PhysX monorepo at `ovphysx-0.5.11` (PhysX 5.10.0), applies the fork's patches, installs the release PhysX libraries, and runs Blast and Flow's bundled build scripts. `--src` selects the checkout directory; an existing checkout is reused as-is, so use the pinned revision if supplying your own. Keep the default release SDK configuration for the commands below.

On **Windows** use the developer shell described above. For a manual setup, install the engine dependencies before invoking SCons:

```powershell
python -m pip install --user scons
python misc/scripts/install_d3d12_sdk_windows.py
python misc/scripts/install_accesskit.py

# CPU PhysX + Blast + Flow
python modules/godot_physx/misc/build_physx.py --platform windows --blast --flow --src ..\physx-sdk

# Or: GPU PhysX + Blast + Flow
python modules/godot_physx/misc/build_physx.py --platform windows --gpu --blast --flow --src ..\physx-sdk
```

If the Windows GPU build reports that CMake cannot find Ninja or the C/C++ compiler, verify both `ninja.exe` and `cl.exe` resolve in the same developer shell. If CMake cached a failed configure, move aside the generated `physx/compiler/vc17win64-godot-gpu` directory inside the SDK checkout and retry.

On **Linux x86-64**, install the [Godot Linux build dependencies](https://docs.godotengine.org/en/latest/engine_details/development/compiling/compiling_for_linuxbsd.html), plus **Git**, **CMake**, **Clang** for PhysX, and **GCC/G++** for Blast. Install SCons for the Python interpreter you will use below. To retain AccessKit screen reader support, run `python3 misc/scripts/install_accesskit.py`. For GPU PhysX, install the CUDA Toolkit; if `nvcc` rejects your default compiler, set `NVCC_CCBIN` to a CUDA-supported GCC compiler.

```bash
# CPU PhysX + Blast + Flow
python3 modules/godot_physx/misc/build_physx.py --platform linuxbsd --blast --flow --src ../physx-sdk

# Or: GPU PhysX + Blast + Flow
python3 modules/godot_physx/misc/build_physx.py --platform linuxbsd --gpu --blast --flow --src ../physx-sdk
```

The helper prints the exact SDK paths at the end. You can pass them directly to SCons or copy them into a `custom.py` at the Godot repository root:

```python
# Example: Windows GPU build. Use the absolute paths printed by the helper.
physx_sdk = r"C:\src\physx-sdk\physx\install\vc17win64-godot-gpu\PhysX"
physx_gpu = "yes"
blast_sdk = r"C:\src\physx-sdk\blast\_build\windows-x86_64\release\blast-sdk"
flow_sdk = r"C:\src\physx-sdk\flow"
```

For **Windows CPU**, use `vc17win64-godot` and set `physx_gpu = "no"`. For **Linux**, use absolute Linux paths, `linux64-godot-gpu` or `linux64-godot` for the PhysX preset, and `linux-x86_64` in the Blast path. Keep `flow_sdk` pointed at the `flow/` directory itself. Do not mix the CPU preset with `physx_gpu=yes` or leave the GPU flag enabled in `custom.py` when switching to the CPU SDK.

With `custom.py` set:

```powershell
python -m SCons platform=windows target=editor production=yes
```

```bash
python3 -m SCons -j"$(nproc)" platform=linuxbsd target=editor production=yes lto=none
```

To build export templates manually, repeat the SCons command with `target=template_debug` and `target=template_release` using the same SDK settings. For .NET, add `module_mono_enabled=yes` and follow the [C# glue and assemblies instructions](modules/mono/README.md) for the editor. Use matching templates built with this fork rather than stock Godot templates.

### Verify the build

- Check `bin/` for the editor and runtime libraries. A GPU build adds `PhysXGpu_64.dll` (`libPhysXGpu_64.so` on Linux); Blast adds four `NvBlast` libraries, and Flow adds `nvflow` and `nvflowext`. Keep the copied libraries beside the executable. If you switch from GPU to CPU, the previous CUDA library can remain in `bin/`; its presence alone does not mean the new editor can use it.
- In the project, select **PhysX** under **Project Settings → Physics → 3D → Physics Engine** (`physics/3d/physics_engine`). To use CUDA dynamics, enable `physics/physx_3d/simulation/gpu_dynamics`. Run a scene with `--verbose` and check for `PhysX 5.10.0 initialized [GPU].` A CPU run prints `PhysX 5.10.0 initialized.` without the `[GPU]` marker.
- On Windows, run `.\devtools\test\smoke.ps1 -PhysXExample <path-to-example>` (add `-Mono` for .NET). The latest example may require newer module features; revision `16afc6bd5dbe07764716d9ec0120e57e965d24c5` passed the v0.11.0 smoke tests.

See the [PhysX module build and export guide](modules/godot_physx/README.md#building) for optional SDKs, runtime libraries and troubleshooting, the [PhysX setup page](https://diginaat.github.io/godot/wiki/PhysX-Setup-and-Settings.html) for project settings, and [`CUSTOM_BUILD.md`](CUSTOM_BUILD.md) for maintenance and release procedures.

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
