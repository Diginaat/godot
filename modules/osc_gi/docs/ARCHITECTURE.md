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
| GPU passes and shaders | `modules/osc_gi/rendering`, `shaders` (**built**) | The module includes renderer_rd headers, as `modules/lightmapper_rd` does. |
| Renderer hook | `RenderForwardClustered` (**built**): one optional provider pointer next to `_ddgi_process()` | The GI slot after the depth prepass already exists; OSC-GI fills the same ambient and reflection buffers. |
| Environment and editor | `Environment.osc_gi_enabled` (**built**), project settings, a WorldEnvironment configuration warning when it cannot run (**built**); debug views as a project setting | Same workflow as DDGI. |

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
turned off). It returns true where it can run (ray queries), and then
writes the GI buffers itself. With the module disabled at build time
nothing is registered and Forward+ runs as before.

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

### Cache keys and blocks (built)

A key is (instance surface, island, mip, block x, block y), packed in 64
bits; a block holds 2 x 2 entries. `OSCGICacheDirectory` maps keys to
32-bit handles (24-bit slot, 8-bit generation) in a fixed-capacity pool;
stale handles fail validation after reuse. Entries unused for the
lifetime are evicted. The GPU version (built) is an open-addressing
hash table rebuilt each frame from the live blocks, plus a free list, in
storage buffers, run by compute shaders; the CPU model is its
specification and test oracle. GPU_MEMORY_LAYOUT.md has the buffers.

### Directions (built)

8 x 8 texels per entry, equal-area concentric hemisphere mapping around
the entry normal; every texel spans 2 pi / 64 sr. Diffuse resolve via
L2 SH projected per entry.

## Frame pipeline (built)

The passes, their order and synchronization are in
[RENDER_PIPELINE.md](RENDER_PIPELINE.md). In short: evict and schedule,
visibility (pixel to entries, allocation), secondary update, world grid,
primary update, spatial filter, resolve (with reflections). The ray
tracing scene is the path tracer's (`RenderRaytracing`, one TLAS per
viewport); OSC-GI builds no BVH of its own.

New secondary entries are requested in frame N by the ray that hits
them and updated from frame N+1; until then the ray reads the world grid
cell there.

## World-space fallback (built, D5)

A hash grid of irradiance cells keyed by quantized position (size
growing with distance to the camera) and the dominant normal axis.
Secondary entries feed their cell after each update; MODE_GRID updates
the cells nobody feeds. Read only where no valid entry exists: surfaces
without islands (MultiMesh, procedural, deforming meshes), before a new
secondary entry's first update, beyond the GI distance, a full pool,
and alpha-tested surfaces with `foliage_world_grid` (D17). Off with
`world_space_fallback`.

## Dynamic geometry (built, D13)

Cache entries live on the instance's islands (mesh space), so rigid
motion moves them with the object. A moved instance's entries keep at
most 3 samples (scaled by `invalidation_sensitivity`) and its secondary
entries take a new world sample point at the next ray hit. Light changes
are caught by change detection in the updates (ALGORITHMS.md). Skinned,
blend-shape and vertex-animated meshes own no entries; the world grid
lights them.

## Large worlds and streaming (built)

Allocation stops at `gi_distance`; secondary entries grow with distance
(D14); unused blocks are evicted after `cache_lifetime_frames`, so
memory stays within the budget whatever the world size. Freed instances
release their instance surface slots after 256 unused frames (longer
than the lifetime, so no stale block is found by a new instance); the
island cache drops meshes that were freed or unused. The `--churn` test
rebuilds an area every 300 frames and stays bounded (BENCHMARKS.md).

## Threading

Island building runs on WorkerThreadPool and never touches the scene
tree. The per-frame path runs on the render thread and records GPU work
only; no CPU readback per frame (statistics come back with a few frames
of latency through the existing stats pattern of DDGI).
