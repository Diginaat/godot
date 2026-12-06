# Release History

The fork has its own version number, separate from Godot's. A release name looks like
`godot4.8-beta-diginaat-physx-v0.10.3`: the Godot base, then this fork's own version. Releases before 0.9.0 were tagged
`...-nvidia-rt-dlss-physx-v...`.

> **Back up your project first.** Projects opened with any of these versions can break and may not work in official Godot afterwards.

Downloads: [Releases page](https://github.com/Diginaat/godot/releases).

| Version | Highlights |
| --- | --- |
| **0.10.3** | The project manager no longer forces a backup. It warns, with **Open Anyway** and **Cancel** |
| **0.10.2** | Fewer shader and pipeline permutations: 3,556 to 472 variants, faster first load, 353 to 84 MB memory. SDFGI fix for GPU instances |
| **0.10.1** | GPU-driven instances on by default. Faster scene tree (instancing 10.7x). Faster core containers. PhysX hair, background fracture, XR lens effects. New export templates required |
| **0.9.1** | The engine calls itself "Godot Diginaat" (renamed to Diginaat Engine in the docs). Native weather and wind. Faster shadows (cached far cascades, coarser shadow LODs). Fewer GPU timestamps in `VoxelField3D` and `GrassField3D` |
| **0.9.0** | New release names. Modern Compact theme. Split workspace and Live Runtime view. Large-world geometry (GPU culling, cluster LOD, far-field voxels, HZB). |
| 0.8.1 | `PlanarReflector3D` with a mirror pass, automatic reflections from `DDGIVolume`, budgeted probes |
| 0.8.0 | Godot 4.8-beta base. DDGI near-field rays removed. DDGI rays through glass fixed |
| 0.7.x | DDGI: moving objects of any shape, no flicker in dark places, tunnel test view |
| 0.6.0 | DDGI: dark caves and tunnels, DDGI-lit volumetric fog, guided probe rays |
| 0.5.x | DDGI baking, realtime updates, smooth light changes. Export templates. Startup crash fixes |
| 0.4.0 | DDGI Forward+ global illumination and the `DDGIVolume` node |
| 0.3.0 | Blast and Flow in releases. Path tracer: volumetric fog, glass |
| 0.2.0 | In-editor DLSS installer |
| 0.1.0 | First release |

Since 0.10.3, main also includes: photometric lighting and color science (sized lights, energy-correct shading, ACES Reference and
Piecewise tonemappers, histogram exposure, physical atmosphere, contact shadows from all lights), threaded Forward+ render lists,
level streaming, OSC-GI (experimental), and a PhysX module update (sky with clouds, point emitters, sleep fixes).

The full table with tags and notes lives in `CUSTOM_BUILD.md` in the repository.
