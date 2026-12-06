# Research

Papers and talks read, summarized for this project. Implement from the
ideas; check the license before taking any code.

# Global illumination (read 2026-10-12)

* [SDFDDGI](/research/sdfddgi.md) - DDGI with SDF scene tracing, SDF probe relocation, SDF visibility, Contact GI on GTAO
* [Enemies: adaptive probe volumes](/research/enemies-adaptive-probe-volumes.md) - Unity: SDF-guided brick subdivision, validity mask weighting, virtual offset, dilation, seam dithering
* [Ghost of Yotei ambient lighting](/research/ghost-of-yotei-ambient.md) - octree probes, interior masking, relit octahedral G-buffer probes, screen-space RT probes
* [Enlisted scalable GI](/research/enlisted-scalable-gi.md) - voxel scene clipmap with G-buffer feedback, probe update queues, convex interior filtering
* [Adaptive placement of GI probes (Forza)](/research/forza-adaptive-probe-placement.md) - procedural layered probe point clouds for baking
* [Gaussian compression for probes](/research/gaussian-probe-compression.md) - Gaussian + MLP compression of baked SH probes, cascaded lighting volumes

# Probes, baking and reconstruction (read 2026-10-12, second set)

* [Unity 6 Adaptive Probe Volumes](/research/unity6-adaptive-probe-volumes.md) - 4x4x4 bricks at 1/3/9/27 m, baked sky occlusion x dynamic sky color, scenario blending, streaming
* [Tetrahedral probe interpolation (GDC 2012)](/research/tetrahedral-probe-interpolation.md) - Delaunay tets, barycentric weights, coherent walks
* [CoD: Infinite Warfare precomputed lighting](/research/cod-iw-precomputed-lighting.md) - decoupled self-visibility, regular tet light grid with per-probe visibility, SH de-ringing, least-squares baking
* [Stupid SH Tricks](/research/stupid-sh-tricks.md) - SH irradiance, ringing and windowing, lights from SH
* [GI downscaling](/research/gi-downscaling.md) - GI at 1/4-1/32 resolution: downsampled G-buffer, depth-normal upsampling, L1 SH
* [FF7 Rebirth GI analysis](/research/ff7-rebirth-gi.md) - ambient cube probes, reflection leaks, specular occlusion fixes
* [Zhihu article 571673961](/research/zhihu-571673961.md) - not read: access refused

# DDGI sources and engines (read 2026-10-12)

* [DDGI papers and reference code (Majercik 2019, 2021)](/research/majercik-ddgi-reference.md) - our sampling matches the reference; it averages in gamma 5 space and floors visibility at 0.05
* [O3DE DiffuseProbeGrid](/research/o3de-diffuse-probe-grid.md) - RTXGI in O3DE: thresholds, emissive multiplier, a simpler low resolution composite; no code taken

# Reflections (read 2026-10-31)

* [Pixel-projected reflections](/research/pixel-projected-reflections.md) - planar reflections by scattering with an atomic min on packed offsets; used for PlanarReflector3D
* [Cubemap normalization](/research/cubemap-normalization.md) - static probes scaled by irradiance at the pixel over the probe's (Black Ops II, Frostbite, AC4, Unity APV); used with DDGI
* [Mirrored-camera reflections](/research/mirrored-camera-reflections.md) - real mirrors by a second render from the reflected camera: plane clipping, flipped culling, screen percentage, roughness prefiltering with contact hardening (read 2026-11-01, step 8)

# Glass (read 2026-11-01)

* [Cheap good-looking glass](/research/cheap-glass-shading.md) - blur-pyramid frosted glass (Doom), thin-walled panes, parallel-slab refraction (Cyberpunk), Beer-Lambert tint, depth test against foreground leaks

# Dynamic GI, shipped and recent (read 2026-12-05)

* [Adaptive Dynamic Global Illumination](/research/adaptive-ddgi.md) - pilot rays detect change, a short history and texel-center rays in changing regions, log encoding
* [AMD GI-1.0](/research/amd-gi-1-0.md) - screen probes over a hash-grid world cache, shadow-preserving biased hysteresis, world light grid with reservoirs
* [idTech 8 GI](/research/idtech8-gi.md) - visibility-only probe rays shaded in a world radiance cache, quarter-resolution final gather into SH, cascaded light grid
* [AC Shadows ray traced GI](/research/ac-shadows-rtgi.md) - per-pixel rays over DDGI cascades, cached probe G-buffers re-lit, per-probe lighting scale, interior planes, probe AO

# Data-oriented engine cores (read 2026-12-05)

* [Unity DOTS, Unreal Mass, Bevy, Flecs](/research/data-oriented-engines.md) - chunk storage, change versions, command buffers, baking, depth-ordered transform propagation, Unity's ECS for all without breaking projects

# What they mean for DDGI

* [DDGI improvement proposals, ranked](/ddgi/improvements/index.md)

# Rendering pipeline (read 2026-11-26)

* [Mesh shaders](/research/mesh-shaders.md) - D3D12/Vulkan/Metal limits, vendor meshlet sizes, culling vs meshlet size, platform coverage, Godot RD PR 88934; D002 still holds
* [O3DE Atom renderer](/research/o3de-atom-renderer.md) - frame graph transient aliasing and load/store elision, depth-binned tile light culling, CPU auto-instancing, job pipelining, shader variant fallback; ideas for this fork

# Lighting and color (read 2026-12-06)

* [O3DE Atom lighting, materials and color](/research/o3de-atom-lighting-color.md) - ACEScg working space, diffuseResponse split, Karis sphere specular (1.5-3x too bright), PCF/ESM shadows, log2 eye adaptation, ACES RRT+ODT default, Hillaire sky without multi-scattering LUT
* [CRYENGINE: source not available](/research/cryengine-source-access.md) - source withdrawn or account-only, mirrors not used; manual facts: probe-only ambient, lux calibration against the scene key, filmic curve, SSDO, SVOGI
