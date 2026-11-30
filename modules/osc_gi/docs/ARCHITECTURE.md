# OSC-GI architecture

Status markers: **built** (in the code and tested), **planned** (designed,
not written). See IMPLEMENTATION_STATUS.md for the exact state.

## Overview

Two persistent radiance caches on the surfaces of meshes, in texture
space, as in Tatzgern et al. 2024 (RESEARCH.md section 1):

```
 camera pixels --(visibility)--> primary entries: incoming radiance (8x8), SH
                                     |  rays (guided / BRDF sampled)
                                     v
 ray hits ---------------------> secondary entries: outgoing radiance (8x8)
                                     |  32 cosine rays, previous frame
                                     v
                                 other secondary entries (multi-bounce)
 misses, far field, foliage ---> world-space fallback (hash grid) or DDGI
 rays to emitters / sky ------> direct radiance
```

The final pixel uses the primary cache with the pixel's own normal,
roughness and material, so the cache never blurs material detail: it
stores light arriving at the surface, not shaded color.

## Where the code lives

| Part | Location | Why there |
| --- | --- | --- |
| CPU core: constants, settings, capabilities, direction mapping, SH, allocator model, islands and mapping | `modules/osc_gi/core`, `cache`, `geometry` (**built**) | Independent of the renderer; unit tested without a GPU. |
| GPU passes and shaders | `modules/osc_gi/rendering`, `shaders` (**planned**) | The module includes renderer_rd headers, as `modules/lightmapper_rd` does. |
| Renderer hook | `RenderForwardClustered` (**planned**): one optional provider pointer next to `_ddgi_process()` | The GI slot after the depth prepass already exists; OSC-GI fills the same ambient and reflection buffers. |
| Environment and editor | `Environment` GI toggle like DDGI's, editor plugin in the module (**planned**) | Same workflow as DDGI. |

### Renderer hook (built, Phase 1b)

`RenderGIProviderRD` (`servers/rendering/renderer_rd/render_gi_provider_rd.h`)
is a small abstract class with one registered instance:

- `bool begin_view(RenderDataRD *)`: asked per view before the prepass,
  before DDGI. True means the provider owns the view's indirect light:
  SDFGI, VoxelGI and DDGI are skipped, the prepass writes normals and
  roughness (`using_gi_provider` joins `using_ddgi` wherever GI buffers
  are needed);
- `void process_view(RenderDataRD *, const RID *normal_roughness_slices)`:
  in the GI slot after the prepass; writes the ambient (rgb, a coverage)
  and reflection buffers;
- `debug_draw_view()`: before upscaling.

The module registers `OSCGIRenderer` at servers level (when
`RD_ENABLED`). Per view, it checks the project setting (one cached
lookup when off), `Environment.osc_gi_enabled` and the device
capabilities; where on, it keeps a `ViewData` in the view's
`RenderSceneBuffersRD` (freed with the view, or as soon as OSC-GI is
turned off). It returns false until Phase 4 writes the GI buffers, so
the other GI methods keep working meanwhile. With the module disabled
at build time nothing is registered and Forward+ runs as before.

## Data model

### Surface islands (built)

`OSCGISurfaceIslandBuilder` splits each mesh surface into islands:
connected triangles (welded at seams) whose normals stay within 50
degrees of the island axis, at most 256 entries per side and 8192
triangles. Each island is its own cache space (no atlas packing). A
triangle ID grid 4 x 4 cells per mip 0 entry (mip bias -2) maps cache
texels back to triangles; empty cells take the nearest claimed cell and
barycentric weights are clamped into the triangle, so every sample point
is on the surface. Degenerate triangles get no cache space.

(Updated in Phase 2: the lookup grid lists every triangle touching a cell
and finds the containing triangle exactly, with the cell size following
the triangle size, D8; islands too wide for the key start at a coarser
mip, D9. The cache that builds them from GPU buffers is D10.)

Islands depend only on the mesh, so one result serves every instance of
it. Lighting does not: cache keys carry a per-instance-surface id.

Serialization (planned): islands are rebuilt on a worker thread when a
mesh is first drawn with OSC-GI on, keyed by
`OSCGISurfaceIslands::source_hash` and `FORMAT_VERSION`; the editor can
store them in the import cache so games load them instead.

### Cache keys and blocks (built as CPU model)

A key is (instance surface, island, mip, block x, block y), packed in 64
bits; a block holds 2 x 2 entries. `OSCGICacheDirectory` maps keys to
32-bit handles (24-bit slot, 8-bit generation) in a fixed-capacity pool;
stale handles fail validation after reuse. Entries unused for the
lifetime are evicted. The GPU version is an open-addressing hash table
plus free list in storage buffers, run by compute shaders; the CPU model
is its specification and test oracle.

### Directions (built)

8 x 8 texels per entry, equal-area concentric hemisphere mapping around
the entry normal; every texel spans 2 pi / 64 sr. Diffuse resolve via
L2 SH projected per entry.

## Frame pipeline (planned)

| # | Pass | Notes |
| --- | --- | --- |
| 1 | TLAS / geometry update | Existing `RenderRaytracing` per-viewport state; no second BVH. |
| 2 | Visibility | Ray query per pixel (or per 2x2 at Low) from the camera to the depth buffer's surface: gives instance, primitive and barycentrics without changing the prepass. Alternative measured later: a primitive ID attachment in the prepass. |
| 3 | Primary requests | Pixel -> island coordinate -> mip from the projected entry footprint and the mip bias -> key. Wave-level dedup, then a hash insert. |
| 4 | Allocation | Free-list pop; on failure the request falls back to the next coarser mip, then to the world-space fallback. |
| 5 | Schedule | Rotating quarter of live texel quads + all new entries, capped by the ray and time budgets; indirect dispatch args written on the GPU. |
| 6 | Secondary update | Direct light (baseline NEE, later ReSTIR) + 32 cosine rays into last frame's secondary entries. |
| 7 | Primary update | Guided rays; hits read secondary entries (or request them; until valid, the fallback answers). |
| 8 | Temporal | EMA with 1 / count, capped by history; reset on invalidation. |
| 9 | Spatial | Separable radius-3 blur within islands, angle error test, parallax-corrected directions. |
| 10 | SH | Per updated primary entry. |
| 11 | Resolve | Trilinear over two mips per pixel; diffuse from SH with the pixel normal; glossy by importance sampling; writes ambient and reflection buffers. |
| 12 | Reflection rays | Below the roughness threshold, half resolution, reading secondary entries. |

Timing of new secondary entries: requested in frame N by pass 7, filled
by pass 6 of frame N+1, read from frame N+1 on. In frame N the ray
reads the world-space fallback, or the sky term if the fallback is off.

## World-space fallback (planned, D5)

A spatial hash grid of irradiance cells keyed by quantized position and
normal octant, cell size growing with distance to the camera. Every
secondary update also adds its outgoing radiance to the cell it lies in
(atomics, decayed each frame). Read only where no valid secondary entry
exists: before allocation completes, beyond the GI distance, on hits
flagged as foliage or fine geometry, and for software traced hits. Where
a `DDGIVolume` exists, the far field may read DDGI instead.

## Dynamic geometry (planned)

Cache entries live in object space of the instance (islands are in object
space), so rigid motion moves them with the object. What changes is the
light they receive: a moved instance's entries get their sample counts
reset (fast re-convergence) and its neighbors' entries within a radius
get a partial reset scaled by `invalidation_sensitivity`. Skinned and
deformed meshes are out of the first scope (they receive light from the
fallback but do not own entries), like Unity's choice.

## Large worlds (planned)

Allocation stops at `gi_distance`; secondary entries farther than half of
it use a coarser surface size; the pool's LRU eviction keeps memory
bounded regardless of world size. Streamed-out meshes release their keys
through the directory (instance surface ids are recycled with a
generation, like block handles).

## Threading

Island building runs on WorkerThreadPool and never touches the scene
tree. The per-frame path runs on the render thread and records GPU work
only; no CPU readback per frame (statistics come back with a few frames
of latency through the existing stats pattern of DDGI).
