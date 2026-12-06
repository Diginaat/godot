# Troubleshooting and FAQ

> **Back up your project first.** Opening a project with this fork can break it. Your project may no longer open or work in official
> Godot afterwards. Make a copy of the whole project folder before you open it for the first time.

## Common questions

**Can I open my existing project?** Yes, but **back it up first**. Copy the whole project folder. The project manager warns that the project
may break and stop working in official Godot, and it does not make a backup for you. After your copy exists, choose **Open Anyway**.

**Will my scenes look different?** Mostly no. A few defaults changed: histogram auto exposure, new projects on Vulkan, and diffuse
shading at grazing angles. See [[What Is Different]].

**Do I need an NVIDIA GPU?** No, for the editor and most features. You need an RTX-class GPU for DLSS and Ray Reconstruction, ray
tracing hardware for the path tracer, DDGI live rays and OSC-GI, and CUDA for PhysX GPU dynamics.

**Why is DLSS missing?** NVIDIA's license does not allow shipping it. Use **Get NVIDIA DLSS...** in the editor. All component licenses are in the [third-party licenses](https://github.com/Diginaat/godot/blob/godot-diginaat-main/THIRD_PARTY_LICENSES.md).

**Is it Windows only?** The prebuilt downloads are Windows. Linux builds work for development, but PhysX GPU on Linux is unverified.

**Which renderer?** Forward+ for almost everything new. Mobile and Compatibility keep working but get few of the new features.

## Problems and fixes

| Problem | Cause and fix |
| --- | --- |
| "Raytracing not supported" warning | GPU or driver lacks ray tracing, or you are on D3D12. Use Vulkan and an RTX-class GPU |
| Path tracing does nothing on D3D12 | D3D12 has no ray tracing. Set `rendering/rendering_device/driver.windows` to Vulkan |
| `DDGIVolume` shows a warning | Read it: it names the renderer, driver or GPU problem |
| First launch is slow | Shader cache rebuild after an upgrade (container version 6). One time only |
| Crash at startup on D3D12 after upgrade | A stale shader cache. Delete the shader cache folder |
| Exported game has no DLSS | Install DLSS in the editor first, then export. Check `native_runtime/include_nvidia_dlss` |
| Exported game is missing PhysX | Check `native_runtime/include_physx_libraries` |
| Brightness changed after update | Auto exposure now meters with a histogram. Set metering to **Average** for the old look |
| Switched from ACES to ACES Reference, image is darker | Raise exposure about +0.85 EV |
| Rendering glitches with many instances | Turn on the `validate` options under `rendering/geometry/` to compare GPU and CPU paths |
| Old export templates fail | You need new export templates after upgrading across 0.10.1 |
| Build fails in Git Bash | Run SCons from PowerShell or cmd |
| Link error "Access is denied" | Close the running editor from `bin\` first |

## About support

This project has one maintainer, and I **cannot support everyone**. It is meant as a **base to fork**: take it, fix the bugs you hit, and keep developing your own version. See [[Maintainers Guide]] for how to keep a fork in sync. Questions and bug reports are welcome, but I cannot promise a reply or a fix.

## Where to get help

- Open an issue on the [Diginaat/godot](https://github.com/Diginaat/godot) repository. Include your GPU, driver, renderer, and a
  log with `--verbose`.
- For general Godot questions see [docs.godotengine.org](https://docs.godotengine.org).
