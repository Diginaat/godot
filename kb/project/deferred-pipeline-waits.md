---
type: Finding
title: Draws with no pipeline ready wait for their specialized pipelines, all at once
description: When a Forward+ draw has neither its specialized nor its ubershader pipeline, recording stops, the rest of the list requests its missing specialized pipelines at the front of the WorkerThreadPool queue, one wait covers them all, and the list is recorded from that draw in order. Cold shader bench (120 new materials, --mv) 115 to 31-42 s; with the new low_priority_ubershaders setting 21.5 s. Warm runs and images unchanged.
tags: [renderer, forward-plus, shaders, pipelines, threading, stutter]
status: stable
sources:
  - id: bench
    title: devtools/test/shader_bench.sh --cold --mv (misc/large_world_test_project/shader_bench.tscn, --count=120), Vulkan, RTX 3060, NVIDIA 620.70.06, Ryzen 5 3600 (12 threads), production editor build, 2026-12-06, branch dev-render-mt
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# Problem

A draw whose specialized pipeline wasn't compiled drew with the
ubershader; if that wasn't compiled either, the render thread waited for
the ubershader (`get_pipeline(key, true)`). Ubershader pipelines cost
about 11x a specialized one in driver CPU (3.6 s against 0.3 s cold), and
the wait queued behind every other ubershader compile in the pool's FIFO
queue. Adding 120 materials in one frame stalled that frame until nearly
all ubershader CPU had run: 103-115 s.

# Change

In `_render_list_template()`:

1. The first draw with neither pipeline ready stops recording. The
   specialized pipeline is requested with `compile_pipeline(..., p_urgent)`,
   which posts the task at the front of the high-priority queue
   (`WorkerThreadPool::add_template_task(..., p_front)`).
2. The rest of the list only looks pipelines up (`try_get_pipeline()`,
   which doesn't request a compile) and requests its own missing
   specialized pipelines the same way. Nothing is recorded, so the bound
   state is untouched.
3. One wait covers all requested pipelines, which compile in parallel.
   The loop then runs again from the first deferred draw, in order, with
   deferring off; a failed specialized compile falls back to waiting for
   the ubershader as before.

Draw order and the final image are the same: the bench's last frame
matches the baseline pixel for pixel, with and without the setting.

`rendering/shader_compiler/low_priority_ubershaders` (default off) also
moves ubershader compiles requested at surface creation into the
low-priority queue (about a third of the threads). The loader path
(`mesh_generate_pipelines`) stays high priority.

# Measurements

Cold, one run each in sequence (baseline, change, change + setting):

| Build | Add frame (ms) | Settled (ms) | Specialized CPU (ms) | Ubershader CPU (ms) |
| --- | --- | --- | --- | --- |
| Baseline | 115,105 | 115,105 | 112,918 | 1,319,721 |
| Deferred waits | 42,389 | 54,454 | 220,579 | 1,301,616 |
| Deferred waits, final code (rerun) | 31,207 | 41,776 | | |
| + low_priority_ubershaders | 21,524 | 29,638 | 231,748 | 412,975* |

\* The process quit with ubershaders still queued: at low priority they
need minutes. Specialized pipelines cost twice as much CPU when compiled
next to ubershaders (driver contention), which is why the frame still
waits 31-42 s (three runs: 31, 36, 42) and not ~10 s.

Warm (Godot's caches filled, driver disk cache off): 0.58 s against 0.60 s
baseline.

# Trade-off of the setting

Until a surface's ubershader is compiled, each new variant of it (entering
a soft-shadow light, a lightmap, motion vectors) makes a frame wait for
the specialized pipeline (~0.3 s cold) instead of drawing with the
ubershader. That's why it is off by default.

# Next

The remaining cold stall is specialized pipeline CPU / threads. Lowering
it needs cheaper pipelines (Vulkan graphics pipeline libraries / fast
linking), or skipping draws until ready, which changes images.
