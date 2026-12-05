---
type: Finding
title: Forward+ render lists filled on worker threads
description: Roadmap Phase 4.2/4.3. The CPU path fills render lists and writes instance data in parallel chunks on the WorkerThreadPool, then merges in a short serial pass, in chunk order. The output is the same as the single-threaded code. Instance bench, CPU path, render-list preparation: massive_100k 52.1 to 43.3 ms, lights_20k 16.7 to 14.1, shared_20k 15.3 to 13.8. A built-in validation mode compares every threaded list with an inline rerun.
tags: [renderer, forward-plus, threading, cpu, render-thread]
status: stable
sources:
  - id: bench
    title: misc/large_world_test_project/instance_bench.tscn with --stages, CPU path (no --gpu-instances), Vulkan, --render-thread safe, --gpu-profile, 640x360, 60 frames, RTX 3060, NVIDIA 620.70.06, Ryzen 5 3600 (6 cores, 12 threads), production editor build, 2026-12-06, branch dev-render-mt
  - id: naughtydog
    title: Gyrling, Parallelizing the Naughty Dog Engine Using Fibers, GDC 2015 (job systems, frame-centric work split into independent jobs)
    url: https://gdcvault.com/play/1022187/Parallelizing-the-Naughty-Dog-Engin
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What changed

`RenderForwardClustered::_fill_render_list()` and `_fill_instance_data()`
walked every visible instance and surface on the render thread. Both now
run in two phases:

1. **Parallel phase.** Chunks of `RENDER_LIST_CHUNK_SIZE` (1024) instances
   or elements run as one `add_template_group_task()` (high priority).
   Each chunk writes only what it owns:
   - Fill: its own lists (opaque or the pass list, alpha, motion), its
     primitive count, its "used" flags (SSS, screen, normal and depth
     texture, lightmap, opaque stencil) and the instances that need a
     lightmap SH capture slot.
   - Instance data: the element's `InstanceData` (straight to the mapped
     upload buffer), its `element_info` fields, and a per-element flag byte
     (`InstanceBatchFlags`: breaks GPU batching, can't repeat, same key as
     the element before, needs a texture-streaming feedback index), plus a
     copy of the AABB when local batches are on.
2. **Serial phase**, on the render thread, in chunk order:
   - Fill: append the chunk lists, sum the primitives, OR the flags, and
     hand out lightmap capture slots (the only shared counter). An instance
     past `max_lightmap_captures` gets the same fallback as before.
   - Instance data: the repeat runs, draw-call count, local-batch box merge
     and the texture-streaming feedback index, which all depend on the
     previous element.

The inline path is the same code run as one chunk, so there is one
implementation. Work goes to the pool only when the list has at least
`RENDER_LIST_THREADED_MINIMUM` (4096) entries, the pool has more than one
thread, and `rendering/limits/forward_renderer/threaded_render_lists` is
on (default). The same split covers shadow passes, since they go through
the same functions.

# Stability: same output, checked

`rendering/limits/forward_renderer/threaded_render_lists_validate` (debug
builds, off by default) runs every threaded fill and instance-data pass a
second time inline and compares:

- Fill: the three lists element by element (sort keys, flags and GI offset,
  colour pass mask and lightmap specular), primitive counts, and the used
  flags. The flags are restored to their value before the pass first, since
  ORing can't show a missing flag otherwise.
- Instance data: draw calls, every `InstanceData` record and every
  `element_info`. Both runs write to CPU arrays and only the threaded
  result is copied to the mapped buffer (see the
  [mistake](/mistakes/validated-through-write-combined-memory.md)).

Run 2026-12-06 with validation on: CPU path `shared_20k`, `massive_100k`,
`lights_20k`, `unique_lod_2k` and the GPU instance path on each case, no
mismatch and no error. Path tracer and DDGI smoke tests pass on Vulkan.

# Measurements

Medians of three alternating runs per side (baseline build without the
change, then the new build), ms of render-thread CPU per marker[^bench]:

| Case | Marker | Before | After |
| --- | --- | --- | --- |
| `massive_100k` | Fill Instance Data | 8.51 | 4.27 |
| | Fill Render List | 7.10 | 3.35 |
| | Fill Shadow Render List | 1.20 | 0.62 |
| | Fill Shadow Instance Data | 1.10 | 0.78 |
| | All markers | 52.10 | 43.33 |
| `lights_20k` | Fill Instance Data / Render List | 1.88 / 1.72 | 0.85 / 0.68 |
| | All markers | 16.73 | 14.11 |
| `shared_20k` | Fill Instance Data / Render List | 1.76 / 1.66 | 0.86 / 0.70 |
| | All markers | 15.31 | 13.77 |
| `unique_lod_2k` | All markers (below the threshold, inline) | 1.94 | 1.86 |

A/A spread between two baseline runs: 0.2 to 1.1 ms of the totals. In the
new build, turning the setting off brings the bodies back to the old
times (8.2 ms each), so the gain is the threading and not the build
layout.

# Why the speedup is about 2x on 12 threads

Temporary timers (removed) split the `massive_100k` opaque pass: the
parallel fill body takes 3.2 ms, the instance-data body 3.4 ms, the
serial instance-data scan 1.0 ms and the fill merge 0.1 ms. Tested and
ruled out:

- **False sharing between chunk records:** padding each chunk to its own
  cache lines changed nothing.
- **Write-combined upload memory:** writing the instance data to a CPU
  array instead of the mapped buffer made the body slower (3.4 to 4.1 ms),
  not faster.

What remains is memory-bound pointer chasing through instances, surfaces
and materials (the roadmap's D027: about 63 ns per element at 100k) on a
6-core CPU with SMT, where two threads share each core's L2. Making the
data the walk reads smaller and denser (roadmap 4.0 note) is the next
lever, not more threads.

# Next

- Sort Render List (2.8 ms at 100k) is now the largest single step: a
  radix sort on the 64-bit keys, or a parallel sort.
- The serial instance-data scan (1.0 ms): skip the local-batch box merge
  when no batch can form.
- Recording (draw lists, about 26 ms over four passes at 100k) dominates
  the rest; secondary command buffers only after a measurement shows the
  driver side allows it.
