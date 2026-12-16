# OSC-GI design decisions

## World-grid layout repair (2026-12-17)

Preserve the local fixed-resolution world-space key and distance-based
surface/grid blend. Each cell has four vec4 payloads: total irradiance/count,
sample point/last-seen frame bits, normal/secondary-fed frame bits, and
indirect-only irradiance/count. The key is a separate uint. Ray bounces read
total irradiance; raster diffuse reads indirect-only irradiance because direct
light is already evaluated by the raster renderer. Both producers share the
same history writer. Pixel metadata is RGBA32F (bilinear xy, cell + 1, coverage),
not RG16F or a flagged primary-entry index.


Each decision: what, why, alternatives, and what would change it.

## D1. Equal-area concentric hemisphere mapping (2026-11-30)

What: entries store 8 x 8 directions on the hemisphere around the entry
normal, mapped with Shirley-Chiu concentric square-to-disk plus Lambert's
equal-area lift (Clarberg 2008).

Why: every texel covers exactly 2 pi / 64 sr, so integrals are plain sums
and texel sampling pdfs are p / (2 pi / 64). Verified: 640k uniform
directions land within 5% of the mean count in every texel.

Alternatives: octahedral hemisphere (texel solid angles vary about 2x,
needs weights everywhere); SH only (cannot hold sharp light, the paper
uses SH only for diffuse resolve).

Sums use per-texel integrals (mean direction, mean SH basis), not texel
centers: centers overestimate irradiance by 3% at 8 x 8, which would add
light at every bounce (found by the unit test, 2026-11-30).

Revisit if: the GPU cost of the inverse mapping (atan2, sqrt) shows up in
profiles; a lookup table of 64 directions is the fallback.

## D2. Own island builder instead of xatlas (2026-11-30)

What: `OSCGISurfaceIslandBuilder`: region growing in a normal cone, plane
projection, per-island cache spaces, no packing.

Why: `modules/xatlas_unwrap` builds only for the editor, and games need
islands for procedural and streamed meshes. OSC-GI islands also need no
packing: keys name islands directly.

Alternatives: xatlas at import time (better charts, editor only, still
possible as an optional import step); one island per triangle (seams
everywhere, paper figure 10).

Revisit if: seams at island borders are visible in the test scenes; then
add xatlas charts at import, or adjacency-aware filtering across islands.

## D3. Island-local cache spaces (2026-11-30)

What: each island has its own rectangle per mip; keys include the island.

Why: no atlas packing, no wasted space between charts, and the spatial
filter cannot cross an island border by construction.

Cost: 20 bits of the 64-bit key; islands limited to 256 entries per side
(512 blocks would not fit 8 bits); large flat surfaces split into several
islands (a seam every 12.8 m at 5 cm entries).

## D4. 32-bit handles with generations (2026-11-30)

What: block handles of 24-bit slot + 8-bit generation instead of the
paper's 64-bit addresses (its neighbor pointers).

Why: half the size of neighbor links, and a stale handle is detected
instead of reading recycled memory. 16M blocks is far above any budget.

Risk: an 8-bit generation repeats after 256 reuses of a slot; the
directory drops keys on eviction so no live structure keeps an old
handle that long.

## D5. World-space fallback next to the on-surface caches (2026-11-30, built)

Built as below, with irradiance instead of outgoing radiance (a reader
applies its own surface's albedo and emission, so one cell serves
surfaces of different materials). Cells: position quantized at
max(2 x secondary size, 64 pixels at the cell's distance), rounded to a
power of two of the secondary size, plus the dominant normal axis (6
faces); 8 linear probes; cells unused for the lifetime are reused in
place. Secondary entries feed their cell; MODE_GRID updates the cells used
last frame that no entry fed in 8 frames.

Read where no entry answers: ray hits on surfaces without islands, beyond
the GI distance, when the pool is full, and before a secondary entry's
first update; pixels on surfaces without islands. Not pixels beyond the
GI distance: there the coarse cells measured 0.6 dB worse than the
renderer's own ambient light (outdoor view).

Measured against the path tracer (8 diffuse bounces, 960x540): stress
view (4,000 MultiMesh cubes) 17.9 to 23.7 dB; room indirect light error
17.2% to 12.6%, indirect 0.88x to 1.08x of the path tracer's (the front
wall behind the camera had no islands, so rays found it black). The
room's whole-frame PSNR fell (30.3 to 28.9 dB) because the raster's
direct light is 1.19x the path tracer's there; with too little indirect
light the two errors had cancelled. Interior and outdoor unchanged.

Original proposal:

What: a spatial hash grid (position + normal octant, distance-scaled
cells) of outgoing radiance, written by secondary updates, read only where
no valid secondary entry exists; DDGI as far field where present.

Why: covers the frame-delay gap of new secondary entries, the far field
beyond the GI distance, foliage policy and future software tracing
(RESEARCH.md section 4). Unity's Distance Fallback, Lumen's world radiance
cache and GI-1.0's hash grid play the same role.

Rule: never blended over a valid on-surface entry, so it cannot add leaks
where the on-surface cache works.

Revisit after Phase 5: measure the dark frames after disocclusion with
and without it.

## D6. Visibility from ray queries first (2026-11-30, proposed)

What: identify the surface under each pixel by a ray query from the
camera to the depth buffer's point, instead of a new prepass attachment.

Why: no change to the Forward+ prepass shaders, whose variants are
grouped and skipped per material (docs/shader-permutations); one ray per
pixel is cheap on RT hardware.

Risk: raster and BLAS can disagree (LOD, alpha test, vertex animation);
the ray must accept hits within a depth tolerance. If mismatches are
common, add a primitive ID attachment to the prepass instead.

## D8. Per-cell triangle lists instead of a dense triangle ID grid (2026-11-30)

What: each island has a uniform grid whose cells list the triangles whose
bounds touch them; the lookup returns the triangle containing the point
(exact), or the nearest one clamped. The cell size follows the island's
mean triangle area, from 4 cells per entry side (the paper's mip bias -2)
to one cell per 64 entries.

Why: a dense grid of one triangle ID per cell at 4 cells per entry grows
with surface area: a 100 m terrain at 5 cm entries is 64M cells (256 MB).
Lists grow with the triangle count, and a point always finds its own
triangle, which the paper's single ID per cell only approximates (its
figures 4 and 5). Unit test: two 100 m triangles take under 64 KiB; 200
slivers in one entry are all found exactly.

Cost: a GPU lookup reads a short list (about two triangles) instead of
one ID. Revisit if the update pass is bound by it.

## D9. Islands too large for the key start at a coarser mip (2026-11-30)

What: `Island::min_mip`, the finest level an island uses, above 0 when
the island is wider than `max_island_entries` at mip 0.

Why: the builder cannot split a single triangle, and one 100 m triangle
would overflow the key's 8-bit block coordinates. Such surfaces get
coarser entries instead (rare: huge flat triangles).

## D10. Islands built from GPU buffers in the background (2026-11-30)

What: `OSCGIIslandCache` copies a surface's position stream and indices
back with `buffer_get_data_async()` (no stall), decodes them
(`OSCGIMeshSurfaceData`, float or compressed positions, 16 or 32 bit
indices) and builds islands on WorkerThreadPool; at most 8 readbacks per
frame and 4 builds at a time. One entry per mesh surface, shared by its
instances; rebuilt on `rt_invalidation_counter` changes; dropped when the
mesh is freed, after 600 unused frames, or 60 frames after OSC-GI is off
everywhere. Visible meshes are found from the view's instance lists,
4096 instances per frame in a rotating window.

Why: `ArrayMesh` keeps no CPU copy of its arrays and the RenderingServer
copy path stalls; import-time islands would miss procedural meshes.

Measured (RTX 5070, DDGI test project): room 12 surfaces, 86 islands,
4356 triangles, 601 KiB; interior 44 surfaces, 339 islands, 26546
triangles, 1.8 MiB; all ready by the first statistics line (frame 120).

## D11. Light importance sampling without ReSTIR reservoirs (2026-11-30)

What: each secondary entry update sends 4 shadow rays to lights picked by
importance (power over squared distance) from all of the scene's lights
(up to 64, Forward+'s ray tracing light list), and 16 to emissive meshes
picked the same way. The entry's temporal blend averages them over its
history.

Why: ReSTIR DI resamples per pixel to cut noise in one frame. A cache
entry already averages its estimate over 4 to 8 updates and is shared by
many pixels, so reservoirs would add memory per entry and a reuse pass
for noise the history removes anyway. Revisit for scenes with thousands
of lights.

Measured: the interior (sun, emissive panels) steady at 40.4 dB against
the path tracer; flicker 0.126.

## D12. Glossy reflections from the filtered SH (2026-11-30)

What: for roughness between the ray threshold and 0.6, the GGX lobe is
taken as a spherical Gaussian (sharpness 2 / alpha^2) and applied to the
spatially filtered SH of the four entries around the pixel (band l
scaled by exp(-l (l + 1) alpha^2 / 4)), blended by their bilinear
weights. Above 0.6 the scene shader keeps the environment's specular
light scaled by OSC-GI's irradiance.

Why: the paper importance-samples the primary entry's texels, picks one
of the four entries at random (stochastic trilinear) and relies on a
temporal filter after it. Without one this flickered: room flicker 0.301
and 29.4 dB against 0.119 and 30.0 dB with glossy off. Blending the four
entries deterministically still read noisy per-texel radiance (0.184,
29.4 dB). The filtered SH (0.130, 30.2 dB) beats glossy off. SH L2 holds
no sharp detail, which is why smoother surfaces trace rays.

## D13. Moved instances keep their entries (2026-11-30)

What: the ray tracing build marks instances whose transform changed
(`TransformStatus::MOVED`); OSC-GI sets one bit per instance surface slot
for them. The eviction pass cuts the history of their entries to 3
samples, schedules them this frame, and drops a secondary entry's world
sample point (-1) so the next ray hit gives a new one, keeping its
history and material.

Why: entries live on the instance's islands in mesh space, so after a
rigid move they still describe the same surface; only their light is
stale, and a secondary entry's sample point (in world space) is wrong.
Evicting them would drop their history and flash dark.

Measured: the bleed view's object marked moving every frame (`--jitter`)
against the path tracer, 33.2 dB, static 33.4 dB. A rotating box stopped
after 300 frames (4x speed, 8-frame mean): history cut to 1, 3 or not
cut all within 0.15 dB of each other (32.2 to 32.4 dB, run noise 0.1 dB;
the box is a small part of the frame). The sample point refresh is what
keeps shadow rays starting on the surface.

## D14. Secondary entries grow with distance (2026-11-30)

What: a secondary entry is at least 32 pixels wide at its distance from
the camera (`OSC_SECONDARY_MIN_PIXELS`), and at least the preset's
secondary surface size.

Why: rays from the view reach far geometry that covers few pixels; at a
fixed world size it filled the pool outdoors. The paper lowers the
secondary resolution with distance too.

Measured (Medium, 960x540): outdoor 55,371 of 55,378 blocks live with
380 failed allocations per frame, now 8,466 (28 MiB); interior 36,682,
now 19,581; room 14,203, now 13,283. Against the path tracer: room 30.3
dB, interior 40.2 dB (unchanged), outdoor 31.7 dB.

## D18. Denoising in cache space (2026-12-01)

What: OSC-GI's noise is removed where it starts, in the caches, with no
screen-space denoiser:

1. Low-discrepancy sampling: R2 points (Roberts 2018, the golden ratio's
   2D generalization) for bounce rays, primary ray jitter, emissive
   samples and grid rays, with a random offset per entry, indexed by the
   entry's own update count; sharp reflection rays use an animated R2
   dither mask per pixel (close to NVIDIA's spatiotemporal blue noise,
   no texture).
2. Guided primary rays: half of the 64 rays pick their direction by the
   stored radiance, half uniformly; a direction's estimate is the mean of
   its rays. Settled entries only (4 samples or more).
3. Noise-aware temporal control: per entry, the moments of its update
   value; resets decided from earlier updates only (fast mean, the last
   update's value, 3 sigma), never the current sample.
4. Reliable change signals replace the history: every light's unshadowed
   irradiance at a fixed anchor point (exact for any number of lights),
   and rays that meet entries whose light changed (two generations).
   Young entries (under 4 samples) update every frame.
5. Jittered secondary sample points (paper): one hit in four moves the
   point over the entry, so dappled light is averaged.
6. `diffuse_history` 16 (Medium; Low 12); the spatial filter widens by 2
   entries for young entries; pixels whose entries have no light yet
   take a settled matching world grid cell.

Why: the visible problem was spots (entry-to-entry differences in dark
areas lit by small bright patches, spread into 40 to 80 pixel blotches
by the spatial filter), run-to-run and slow drift, and slow light
response. Blue noise alone is a per-pixel sampling improvement; NVIDIA's
and AMD's denoisers (SVGF, ReBLUR, ReLAX, FidelityFX) steer temporal
accumulation and spatial blur by temporal variance, which here is done
per cache entry. Every control was checked for bias: decisions
correlated with the sample they weight made dark entries drift 15 to
36% bright or dip 14% dark (kb/mistakes/noise-correlated-history-decisions.md).

Measured (960x540 against 128 spp references, 1080p cost, RTX 5070):

| | Before | After |
| --- | --- | --- |
| Flicker, 32 frames: interior / texture / room | 0.129 / 0.698 (3.3% px) / 0.137 | 0.035 / 0.169 (0%) / 0.076 |
| Spots on the dark wall (band-pass, 1 frame) | 0.134 | 0.08 (path tracer 0.081) |
| Texture view, 600-frame means over runs | 0.89 to 1.28 | 1.06 to 1.11 |
| Light step (sun halved), 90% of the change | 108 frames | about 30 (65% at 4, 80% at 8) |
| PSNR room / interior / texture | 32.8 / 40.8 / 31.2 dB | 33.1 / 40.8 / 31.7 dB |
| OSC-GI GPU room / interior / outdoor | 1.26 / 1.53 / 1.21 ms | 1.27 / 1.64 / 1.43 ms |

## D17. Foliage policy: own entries by default (2026-11-30)

What: `foliage_world_grid` (off by default) makes alpha-tested surfaces
(instances the ray tracing scene does not force opaque, refraction
excluded; `RT_GEOM_FLAG_ALPHA_TESTED`) own no on-surface entries: their
pixels and the rays that hit them take the world grid (D5).

Why off: the quality target is the path tracer. Forest view (400 trees,
2,400 alpha-scissor leaf cards, 960x540, Medium, 128 spp references):

| | PSNR | Brightness | Cache | OSC-GI GPU (1080p) |
| --- | --- | --- | --- | --- |
| Own entries (default) | 26.2 dB | 1.103 | 31,289 blocks, 104 MiB | 2.11 ms |
| World grid | 21.5 dB | 1.307 | 9,052 blocks, 30 MiB | 1.15 ms |

The grid's cells span many leaves at different depths; a cell is lit
from its one sample point, so shadowed leaves get the light of sunlit
ones next to them (too bright). In the texture view (one canopy) the
grid costs 2.3 dB and saves nothing. The setting stays for scenes that
are short of cache memory or GPU time.

`world_space_fallback` now works as documented: off, no grid cell is
found or made (MODE_GRID is not dispatched) and the foliage policy is
off too.

## D16. Ray hits read the material's textures and alpha (2026-11-30)

What: every OSC-GI ray hit evaluates the material as the path tracer's
StandardMaterial3D hit group does: albedo texture times color, ORM
metallic, emission texture, and diffuse reflectance base color times (1 -
metallic). Candidates of non-opaque instances are alpha tested (scissor
threshold, stochastic alpha blend, refraction always hit) on every ray,
shadow rays included. The textures are the path tracer's bindless list
(`RenderGIRaytracingSceneRD::material_textures`), in a set OSC-GI makes
for its compute shader. The mip level covers the footprint the value
stands for: the entry size for a secondary entry's material, the cell
size for world grid hits, the ray's footprint for sharp reflections
(the entry's light scaled by the fine over the entry's albedo).

Why: rays used the material color only and traced every instance as
opaque, so textured surfaces bounced the wrong color and alpha-scissor
foliage blocked all light (kb/mistakes/flat-test-scenes-hid-texture-gap.md).
The flat-colored test views could not show it.

Measured (`--view=texture`, 128 spp references, 960x540, Medium): 24.9
dB and brightness 0.73 before, 31.3 dB and 1.04 after. The other views
unchanged (room 32.7, interior 40.8, outdoor 33.4, stress 24.7, bleed
33.8 dB). Cost at 1080p: up to 0.06 ms (interior 1.47 to 1.53 ms);
rays stay opaque-flagged when the scene has no non-opaque instance.

## D15. No software tracing (Phase 10, 2026-11-30)

What: OSC-GI keeps hardware ray queries for every ray. No distance-field
or software BVH tracer is built. Debug view 5 (World Grid Hits) stays as
the measurement for a later try.

Why: a distance-field hit has no triangle, so it cannot find its
on-surface entry (RESEARCH.md section 4); it can only read the world grid
(D5). Debug view 5 lights every ray hit from the grid, with the hardware
tracer's exact hits and visibility, so it is the best a software tracer
could do. Against the path tracer (128 spp, 960x540, Medium):

| View | Surface caches | Grid hits only |
| --- | --- | --- |
| room | 32.9 dB | 31.3 dB |
| interior | 40.7 dB | 34.3 dB |
| outdoor | 33.4 dB | 32.3 dB |
| stress (MultiMesh) | 24.8 dB | 24.6 dB |
| bleed | 33.6 dB | 32.5 dB |

The loss is largest where light bounces more than once in closed rooms
(interior, -6.4 dB): the grid's coarse cells mix light across corners. A
real distance-field tracer adds its own errors on top (leaks through thin
walls, missing thin geometry, no alpha test). The only time it saves is
the secondary pass (0.08 to 0.25 ms at 1080p), and the tracer itself
costs time. All GPUs that run the path tracer and DDGI here have
hardware ray tracing; others keep SDFGI and VoxelGI. The fork's D3D12
driver lacks ray tracing in the engine, not in hardware: the fix there is
DXR in the driver (D7), not a software tracer.

## D7. Vulkan only at first (2026-11-30)

The fork's D3D12 driver has no ray tracing (CUSTOM_BUILD.md, Known
limitations). OSC-GI follows the path tracer and DDGI: Vulkan, ray query
and buffer device address required (`OSCGICapabilities`).
