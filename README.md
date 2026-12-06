# Feel free to take this fork and do what ever you want with it its open source <3
# Vibe Coded with Claude and OpenCode
# Godot Engine with DDGI, NVIDIA DLSS, path tracing and PhysX 5

![The editor with the Modern Compact theme: the game runs in the split panel and the 3D editor follows it with the Live Runtime view](docs/images/editor/split_live_subway.jpg)

<sub>The editor in this build: the Modern Compact theme, the game running in
the split workspace, and the 3D editor following it with the Live Runtime
view. Scene: the Godot 4 Overgrown Subway demo (ivy assets by Jaanus Jaggo,
CC BY-NC).</sub>

<p align="center">
  <a href="https://godotengine.org">
    <img src="misc/logo/logo_outlined.svg" width="300" alt="Godot Engine logo">
  </a>
</p>

This is a fork of [Godot Engine](https://github.com/godotengine/godot) (`master`,
4.8-beta) that combines three things in one source tree:

| Part | Source | What it adds |
| --- | --- | --- |
| Godot Engine | [godotengine/godot](https://github.com/godotengine/godot) `master` | The engine itself, kept up to date with upstream. |
| NVIDIA RTX branch | [NVIDIA-RTX/godot](https://github.com/NVIDIA-RTX/godot) `nvidia-pt-dlss` | DLSS through NVIDIA Streamline, a real-time path tracer with DLSS Ray Reconstruction, Reflex, and Nsight Aftermath crash dumps. |
| PhysX 5 module | [uno1982/godot](https://github.com/uno1982/godot/tree/feature/physx5-module) `feature/physx5-module` | `modules/godot_physx`: an NVIDIA PhysX 5 physics server with CUDA GPU dynamics, plus GPU fluid, cloth, soft bodies, destruction, vehicles and water. |

All credit for those features goes to their authors: the Godot contributors,
NVIDIA's RTX team, and the PhysX module's author. This fork merges them,
fixes the conflicts between them, and keeps them building against the latest
Godot `master`.

## Godot Diginaat fork vs Stock Godot. benchmark

<p align="center">
  <img src="docs/benchmarks/stock-compare.png" width="100%">
</p>


## PhysX module by Wild Ox Studios

<p>
  <a href="https://www.youtube.com/@WildOxStudios">
    <img src="https://yt3.googleusercontent.com/ytc/AIdro_mRiIqNDV8Cx8l-2ze-wKUb9tczLXpsajPuE37jikCundo=s160-c-k-c0x00ffffff-no-rj" width="80" height="80" align="left" alt="Wild Ox Studios logo">
  </a>
</p>

The PhysX 5 module (`modules/godot_physx`) is made by **Wild Ox Studios**
([uno1982](https://github.com/uno1982) on GitHub). This fork only vendors and
adapts it; all the PhysX work is theirs.

- **YouTube:** [Wild Ox Studios](https://www.youtube.com/@WildOxStudios), for
  videos of the module in action.
- **Module source:** [uno1982/godot](https://github.com/uno1982/godot/tree/feature/physx5-module) (`feature/physx5-module`)
- **Example project:** [uno1982/godot-physx-example](https://github.com/uno1982/godot-physx-example),
  demo scenes and benchmarks for the module. See [Try the PhysX example project](#try-the-physx-example-project).

<br clear="left">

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
>   yourself and copy its DLLs next to the editor ([step 5 below](#5-optional-add-the-nvidia-streamline-dlls-only-for-dlss)).

**Platform:** Windows 10/11 x64 with an NVIDIA RTX GPU. DLSS, Ray
Reconstruction and the path tracer need an RTX card. PhysX GPU dynamics need an
NVIDIA GPU with CUDA. Everything else falls back gracefully (PhysX runs on the
CPU, rendering without DLSS).

## What's inside

### NVIDIA DLSS, path tracing and Streamline (from NVIDIA-RTX/godot)

- **DLSS Super Resolution** as a 3D scaling mode (Project Settings >
  Rendering > Scaling 3D > Mode = DLSS), with selectable presets
  (`rendering/streamline/dlss_preset`).
- **Real-time path tracer** in the Forward+ renderer: enable it per
  `Environment` (`pathtracing_enabled`, samples per pixel, max bounces, debug
  views). It uses hardware ray tracing pipelines, so it needs the **Vulkan**
  driver (Godot's D3D12 driver has no ray tracing).
- Path tracer additions in this fork: StandardMaterial3D emission, alpha
  scissor, alpha blending and refraction (glass) are traced; emissive meshes
  light the scene as mesh lights; custom shader `vertex()` displacement and
  volumetric fog / `FogVolume` show up. Details and limits:
  [`PATHTRACER_TESTING.md`](PATHTRACER_TESTING.md).
- **DLSS Ray Reconstruction** as the path tracer's denoiser
  (`Environment.pathtracing_denoiser = 1`).
- **NVIDIA Reflex** low-latency modes (`rendering/streamline/reflex_mode`).
- Streamline plugins for NIS, DeepDVC and DLSS Frame Generation are loaded when
  their DLLs are present.
- **Nsight Aftermath** GPU crash dumps (`use_aftermath=yes` at build time),
  plus `--gpu-markers`, `--debug-shaders` and `--raytracing-validation`
  command-line flags.

### DDGI ray traced global illumination

- **`DDGIVolume` node** for Forward+ Vulkan scenes: place the GI volume in the
  scene like any other 3D node and resize its width, height and depth directly
  in the editor viewport.
- Real-time ray traced diffuse GI using the fork's hardware ray tracing path.
  Probes update over time, support moving lights and dynamic geometry, and can
  show debug views for indirect light, probe irradiance, distance, states,
  update priority and cascades.
- Environment DDGI inspector controls are hidden; use `DDGIVolume` as the
  standard authoring workflow. A WorldEnvironment is still required because the
  renderer stores DDGI state on the active environment RID.
- Default `DDGIVolume` values are set for gameplay-sized rooms:
  size `60.264 x 5.774 x 62.86 m`, probe spacing `2 m`, `3` cascades,
  energy `1.0`, normal bias `0.1`, view bias `0.3`, hysteresis `0.95`, probe
  relocation/classification off.

### Reflections (Forward+)

- **`PlanarReflector3D` node**: exact mirror and floor reflections by pixel
  projection, plus a mirror pass that renders the reflected camera's view for
  the mirror that covers most of the screen, so a mirror shows the room
  behind the player, live.
- **Automatic reflections with `DDGIVolume`**: planar reflectors on glossy
  floors, water and mirrors, and a box-projected reflection probe for the
  volume, with no scene setup.
- Reflection probes are captured within a per-frame face budget, scaled by
  DDGI's lighting, and the reflection atlas grows on demand.
- Distance limits for reflectors and the mirror pass
  (`rendering/global_illumination/reflections/planar_max_distance`,
  `planar_mirror_max_distance`). Details: [REFLECTIONS.md](REFLECTIONS.md).

### Editor

- **Modern Compact theme** (the default for new editor settings): neutral
  charcoal surfaces, blue for interactive states, one-pixel outlines, six-pixel
  corners, and rounded popups. A gray variant, Modern Compact Gray, is in
  Editor Settings > Interface > Theme. The UI font is
  [Atkinson Hyperlegible Next](https://www.brailleinstitute.org/freefont/),
  with Inter as the fallback for other scripts.
- **Split workspace**: a second main screen panel next to the main screen.
  Drag a main screen tab (for example Game) into it to see the game and the 3D
  editor at the same time. Side by side or stacked, swappable, and saved with
  the editor layout. Details: [SPLIT_WORKSPACE.md](SPLIT_WORKSPACE.md).
- **Live Runtime view**: the **Live** toggle in the 2D and 3D toolbars makes
  the editor viewport show the running game (moving, spawned and removed
  objects) while the editor camera stays free. The edited scene is never
  changed. Both are also proposed upstream in
  [godotengine/godot#125218](https://github.com/godotengine/godot/pull/125218).
- **Compatibility warning**: the first time this build opens a project, the
  project manager warns that the project can break (it may no longer work in
  official Godot). Back up the project yourself if you want a working copy.

### Large-world geometry (Forward+)

For open worlds with many meshes and instances. Since 0.10.1 the GPU
instance path, MultiMesh GPU culling and cluster LOD are on by default
(`rendering/geometry/*` project settings); the far-field and grass nodes are
used by adding them.

- **GPU-driven instances**: ordinary `MeshInstance3D` nodes are drawn from a
  persistent GPU instance table, culled on the GPU into indirect draws,
  shadow casters included, with HZB occlusion and per-material parameter
  tables. In the 100k-instance benchmark the render thread's CPU time went
  from 22 to 1.5 ms; with 10k distinct materials, 8,776 draws became 11.

- **GPU culling for MultiMeshes**: frustum and instance culling, per-instance
  index LOD, distance thinning and optional HZB occlusion.
- **Cluster LOD** (`MeshClusterData`): a cluster hierarchy cooked at import,
  selected on the GPU by projected error, with HZB occlusion and a two-pass
  depth pre-pass. Import writes `.clodpages` page files that stream within a
  memory budget.
- **Far field**: `VoxelProxyBuilder` splat proxies and `VoxelField3D` GPU
  voxel levels.
- **`GrassField3D`**: GPU-generated grass with level of detail rings.

### Weather and wind

Native C++ weather (`modules/weather`). Details: [WEATHER.md](WEATHER.md).

- **One world wind** (`WindServer`) with gusts that travel with the wind,
  direction swing and turbulence. Grass (`GrassField3D`'s default material),
  trees through the built-in `res://.builtin/wind.gdshaderinc`, PhysX cloth
  (`PhysXCloth3D.use_global_wind`) and rigid bodies (`WindReceiver3D`) all
  follow it.
- **`WindZone3D`**: local wind in a sphere or a box: fans, downdrafts,
  downwash, blasts, vortices, and calm shelters.
- **`Weather` node**: picks a weather type by name and blends between them.
  Types are `WeatherProfile` resources in a `WeatherLibrary` (11 built in), so
  a new type needs no code.
- **Effects** (`WeatherEffect` resources, also scriptable): sun, sky light
  and fog; sky and clouds (`WeatherSkyMaterial`); GPU rain with occlusion and
  wet surfaces (puddles, ripples, water running down walls, dry under cover);
  ground haze and mist motes; lightning; and rain, wind and thunder sound
  synthesized once per run.

### Performance

- **Fewer shader and pipeline permutations** (Forward+): scene shader
  variants compile per feature group (motion vectors, lightmaps, VoxelGI,
  SDFGI, separate specular, dual-paraboloid shadows, baking, multiview)
  when a feature is first used, not all at once; each material skips the
  variants it can never draw with; transparent pipelines no pass draws
  are no longer precompiled. With 120 new materials in one frame (RTX
  3060), compiled variants went from 3,556 to 472, the first-load stall
  from 146 to 95 s (Vulkan) and 239 to 96 s (D3D12), the cached stall from
  2.4 to 0.65 s, and memory from 353 to 84 MB. Images are unchanged.
- **Scene tree and nodes**: groups, the children cache, Node3D transform
  propagation and the process loop were reworked inside the existing node
  structures, with the same API. At 100k nodes, scene instancing is 10.7x
  faster, freeing and adding nodes in groups 11.4x, moving every node of a
  tree 41% faster and 100k processing nodes 44% faster.
- **Core containers**: lock-free RID ownership checks, one allocation per
  `HashSet`, a byte hash for String keys and SSE `DynamicBVH` volumes.
- **Far directional cascades kept between frames**: the far shadow cascades
  of a directional light render every few frames, staggered
  (`rendering/lights_and_shadows/directional_shadow/far_cascade_update_interval`,
  default 4). In a large valley test scene (RTX 3060, Vulkan) shadows went from
  3.53 to 2.03 ms.
- **Coarser mesh LODs for shadow casters**
  (`rendering/mesh_lod/lod_change/shadow_threshold_scale`, default 4): near
  casters keep their detailed LOD, distant ones cast with coarser LODs.
  Shadows 2.02 to 1.62 ms in the same scene.
- `VoxelField3D` and `GrassField3D` no longer capture a GPU timestamp per
  field, which made their GPU work run one field after another (valley frame
  10.4 to 7.5 ms). The rain's collision height field no longer re-renders
  every frame.

### PhysX 5 (from the godot_physx module)

Select it in Project Settings > Physics > 3D > Physics Engine = `PhysX`. Every
standard 3D physics node keeps working. On top of that:

- GPU rigid-body dynamics on NVIDIA GPUs (CUDA), with automatic CPU fallback.
- `PhysXParticleFluid3D` (GPU fluid with surface meshing), `PhysXGranular3D`
  (sand and snow), `PhysXGas3D` (smoke and fire), `PhysXCloth3D`, GPU soft
  bodies for the stock `SoftBody3D`, `PhysXChunkEmitter3D` debris.
- `PhysXDestructible3D`: runtime mesh fracture with NVIDIA Blast, plus an
  in-editor fracture tool (right-click a MeshInstance3D or a mesh file, then
  **Fracture with Blast...**).
- `PhysXFlow3D` and `PhysXFlowEmitter3D`: NVIDIA Flow sparse-grid smoke, fire
  and dust.
- `PhysXSkinnedCloth3D`: cloth on animated characters, with wind and
  collision inputs.
- Active ragdolls: joint drives (through the `PhysX` singleton) that pull a
  ragdoll's joints toward an animated pose.
- Vehicles (`PhysXVehicle3D`, `PhysXMotorcycle3D`, `PhysXTank3D`) with engine
  drives, water (`PhysXWaterSurface3D`, FFT ocean, caustics) and boats
  (`PhysXBuoyancy3D`, `PhysXBoat3D`, wakes and spray).
- `PXTGI3D` (experimental): global illumination from the module, with
  emissive surfaces as lights. Plus camera effects: `PhysXLensDirt3D`,
  `PhysXLensFlare3D` and `PhysXLightShafts3D`.

The module's full documentation is in
[`modules/godot_physx/README.md`](modules/godot_physx/README.md).

#### Try the PhysX example project

The module's author, [Wild Ox Studios](https://www.youtube.com/@WildOxStudios),
publishes a demo and benchmark project:
**[uno1982/godot-physx-example](https://github.com/uno1982/godot-physx-example)**.
It only works with an editor that includes the PhysX module, such as this one.

1. Download or clone it:
   ```
   git clone https://github.com/uno1982/godot-physx-example.git
   ```
2. Open its `project.godot` with this editor. PhysX is already selected as the
   physics engine.
3. Pick a scene by what it needs:
   - `cpu/`: rigid bodies, joints, characters, areas, queries. Works everywhere.
   - `gpu/`: GPU particle fluids. Needs an NVIDIA GPU with CUDA; the release
     editors are built with `physx_gpu=yes`.
   - `flow/`: NVIDIA Flow smoke, fire and dust. The release editors include
     Flow (`nvflow.dll`, `nvflowext.dll`).

The log shows `PhysX 5.10.0 initialized [GPU]` when GPU dynamics are active.

#### Try the GameKit demo projects

GameKit is a set of modular first-person game systems built on this engine: a
Source-style FPS controller (stairs, slide, mantle, ladders, swimming),
interaction, moving platforms, PhysX water with caustics and reflections, a
camera lens look and dynamic weather. The demo project is a playable map that
shows every module, and it comes in two versions:

| Project | Language | Editor |
| --- | --- | --- |
| **[Diginaat/GameKitDemoCSharp](https://github.com/Diginaat/GameKitDemoCSharp)** | C# | .NET (mono) editor; press **Build**, then **F5** |
| **[Diginaat/GameKitDemoGDScript](https://github.com/Diginaat/GameKitDemoGDScript)** | GDScript | Any editor from the releases; press **F5** |

Both have the same scenes. The main scene is
`addons/gamekit_demo/scenes/gamekit_demo.tscn`, and each feature has its own
station scene in `addons/gamekit_demo/stations/` that you can drag into your
own map:

| Scene | Shows |
| --- | --- |
| `surfaces.tscn` | Footstep sounds and friction per surface (concrete, metal, wood, grass, ice, mud) |
| `stairs.tscn` | Stairs and a 25° slope |
| `interaction.tscn` | A button that opens a sliding door, and crates to pick up and throw |
| `ladder.tscn` | A ladder tower |
| `platforms.tscn` | An elevator and a turntable |
| `abilities.tscn` | Mantle blocks and slide beams |
| `weather.tscn` | A shelter that stays dry in the rain (F7 cycles the weather) |
| `pool.tscn` | A swimmable PhysX water pool with caustics |

They need this engine: the water uses `PhysXWaterSurface3D`, so stock Godot
won't run them.

### Changes in this fork

- Merged with Godot `master` (currently `b47a795aa5`, 4.8-beta), with every
  conflict resolved by hand (both sides kept). The PhysX module is at
  `92da57bda8`. The NVIDIA path tracer and DLSS code stays at NVIDIA's
  `135dff3887`; NVIDIA's November 2026 rewrite of that branch is not merged
  yet. The current state of each source is in the sync log in
  [`CUSTOM_BUILD.md`](CUSTOM_BUILD.md).
- Shader container format bumped to version 6, so shader caches from older
  builds are rejected instead of crashing D3D12 startup.
- New projects default to the Vulkan driver on Windows, because the path
  tracer needs it. Requesting path tracing on D3D12 prints an explanatory
  warning.
- Windows export templates (standard and .NET). Exported games get the
  PhysX, Blast and Flow DLLs, and the DLSS files when the editor has them
  installed (export options `native_runtime/include_physx_libraries` and
  `native_runtime/include_nvidia_dlss`).
- `devtools/package/package_editor_win64.ps1` and
  `devtools/package/package_templates_win64.ps1` package the release editors
  and export templates with all runtime DLLs.
- [`CUSTOM_BUILD.md`](CUSTOM_BUILD.md) is the maintenance runbook for keeping
  the three sources in sync.

## Building on Windows

### 1. Prerequisites

- **Visual Studio 2022** (or Build Tools) with the "Desktop development with
  C++" workload and a Windows SDK.
- **Python 3** and **SCons**: `python -m pip install scons`.
- **Git** and **CMake** (the PhysX SDK builds with CMake).
- **CUDA Toolkit 12.8**, only for PhysX GPU dynamics:
  `winget install Nvidia.CUDA --version 12.8`. Open a new terminal afterwards
  so `CUDA_PATH` is set.
- **.NET SDK 8 or newer**, only for the C# (.NET) editor.
- The **D3D12 build dependencies** (Mesa NIR and the Agility SDK), once:
  ```
  python misc/scripts/install_d3d12_sdk_windows.py
  ```

### 2. Get the source and set up

```
git clone -b godot-diginaat-main https://github.com/Diginaat/godot.git godot-rtx
cd godot-rtx
powershell -ExecutionPolicy Bypass -File devtools\setup\setup_dev_windows.ps1 -Build
```

The setup script checks the tools from step 1, installs SCons and the D3D12
dependencies, sets the git remotes, builds the PhysX SDK (with Blast and
Flow, and GPU dynamics when the CUDA Toolkit is installed) in a `physx-sdk`
folder next to the repository, writes the SDK paths into `custom.py` and
builds the editor into `bin\godot.windows.editor.x86_64.exe`. Running it again
skips what is already done. All developer scripts (build, smoke tests, DDGI
tests, release packaging) are described in
[`devtools/README.md`](devtools/README.md).

### 3. Build the PhysX SDK by hand (what the setup does)

```
python modules/godot_physx/misc/build_physx.py --gpu --blast --flow
```

Leave out `--gpu` for a CPU-only build. `--blast` also builds the NVIDIA Blast
SDK (destruction) and `--flow` NVIDIA Flow (smoke and fire); the release
editors include both. The script prints the `physx_sdk=`, `blast_sdk=` and
`flow_sdk=` paths; put them into `custom.py` (or pass them to SCons).

### 4. Build the editor

```
devtools\build\build.ps1
:: or directly
python -m SCons platform=windows target=editor production=yes
```

- Run it from PowerShell or cmd, not Git Bash (SCons can't find the D3D12
  dependencies there).
- Without `custom.py` (or the SDK arguments) the editor builds without PhysX.
- The editor lands in `bin\godot.windows.editor.x86_64.exe`.
  `PhysXGpu_64.dll` and the Blast and Flow DLLs are copied next to it
  automatically.

### 5. Optional: add the NVIDIA Streamline DLLs (only for DLSS)

**Skip this step unless you want DLSS, Ray Reconstruction, Frame Generation or
Reflex.** Everything else works without it.

Streamline's runtime DLLs are not in this repository; NVIDIA distributes them
in the Streamline SDK. This source is built against **Streamline SDK 2.10.0**
(see `thirdparty/streamline/include/sl_version.h`).

The easy way: in the editor, click **Get NVIDIA DLSS...** in the menu bar and
follow the dialog. It does the steps below for you. To do them by hand:

1. Download **Streamline SDK 2.10.0** from NVIDIA:
   [github.com/NVIDIA-RTX/Streamline/releases/tag/v2.10.0](https://github.com/NVIDIA-RTX/Streamline/releases/tag/v2.10.0).
   Product page: [developer.nvidia.com/rtx/streamline](https://developer.nvidia.com/rtx/streamline).
2. From the SDK's `bin\x64` folder, copy these files into this repository's `bin\`
   folder, next to the editor:
   - `sl.interposer.dll` and the other `sl.*.dll` plugins,
   - `nvngx_dlss.dll` (DLSS), `nvngx_dlssd.dll` (Ray Reconstruction),
     `nvngx_dlssg.dll` (Frame Generation), `nvngx_deepdvc.dll`,
   - `NvLowLatencyVk.dll` (Reflex on Vulkan),
   - the license files (`nvngx_dlss.license.txt`, `reflex.license.txt`,
     `nis.license.txt`).
3. Use the **release** DLLs from `bin\x64`, not `bin\x64\development`. The
   development DLLs are unsigned debug builds with an on-screen overlay. They're
   for debugging only and must not be shipped.

Without these DLLs the editor runs normally, including the path tracer and
PhysX GPU. Only DLSS, Ray Reconstruction, Frame Generation and Reflex are
unavailable.

### 6. Optional: C# (.NET) editor

```
devtools\build\build.ps1 -Mono
```

This produces `bin\godot.windows.editor.x86_64.mono.exe` and the
`bin\GodotSharp` folder with the C# API assemblies.

### 7. Optional: package a distributable zip

```
powershell -File devtools/package/package_editor_win64.ps1          # standard editor
powershell -File devtools/package/package_editor_win64.ps1 -Mono    # .NET editor
```

The zip goes to `dist\`. It contains the editor, `PhysXGpu_64.dll`, the Blast
DLLs (`NvBlast*.dll`), the Flow DLLs (`nvflow.dll`, `nvflowext.dll`), the D3D12
Agility SDK DLLs, all license files, a notice explaining where to get NVIDIA
DLSS and, for .NET, the `GodotSharp` folder. It does **not** include NVIDIA's
Streamline/DLSS runtime files, so it's safe to share. `-WithNvidiaRuntime`
adds them for your own machines only; don't publish that zip (see
[`THIRD_PARTY_LICENSES.md`](THIRD_PARTY_LICENSES.md)).

Export templates: build them with `devtools\build\build.ps1 -Target templates`
(add `-Mono` for .NET), then package them into a `.tpz` with
`devtools/package/package_templates_win64.ps1` (`-Mono` for .NET). Install
the `.tpz` in the editor with Editor > Manage Export Templates > Install from
File.

## Using the features

- **DLSS** (needs the optional Streamline DLLs from step 5): Project Settings >
  Rendering > Scaling 3D > Mode = DLSS. Pick a scale, for example 0.67 for
  Quality.
- **Path tracing:** use the Forward+ renderer with the Vulkan driver, add a
  `WorldEnvironment`, and in its `Environment` enable **Pathtracing**. In
  GDScript:
  ```gdscript
  var env: Environment = $WorldEnvironment.environment
  env.pathtracing_enabled = true
  env.pathtracing_samples_per_pixel = 1
  env.pathtracing_max_bounces = 2
  env.pathtracing_denoiser = 1  # DLSS Ray Reconstruction (needs step 5); 0 = none
  ```
- **Split workspace:** right-click a main screen tab (for example Game) and,
  in the Dock Position grid, click the right cell of the top centre. Or drag
  the tab onto an edge of the main screen. To see the running game in the 3D
  editor, press **Live** in the 3D toolbar.
- **PhysX:** Project Settings > Physics > 3D > Physics Engine = PhysX. GPU
  dynamics start automatically on a CUDA-capable GPU; the log shows
  `PhysX ... initialized [GPU]`. For ready-made scenes, open the
  [PhysX example project](#try-the-physx-example-project).

## Keeping it up to date

The fork tracks three upstreams. The update procedure, conflict rules and smoke
tests are in [`CUSTOM_BUILD.md`](CUSTOM_BUILD.md). Its tables and examples use
the maintainer's own local paths; replace them with yours.

## Credits

- **[Snesmocha](https://github.com/Snesmocha)** (mocha), for helping with
  this build's optimizations, and with the GPU and core engine improvements
  of 0.10.1.
- **[Wild Ox Studios](https://www.youtube.com/@WildOxStudios)**
  ([uno1982](https://github.com/uno1982)), for the PhysX 5 module (see
  [above](#physx-module-by-wild-ox-studios)).
- The Godot contributors and NVIDIA's RTX team, for the engine and the DLSS
  and path tracer branch this build is made from.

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
