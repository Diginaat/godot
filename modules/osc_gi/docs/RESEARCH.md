# OSC-GI research

What was read for OSC-GI, what it means for this renderer, and what is
taken, postponed or rejected. Every claim is marked:

- **[paper]** stated in the cited source;
- **[verified]** checked in this repository's code or by a test here;
- **[proposal]** our idea, not built or measured yet;
- **[hypothesis]** a guess that needs a measurement before anyone relies on it.

Read on 2026-11-30 at the start of the `dev-scgi` branch (from `dev` at
`04212e1898`).

## 1. Primary source: OSC-GI (Tatzgern et al. 2024)

"Radiance Caching with On-Surface Caches for Real-Time Global
Illumination", Proc. ACM Comput. Graph. Interact. Tech. 7(3), article 38,
2024, https://doi.org/10.1145/3675382 (CC BY 4.0). HPG 2024 slides:
https://www.highperformancegraphics.org/slides24/hpg24_oscgi.pdf.

What the paper specifies [paper]:

| Topic | Specification |
| --- | --- |
| Caches | Two levels, both on surfaces in texture space. Primary: incoming radiance at primary hits (from the visibility buffer). Secondary: outgoing radiance at hits of primary-cache rays. |
| Directions | 8 x 8 hemisphere per entry, RGB radiance + hit distance (alpha), half floats. Mapping not specified. |
| Placement | On-Surface Caches (OSC, Weinrauch et al. 2023): islands of connected triangles constrained by triangle count and face normal; unique non-overlapping texture space; mip levels; no access across islands. |
| Primary size | Mip bias 1.5 to 3.5 relative to screen. One entry per visibility buffer pixel's surface location (many pixels share one). Jittered sample position per update inside the entry. |
| Triangle IDs | Decoupled from the cache resolution: mip bias -2 relative to the cache fixes black artifacts from bad ray origins (figures 4, 5). |
| Secondary size | Fixed 20 to 30 cm, allocated where primary-cache rays hit. Recommendation (not implemented in the paper): lower resolution farther from the camera. |
| Direct light | Secondary entries: ReSTIR DI with temporal resampling (Bitterli et al. 2020). Primary rays hitting emissive surfaces or the environment take that light directly; only large emitters work this way. |
| Multi-bounce | Secondary entries trace 32 cosine-weighted rays into other secondary entries (infinite bounces over frames). One thread per hemisphere texel, looping over rays. |
| Ray guiding | Primary entries guide rays by cached radiance (Lumen, GI-1.0); glossy reflections use BRDF importance sampling. Rays processed in shared memory with atomics, 8 x 8 tiles. |
| Update rate | One texel quad in four per frame, rotating; new entries always updated. Entries unused for 64 frames are freed. |
| Temporal filter | Exponential moving average, weight 1 / sample count, count capped 4 to 8 (diffuse), below 4 for glossy. No reprojection (surface space). |
| Spatial filter | Separable blur in cache space, radius 3, weight 1 / (step + 1), angle error detection (Lumen), parallax-corrected directions using hit distances. Seams at island borders (figure 10). |
| Resolve | Trilinear interpolation between two mip levels. Diffuse: SH (L2, 54 bytes per entry). Glossy: BRDF importance sampling of the hemisphere, stochastic trilinear (one of eight entries picked by weight). |
| Reflections | Roughness >= about 0.2: importance-sample the primary cache. Below: dedicated reflection rays reading the secondary cache. Screen-space denoise still needed. |
| Mip transitions | New entries are initialized from the adjacent mip level, so a valid entry always exists in the lower or upper level. |
| Data | Both: 2 x (8 x 8) half4 (second array for filtering), position and normal in full precision. Primary +54 B SH +4 x 64-bit neighbor addresses = 1134 B. Secondary +28 B reservoir = 1076 B. |
| Allocation | Blocks of 2 x 2 entries (OSC used 8 x 8): up to 14x less memory on fine geometry. Hash table lookup; neighbor pointers skip it during interpolation. |
| Results | RTX 3090 Ti, 1080p, Falcor: 1.45 to 2.64 ms total (Sponza 2.18 ms); cache memory per viewer: primary 32 to 224 MB, secondary 55 to 456 MB (slides: 300 to 700 MB total). Better FLIP and PSNR than AMD GI-1.0 in all four scenes. Bistro: foliage costs more allocations. |
| Limitations | Island quality decides seam visibility; fine geometry allocates many entries; no transparency or volumes (ideas only). |

Implications here:

- The paper's memory numbers are far above the budgets first proposed for
  this project (64 to 512 MiB). The presets in `core/osc_gi_settings.cpp`
  are starting points only [hypothesis]; the scheduler must coarsen mips
  and evict to stay inside them, and the defaults move once measured.
- The paper says nothing about rigid motion of cached surfaces, skinning,
  LOD changes or streaming: those are our design (ARCHITECTURE.md).
- 32 rays per secondary update and 64 evaluations per ray (BRDF per
  cached direction) is the paper's main cost; our equal-area mapping
  makes the secondary update a matrix-like loop over texels (ALGORITHMS.md).

## 2. Radiance caching foundation (Krivanek et al. 2005)

"Radiance Caching for Efficient Global Illumination Computation", IEEE
TVCG 11(5), 2005, https://dcgi.fel.cvut.cz/publications/2005/krivanek-tvcg-rceg/.

Taken:

- Directional incoming radiance cached and interpolated across surfaces,
  with the outgoing radiance computed per pixel from the local BRDF
  [paper]: that is exactly why the primary cache stores incoming
  radiance and the resolve uses the per-pixel normal and roughness.
- Coordinate frame alignment before interpolating neighbors (their
  rotation of hemispherical harmonics between frames) [paper]: our
  spatial filter transforms directions between the entries' tangent
  frames; our deterministic frame from the normal (Duff et al. 2017)
  makes equal normals share a frame exactly [verified by unit test].
- Radiance caching is limited to low-frequency BRDFs [paper]: matches the
  paper's 0.2 roughness cutoff for cached glossy reflections.

Postponed: translational radiance gradients. They improve interpolation
between sparse records; OSC-GI's entries are dense in texture space and
filtered spatially, so the gain is unclear [hypothesis]. Revisit only if
the resolve shows visible interpolation error on smooth gradients.

Rejected: hemispherical harmonics as the stored representation (their
rotation is costly and the 2005 paper used them because records were
sparse). We store texels; SH only for the diffuse resolve.

## 3. Related GI systems

| System | What it does | Take / reject |
| --- | --- | --- |
| AMD GI-1.0 (Boisse et al. 2023, arXiv 2310.19855; Capsaicin, MIT) | Screen-space probes + world-space hash grid of direct light; multi-bounce fails when the reflector was not visible last frame [paper, per OSC-GI]. GDC 2024 (Brixelizer GI): world-space irradiance cache as the coarser, more stable fallback, 2nd order SH in one buffer, fed by projecting screen probes. | **Take** the idea of a world-space fallback (D5). Code not copied; Capsaicin is MIT but we implement from the papers. |
| AMD GI-1.1 (Eto et al. 2023) | Glossy: screen probes above a roughness, half-res reflection rays below; hash grid has direct light only, so reflections darken. | **Take** the roughness split (same as OSC-GI). |
| Lumen (Wright et al. 2022; Epic docs) | Screen-space radiance cache + surface cache (cards) + world-space radiance cache for distant light; surface cache trades leaking for lost energy where cards miss. Proprietary code. | **Take** concepts only: separate near and far lighting; angle error detection in the filter. No code. |
| NVIDIA SHaRC (RTXGI 2.0) | Spatially hashed radiance cache, shader-only SDK. License: NVIDIA RTX SDK agreement (not MIT). | **Reference only.** Our fallback is written from the published hash-grid idea. |
| EA SEED surfels (SIGGRAPH 2021) | GI on surfels spawned on screen-visible surfaces, accelerated by a grid. | Close cousin of the secondary cache; reject surfels as storage (no texture-space neighbors for filtering). |
| Unity Surface Cache GI (Unity 6.7 beta docs) | URP only; indirect diffuse only; patches on camera-visible surfaces in cascades inside a volume; rays read lighting stored where they hit (multi-bounce); "Bounce Patch Allocation" option; "Distance Fallback" global probe beyond the volume; HW RT on DX12, compute fallback elsewhere; alpha-clipped triangles treated as opaque; skinned meshes receive but do not bounce; thin single-plane walls leak; presets Low to Ultra + Custom. | **Take**: bounded GI distance, a far fallback, presets that change sample counts and grid size together, a warm-up multiplier for new entries, an explicit "Cell index" style debug view. **Avoid**: area patches that leak through single-plane walls (our entries are per side: islands split by normal). |
| This fork's DDGI (`render_ddgi.cpp`) | Probe GI with hardware ray tracing, hysteresis, guided rays, emitters as lights. | **Reuse** as the far-field proxy where a `DDGIVolume` exists (D5), and reuse its RT plumbing. |

## 4. World-space proxy (asked for on 2026-11-30)

Question: does a world-space structure next to the on-surface caches
improve quality? Findings:

1. OSC-GI has a cold-start gap [paper]: a primary ray that hits a surface
   without a secondary entry requests one; that entry has no light until
   it is updated, so the first frames after a disocclusion are dark or
   noisy. A world-space hash grid that every secondary-cache ray also
   writes into (cheap: one atomic add per hit) has an answer immediately
   [proposal].
2. Far field [paper, Lumen, Unity]: beyond the GI distance, secondary
   entries are not allocated. A coarse world-space cache (or an existing
   DDGI volume) gives distant bounce light instead of falling back to the
   sky [proposal].
3. Foliage and fine geometry [paper: Bistro]: allocating on-surface
   entries on leaves costs memory and time. Hits on materials marked as
   foliage, or on islands below a size, can read and write the hash grid
   instead [proposal].
4. Software tracing (Phase 10): distance-field hits have no triangle ID,
   so they cannot find their on-surface entry; the hash grid serves them
   [proposal]. Measured with debug view 5: 0.2 to 6.4 dB worse against
   the path tracer, so not built (D15).

Leak risk: world-space cells leak through thin walls (the reason OSC-GI
exists). Mitigation [proposal]: key cells by position and by normal octant
(as SHaRC and GI-1.0 do with normals), size cells by distance to the
camera, and use the grid only where no on-surface entry is valid. Never
blend it over a valid secondary entry. Decision D5 in DESIGN_DECISIONS.md.

## 5. Sampling and filtering

| Technique | Plan |
| --- | --- |
| ReSTIR DI (Bitterli et al. 2020) | Phase 6, temporal reuse per secondary entry as in the paper. Baseline first: one light picked by power (the fork's `raytracing_lights_inc.glsl` already picks by unshadowed weight). Spatial reuse only if measured useful. |
| Spatiotemporal blue noise (NVIDIA 2022) | Jitter of sample positions and ray directions [proposal]; measure flicker against white noise. |
| SVGF and variance guidance | Variance per entry for adaptive history (Phase 5); screen-space denoising stays optional. |
| GGX VNDF sampling (Heitz 2018) | Glossy importance sampling and reflection rays. |
| MIS | Partition emitters: analytic lights by NEE, emissive meshes by NEE when registered in RenderRaytracing's emissive list, everything else by BSDF rays; weight to avoid double counting (Phase 6). |
| Ray origin offsets (Wachter and Binder, Ray Tracing Gems ch. 6) | Offset along the geometric normal from the triangle ID path, never from interpolated cache positions. |
| Equal-area hemisphere (Clarberg 2008, Shirley-Chiu 1997) | **Implemented** (`core/radiance_hemisphere.h`); equal texel solid angle [verified by unit test, within 5% over 640k samples]. |

## 6. Geometry

- xatlas (MIT) is in the tree, but `modules/xatlas_unwrap/config.py`
  builds it for editor builds only [verified], so exported games cannot
  call it. We wrote a small island builder (normal cone, size and count
  limits, no packing) that runs everywhere. xatlas stays an option for an
  editor-time "high quality islands" import step [proposal].
- Material and lightmap UVs are never changed; islands are separate data.

## 7. Engine facts that shape the design [verified]

- GI plugs in after the depth prepass: `RenderForwardClustered` calls
  `_ddgi_process()` or `gi.process_gi()`, which fill the ambient and
  reflection buffers; `scene_forward_clustered.glsl` mixes them with the
  per-pixel material (lines around "DDGI (diffuse only) marks its pixels").
  OSC-GI writes the same buffers: no change to the material shading path.
- `RenderRaytracing` owns per-viewport TLAS, a geometry buffer with vertex
  and index buffer device addresses (`RT_GeometryData`), bindless
  materials, a light list and an emissive mesh list (`RT_EmissiveMeshData`).
  Secondary-cache hit shading reuses these instead of a second database.
- Ray queries in compute are already used (`ddgi_apply.glsl`), gated by
  `RD::SUPPORTS_RAY_QUERY`. D3D12 has no ray tracing in this fork (all
  stubs): OSC-GI is Vulkan only for now, like the path tracer.
- DDGI is an Environment setting (`environment_set_ddgi_*`); OSC-GI's
  Environment integration follows the same pattern (Phase 1b).

## 8. Licensing

All code here is original, written from the papers. The OSC-GI paper is
CC BY 4.0 (the text, not code). Capsaicin is MIT; SHaRC and RTXGI are
under NVIDIA's RTX SDK license and are not used. Lumen is proprietary:
concepts only. No patents found for OSC-GI in this search; not a legal
review. See LICENSE_NOTICES.md.

## Sources

- OSC-GI: https://doi.org/10.1145/3675382 ; slides https://www.highperformancegraphics.org/slides24/hpg24_oscgi.pdf
- Radiance caching 2005: https://dcgi.fel.cvut.cz/publications/2005/krivanek-tvcg-rceg/
- Effect-based multi-viewer caching (OSC): https://doi.org/10.1145/3592431
- GI-1.0: https://ar5iv.labs.arxiv.org/html/2310.19855 ; https://gpuopen.com/download/GPUOpen2022_GI1_0.pdf
- Brixelizer GI (GDC 2024): https://gpuopen.com/download/GDC2024_GI_with_AMD_FidelityFX_Brixelizer.pdf
- Capsaicin: https://github.com/GPUOpen-LibrariesAndSDKs/Capsaicin
- SHaRC: https://github.com/NVIDIA-RTX/SHARC ; RTXGI: https://developer.nvidia.com/rtxgi
- Lumen (SIGGRAPH 2022): https://advances.realtimerendering.com/s2022/index.html ; World cache: https://dev.epicgames.com/documentation/unreal-engine/lumen-world-cache-in-unreal-engine
- Unity Surface Cache GI: https://docs.unity.com/en-us/engine/6000.7/manual/lighting-overview/lighting/surface-cache-gi (and its set-up, tune, troubleshoot and volume override reference pages)
- Clarberg, "Fast Equal-Area Mapping of the (Hemi)Sphere using SIMD", JGT 13(3), 2008
- Shirley and Chiu, "A Low Distortion Map Between Disk and Square", JGT 2(3), 1997
- Duff et al., "Building an Orthonormal Basis, Revisited", JCGT 6(1), 2017
- Ramamoorthi and Hanrahan, "An Efficient Representation for Irradiance Environment Maps", SIGGRAPH 2001
