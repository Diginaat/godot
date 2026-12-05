---
type: Success
title: A parallel per-item phase with a serial follow-up for shared state
description: The scene cull's dirty instance update was 73% of the main thread at 100k moving meshes; splitting it into a worker phase for what each instance owns and a short serial phase for shared state took the frame from 41.1 to 22.8 ms, with identical images.
tags: [success, performance, threading, renderer]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T18:00:00+01:00 }
---

# What happened

`RendererSceneCull::update_dirty_instances()` updated each moved instance
on the main thread: AABB, BVH leaf, renderer transform, pairs with lights.
Most of that touches only the instance itself; a few writes are shared
(light shadows made dirty, pair lists, the pair allocator, Forward+'s
motion list and dirty lists). The update was split in two:

1. Worker threads, in chunks: everything the instance owns, plus the shared
   lists that can take entries with an atomic counter after growing them
   by the most entries beforehand. Each instance records the shared work
   it still needs as flags.
2. The main thread, in queue order: the flagged shared work, and the full
   serial update for every case the worker phase does not cover.

Two choices made it cheap and safe:

- A read-only check replaces most of the shared work: pairing again is
  only needed when the volumes an instance overlaps differ from its pair
  list, which a query of the volumes tree answers without writing.
- The worker phase covers one common case exactly (a moved mesh or
  multimesh with nothing else to update) and hands everything else to the
  serial code unchanged, so rare paths keep their tested implementation.

Result: windowed release parents 100k 41.1 to 22.8 ms per frame, 20k 7.5
to 4.15; images identical with moving lights, edge cases and TAA.

# When to use it

A main-thread loop over many items whose per-item work is mostly private
with a few shared writes. Measure the chunk size and the break-even count
with temporary environment knobs in a release build (here 256 items per
chunk, parallel from 8 chunks, the same as the render links).
