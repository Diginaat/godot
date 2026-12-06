# Getting Started

> **Back up your project first.** Opening a project with this fork can break it. Your project may no longer open or work in official
> Godot afterwards. Make a copy of the whole project folder before you open it for the first time.

## 1. Download

Prebuilt **Windows** editors and export templates (standard and .NET) are on the
[Releases page](https://github.com/Diginaat/godot/releases).

A release name tells you two things:

```
godot4.8-beta-diginaat-physx-v0.10.3
       |                      |
       Godot version          this fork's own version (0.10.3)
```

Pick the **standard** zip for GDScript projects. Pick the **.NET (mono)** zip if you use C#.

## 2. Check your hardware

| Feature | You need |
| --- | --- |
| The editor, DDGI baking, PhysX on CPU, most rendering | Windows 10/11 x64 and a Vulkan GPU |
| Path tracer, DDGI live rays, OSC-GI | A GPU with hardware ray tracing (for example NVIDIA RTX) and the **Vulkan** driver |
| DLSS, Ray Reconstruction, Frame Generation, Reflex | An NVIDIA RTX GPU plus the optional NVIDIA files (step 3) |
| PhysX GPU dynamics | An NVIDIA GPU with CUDA |

Things degrade gracefully. No CUDA means PhysX runs on the CPU. No DLSS files means rendering without DLSS.

## 3. Optional: add DLSS

DLSS is not shipped in the downloads, because NVIDIA's license does not allow redistributing those files. You
only need them for DLSS, Ray Reconstruction, Frame Generation and Reflex.

**Easy way:** click **Get NVIDIA DLSS...** in the editor menu bar, after Help. It explains each step, asks you to
accept NVIDIA's license, checks the file's SHA-256, installs the DLLs next to the editor and offers to restart.

**By hand:** download [NVIDIA Streamline SDK 2.10.0](https://github.com/NVIDIA-RTX/Streamline/releases/tag/v2.10.0)
and copy its **release** DLLs (not the `development` ones) next to the editor. The full file list is in the
README.

Every component and its license is listed in the [third-party licenses](https://github.com/Diginaat/godot/blob/godot-diginaat-main/THIRD_PARTY_LICENSES.md).

## 4. Open or create a project

- **New projects** use the **Vulkan** driver by default, because the path tracer needs it.
- **Existing projects: back up first.** Copy the whole project folder before you open it with this build. The first time it opens a
  project, the project manager warns that the project may break and stop working in official Godot. It does **not** make a backup for
  you. Only after your own copy exists, choose **Open Anyway**. See [[Troubleshooting and FAQ]].
- The editor uses the **Modern Compact** theme by default. See [[Editor Features]].

## 5. Try a feature in two minutes

**DLSS** (needs step 3): Project Settings > Rendering > Scaling 3D > Mode = **DLSS**. Set a scale, for example
`0.67` for the Quality preset.

**Path tracing:** use Forward+ and Vulkan, add a `WorldEnvironment`, and turn on **Pathtracing** in its
`Environment`. Or in code:

```gdscript
var env: Environment = $WorldEnvironment.environment
env.pathtracing_enabled = true
env.pathtracing_samples_per_pixel = 1
env.pathtracing_max_bounces = 2
env.pathtracing_denoiser = 1  # DLSS Ray Reconstruction (needs the DLSS files); 0 = none
```

**Better lighting for a room:** add a `WorldEnvironment`, then add a `DDGIVolume` node. See
[[DDGI Global Illumination]].

**GPU physics:** Project Settings > Physics > 3D > Physics Engine = **PhysX**. See [[PhysX Physics]].

**Game and editor side by side:** right-click the Game tab, open the Dock Position grid and click the right cell of
the top centre. See [[Editor Features]].

## 6. Demo projects to learn from

| Project | What it shows |
| --- | --- |
| [godot-physx-example](https://github.com/uno1982/godot-physx-example) (Wild Ox Studios) | PhysX scenes: rigid bodies, GPU fluids, Flow smoke and fire |
| [GameKitDemoGDScript](https://github.com/Diginaat/GameKitDemoGDScript) | A playable first-person map: FPS controller, interaction, weather, PhysX water |
| [GameKitDemoCSharp](https://github.com/Diginaat/GameKitDemoCSharp) | The same demo in C# (use the .NET editor) |

These need this engine. Stock Godot cannot run the PhysX water and other fork nodes.

## 7. Building from source

Most people do not need this. If you do, the short version on Windows is:

```
git clone -b godot-diginaat-main https://github.com/Diginaat/godot.git godot-rtx
cd godot-rtx
powershell -ExecutionPolicy Bypass -File devtools\setup\setup_dev_windows.ps1 -Build
```

The script checks your tools, installs SCons, builds the PhysX SDK once, writes your `custom.py`, and builds the
editor. Run it from **PowerShell or cmd**, not Git Bash. Details are in [[Maintainers Guide]].
