# OSC-GI benchmarks

## Denoising (D18, 2026-12-01)

960x540 against the path tracer at 128 spp; 32-frame and 600-frame
means; GPU time at 1080p.

| View | PSNR | Brightness | Flicker 32 / 600 frames |
| --- | --- | --- | --- |
| room | 33.1 dB | 1.076 | 0.08 / 0.23 |
| interior | 40.8 dB | 0.992 | 0.04 / 0.08 |
| texture (dark, dappled sun) | 31.7 dB | 1.08 | 0.17 / 0.38 |
| outdoor | 33.4 dB | 1.045 | - / 0.16 |
| stress | 24.8 dB | 1.061 | - / 0.54 |
| bleed | 33.8 dB | 1.030 | - / 0.29 |
| reflect (High) | 24.4 dB | 1.048 | - |

The texture view's reference is about 4% dark (its path traced frames
are very noisy: 32, 64 and 128 spp read 0.0115, 0.0121, 0.0124), so its
1.08 is about 1.04 of the converged image.

Spots on the dark wall of the texture view (band-pass 5 to 40 px of a
flat wall region, std over mean, single frames): 0.134 before, 0.08 now
over four frames; the path tracer's own pixel noise there reads 0.081.

Light step (interior, sun halved, image mean): 65% of the change after
4 frames, 80% after 8, 88% after 16, within 5% of the end after 32 (108
frames to 90% before). Moving camera, one frame against a path traced
frame at the same camera: room 32.0 dB (its error is mostly far
MultiMesh cubes the path tracer shows without instance colors),
interior 34.3, outdoor at 30 m/s 29.7 dB (30.6 before).

GPU at 1080p, OSC-GI total: room 1.27 ms, interior 1.64, outdoor 1.43,
texture 1.41, stress 0.51 (before: 1.26, 1.53, 1.21, 1.40, 0.52).
Guided rays cost about 0.1 ms in the primary pass.

## Presets (Phase 11, 2026-11-30)

Against the path tracer at 128 spp (960x540, 32-frame mean) and OSC-GI's
GPU time at 1080p (RTX 5070):

| Quality | room | interior | outdoor | GPU room / interior / outdoor |
| --- | --- | --- | --- | --- |
| Low | 32.7 dB | 40.1 dB | 33.3 dB | 0.92 / 1.14 / 0.85 ms |
| Medium (default) | 33.1 dB | 40.6 dB | 33.4 dB | 1.14 / 1.46 / 1.21 ms |
| High | 32.5 dB | 41.0 dB | 33.3 dB | 1.10 / 1.42 / 1.85 ms |
| Ultra | 32.6 dB | 40.7 dB | 33.2 dB | 1.16 / 1.49 / 1.88 ms |

The views differ by less than run noise (about 0.3 dB) between Medium,
High and Ultra: their remaining error is the raster's direct light
(Burley against Lambert, LIMITATIONS.md), not the caches. High and
Ultra add sharp reflection rays (smooth surfaces; none in these views)
and reach farther (`gi_distance` 200 and 400 m), which is what costs
outdoors. Low is 20 to 30% faster for 0.4 dB.

Adaptive quality: interior at 1080p with `gpu_time_budget_ms` 0.8 (it
takes 1.46 ms): the update rate falls to its floor of 25% and OSC-GI
settles at 1.06 ms; the per-pixel passes (visibility, resolve) are not
scaled. `diffuse` and `emissive_lighting` off: runs, room 23.2 dB (no
indirect light, as expected).

## Foliage (D17, 2026-11-30)

`--view=forest`: 400 trees, each a trunk and six crossed alpha-scissor
leaf cards (2,400 leaf instances), sun. 960x540 against the path tracer
at 128 spp; cache from `--verbose` after 480 frames; GPU at 1080p.

| Foliage | PSNR | Brightness | Live blocks | OSC-GI GPU |
| --- | --- | --- | --- | --- |
| Own entries (default) | 26.2 dB | 1.103 | 31,289 (104 MiB) | 2.11 ms |
| World grid (`foliage_world_grid`) | 21.5 dB | 1.307 | 9,052 (30 MiB) | 1.15 ms |

Texture view: own entries 31.3 dB, world grid 29.0 dB, same memory.

## Streaming (2026-11-30)

`--view=outdoor --churn=300 --verbose --frames=2400`: every 300 frames
the outdoor area (166 instance surfaces) is freed and built again from
new meshes and materials. Each rebuild doubles the live blocks for a
moment (16,900; the old instances' entries wait for the lifetime
eviction) and they fall back to 8,440 (28 MiB) within 120 frames;
instance surface slots go from 166 to 332 and back after 256 frames;
no failed allocations, no errors, the island cache stays at 166
surfaces. Bounded over 8 rebuilds.

`world_space_fallback` off: room 31.3 dB (32.7 with it), stress 17.2 dB
(24.7: MultiMesh has no islands, so without the grid it has no indirect
light of its own).

## Textures and alpha test at ray hits (D16, 2026-11-30)

`--view=texture` (checker floor, striped poster, alpha-scissor leaf
canopy over a roof opening) against the path tracer at 128 spp, 960x540,
Medium, 32-frame mean:

| | PSNR | Brightness |
| --- | --- | --- |
| Before (material color, opaque rays) | 24.9 dB | 0.726 |
| Textures and alpha test | 31.3 dB | 1.044 |
| No GI | 11.5 dB | 7.33 (sky ambient in a closed room) |

Other views after the change: room 32.7, interior 40.8, outdoor 33.4,
stress 24.7, bleed 33.8 dB (unchanged within run noise). GPU time at
1080p, OSC-GI total: room 1.21 to 1.25 ms, interior 1.47 to 1.53 ms
(visibility, secondary and primary each a little slower), texture view
1.35 ms.

## Software tracing proxy (Phase 10, 2026-11-30)

Debug view 5 (World Grid Hits, `--osc_debug=5`) lights every ray hit
from the world grid, as a distance-field tracer without triangle hits
would. Against the path tracer at 128 spp (960x540, Medium; 32-frame
mean):

| View | OSC-GI | Grid hits only | Difference |
| --- | --- | --- | --- |
| room | 32.9 dB (1.078) | 31.3 dB (1.098) | -1.6 dB |
| interior | 40.7 dB (0.993) | 34.3 dB (1.021) | -6.4 dB |
| outdoor | 33.4 dB (1.046) | 32.3 dB (1.053) | -1.1 dB |
| stress | 24.8 dB (1.059) | 24.6 dB (1.069) | -0.2 dB |
| bleed | 33.6 dB (1.030) | 32.5 dB (1.018) | -1.1 dB |

GPU time at 1080p, OSC-GI total: room 1.21 to 1.10 ms, interior 1.47 to
1.17, outdoor 1.23 to 1.05, stress 0.52 to 0.47 (the secondary pass,
0.04 to 0.25 ms, drops out; the tracer that would replace the hardware
rays is not counted). Decision D15: no software tracing.

## GPU time per pass (Phase 9, 2026-11-30)

`--gpu-profile --osc=1 --anim=0 --res=1920x1080 --frames=600
--bench=300`, Medium, RTX 5070, Vulkan. Each pass group has its own
compute list with a GPU timestamp before it (`OSC-GI <pass>`); the test
project prints them as `osc_<pass>`. Milliseconds, reflections on (off):

| Pass | room | interior | outdoor | stress (MultiMesh) |
| --- | --- | --- | --- | --- |
| Evict, clamp, commit | 0.012 | 0.013 | 0.013 | 0.011 |
| Visibility (pixel entries, allocation) | 0.229 | 0.235 | 0.192 | 0.200 |
| Secondary (light and bounce rays) | 0.084 | 0.258 | 0.158 | 0.041 |
| World grid | 0.034 | 0.034 | 0.039 | 0.052 |
| Primary (entry update, SH) | 0.233 | 0.303 | 0.274 | 0.034 |
| Filter | 0.103 | 0.118 | 0.110 | 0.085 |
| Resolve and reflections | 0.489 (0.257) | 0.484 (0.257) | 0.415 (0.226) | 0.085 (0.070) |
| **OSC-GI total** | **1.18 (0.95)** | **1.45 (1.21)** | **1.20 (1.10)** | **0.51 (0.49)** |
| Frame (GPU) | 1.87 (1.64) | 2.45 (2.22) | 1.73 (1.64) | 1.39 (1.38) |

With reflections on, the resolve runs in MODE_REFLECT (one pass for the
ambient light and the reflection: the pixel's entries, normal and
roughness are read once). Merging saved no measurable time (0.234 +
0.255 ms before), but one dispatch and one barrier; PSNR against the path
tracer is unchanged (room 32.9 dB, interior 40.7 dB).

Where the time goes:

- Resolve and visibility read and write a full-resolution RGBA32UI pixel
  entry image (33 MB each at 1080p) and evaluate four L2 SH entries per
  pixel. Packing the entries or resolving at half resolution with a
  depth-aware upsample are the next options; both cost image quality to
  check against the path tracer first.
- Sharp and glossy reflections cost 0.19 to 0.23 ms at 1080p.
- The stress view is mostly world grid pixels (MultiMesh has no islands),
  so its entry passes are cheap.
- Primary and secondary scale with the live entries, not the resolution.


The earlier references (below) averaged tonemapped frames of 16 spp;
the path tracer does not accumulate between frames, and the mean of
mapped noisy frames is darker than the converged image (room 0.2293
against 0.2411 at 128 spp; kb/mistakes/averaged-tonemapped-noisy-reference.md).
All numbers above this section's date use the biased references: their
brightness ratios are about 6% high and their PSNR low.

References now: `--pt=1 --spp=128 --bounces=8 --diffuse_bounces=8
--frames=60 --measure=64`. OSC-GI with the world grid, 32-frame mean,
960x540, RTX 5070, Medium.

| View | OSC-GI | Brightness | No GI |
| --- | --- | --- | --- |
| room | 32.8 dB | 1.080 | 22.8 dB (0.833) |
| interior | 40.8 dB | 0.992 | 14.2 dB (3.610) |
| outdoor | 33.4 dB | 1.043 | 23.8 dB (1.091) |
| stress (MultiMesh) | 24.7 dB | 1.065 | 17.4 dB (0.761) |
| bleed | 33.6 dB | 1.030 | 18.5 dB (0.924) |

Raster direct light against the path tracer with one bounce at 64 spp,
room, `--lambert --nospec` (the path tracer's BRDF): within 2% on lit
surfaces; lower near the emissive panels, whose direct light the raster
does not have (OSC-GI adds it as indirect light). With Godot's default
Burley diffuse the raster is about 8% brighter than the path tracer's
Lambert, which is most of the room's remaining 1.08.

## Phase 8: world grid (2026-11-30)

Path tracer with 8 diffuse bounces, 960x540, RTX 5070, Medium; OSC-GI
32-frame mean.

| View | Before the grid | With the grid | Note |
| --- | --- | --- | --- |
| stress (4,000 MultiMesh cubes) | 17.9 dB, 0.787 | 23.7 dB, 1.090 | cubes had no coverage |
| room | 30.3 dB, 1.046 | 28.9 dB, 1.135 | indirect error 17.2% to 12.6% |
| interior | 40.2 dB | 40.4 dB | |
| outdoor | 31.6 dB | 31.5 dB | grid pixels beyond the GI distance: 31.0 dB, not used |

Room split (`split_direct.py`: raster direct light against the path
tracer with one bounce, the rest as indirect): direct 1.19x the path
tracer; indirect 0.88x without the grid, 1.08x with it.

World grid work (stress view): about 200 cells updated per frame, none
full.

## Phase 8: moving objects and distance (2026-11-30)

Path tracer with 8 diffuse bounces as reference; 960x540, RTX 5070.

| Test | OSC-GI | Note |
| --- | --- | --- |
| bleed, static (32-frame mean) | 33.4 dB, brightness 1.032 | |
| bleed, object marked moving every frame (`--jitter`) | 33.2 dB, 1.033 | history cut each frame |
| box rotating at 4x, stopped at frame 300 (8-frame mean) | 32.2 to 32.4 dB | history cut to 1, 3 or none: within run noise |
| outdoor (32-frame mean) | 31.7 dB, 1.071 | no GI 23.2 dB |

Live cache blocks (Medium pool 55,378 blocks, 3.4 KiB each), after 480
frames:

| View | Fixed secondary size | Grows with distance (D14) |
| --- | --- | --- |
| outdoor | 55,371 (pool full, 380 failed per frame) | 8,466 (28 MiB) |
| interior | 36,682 | 19,581 (65 MiB) |
| room | 14,203 | 13,283 (44 MiB) |
| stress | - | 832 |

## Phases 6 and 7 against the path tracer (2026-11-30)

Same method as below. Emissive meshes as lights, light importance
sampling, change detection, reflections (sharp, glossy from filtered SH).

| View | OSC-GI (mean) | OSC-GI (one frame) | Brightness | Flicker |
| --- | --- | --- | --- | --- |
| room | 30.3 dB | 29.7 dB | 1.046 | 0.130 |
| interior | 40.4 dB | 36.7 dB | 0.999 | 0.126 |

Glossy reflections in the room (32-frame mean; flicker is the per-pixel
standard deviation over frames):

| Glossy path | PSNR | Flicker |
| --- | --- | --- |
| Off | 30.1 dB | 0.113 |
| Texel lobe, one random entry of four (paper) | 29.4 dB | 0.301 |
| Texel lobe, four entries blended | 29.4 dB | 0.184 |
| GGX lobe over filtered SH (kept, D12) | 30.2 dB | 0.130 |

Light change (interior, sun halved after 400 frames, mean luminance):
90% of the change after 108 frames, 98% after 154 (134 to 90% before
change detection).

## Against the path tracer (2026-11-30)

The reference is the fork's path tracer with 8 diffuse bounces
(`--pt=1 --spp=16 --bounces=8 --diffuse_bounces=8`), averaged over 128
frames (2048 samples per pixel); OSC-GI averaged over 32 frames, and one
frame as rendered. DDGI test project, 960x540, RTX 5070, Medium. PSNR on
the tonemapped sRGB images; brightness is the mean linear luminance over
the reference's.

| View | OSC-GI (mean) | OSC-GI (one frame) | Brightness | No GI |
| --- | --- | --- | --- | --- |
| room | 29.9 dB | 29.4 dB | 1.035 | 23.6 dB (0.875) |
| interior | 40.4 dB | 36.8 dB | 1.006 | 14.2 dB (3.672) |

![Path tracer, OSC-GI mean, OSC-GI one frame, error x4](images/room_vs_pathtracer.png)

The path tracer stopped every path after 2 diffuse bounces
(`MAX_DIFFUSE_BOUNCES`), which made OSC-GI look 30% too bright in the
room (23.3 dB): the 2-bounce image is not converged GI. The limit is now
`rendering/pathtracing/max_diffuse_bounces` (default 2, unchanged). With
OSC-GI limited to one bounce (debug view Single Bounce) its indirect
light is 0.94x the path tracer's with 2 bounces.

Remaining differences: a halo of indirect light around the emissive
panels (about one entry wide), and the raster's direct light and shadow
map edges (not OSC-GI: the direct light differs from the path tracer's
by 2% in the interior and 19% in the room, including the open sky's
specular light, which OSC-GI now occludes indoors as DDGI does).

## 2026-11-30, first version (Phase 5 build)

RTX 5070, Vulkan, DDGI test project, commit after 5131347686 (bilinear
resolve and cache-space filter added), Medium settings, one run each.

| Measure | OSC-GI | DDGI (Medium) |
| --- | --- | --- |
| Interior 1080p, mean_linear | 0.0125 | 0.0124 |
| Interior 1080p, flicker_std (600 + 60 frames) | 0.064 | 0.028 |
| Room 1080p, total GPU ms | 1.836 | 1.451 (DDGI passes 0.562) |
| Room 1080p, OSC-GI passes (estimate: total minus non-GI work) | about 0.95 ms | - |
| VRAM (process) | 449.8 MB | 303.0 MB |

Brightness matches DDGI; flicker is 2.3x DDGI's; cost about 1.7x DDGI's
passes. One run only: repeat before relying on it.

Earlier: no results. Results go here with their conditions: GPU, driver,
resolution, commit, scene, settings, frames, runs.

Baseline to record before Phase 4 (same scenes, same cameras): GI off,
SDFGI, DDGI Low/Medium/High, and the path tracer reference, using the
DDGI test project (`misc/ddgi_test_project`) views `room` and `interior`.
