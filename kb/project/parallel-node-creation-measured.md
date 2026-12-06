---
type: Finding
title: Creating a scene's nodes on worker threads makes instantiate slower
description: Measured, not added. A prototype that created the plain nodes of PackedScene::instantiate() on the WorkerThreadPool before the serial wiring loop took 55 ms per 100k Node3D on 6 or 12 tasks against 40 ms serial; 3 tasks 35-36 ms (-11%, one CCX). Node construction takes three global spin locks and the serial loop then reads nodes from other cores' caches. Profile of the serial path: constructor 51%, parent link 26%, groups 13%.
tags: [scene, instancing, threading, measured-not-added]
status: stable
sources:
  - id: run
    title: Scratch scripts on misc/scene_bench_project (100-node scene x1000 and 10k-node scene x10 per rep, headless, medians of 10 reps), temporary rdtsc timers in SceneState::_instantiate(), production editor build, Ryzen 5 3600 (12 threads), 2026-12-06, branch dev-render-mt. First runs had two unrelated headless processes on two cores, which penalized the threaded side most; the table below is the rerun on an idle machine.
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# Where instancing time goes (serial)

Per 100k `Node3D` in 100-node scenes: `instantiate()` 43 ms, `add_child()`
into the tree 43 ms, `free()` 66 ms. Inside `SceneState::_instantiate()`
(cycles per node): `ClassDB::instantiate()` (allocation and constructors)
928, `_add_child_nocheck()` under the off-tree parent 477, `add_to_group()`
230, owner 34, properties 33, meta 39.

# The prototype

Before the loop, every node with `n.instance < 0` and
`n.type != TYPE_INSTANTIATED` was created by `ClassDB::instantiate()` in one
high-priority group task (scenes of 1024+ nodes); the loop used those
objects. 10k-node scene, ms per 100k nodes:

| Tasks | Serial | 3 | 6 | 12 (all) |
| --- | --- | --- | --- | --- |
| Idle machine | 39.6-40.2 | 34.9-36.0 | 55.2-56.8 | 54.9-55.5 |
| Two cores busy (first runs) | 41.5-42.8 | 39.7-40.9 | 58.7-60.0 | 68.0-70.5 |

Two cores busy hurt the threaded side most: 12 tasks went from 55 to 69 ms,
serial from 40 to 42. Alternating builds doesn't make such a comparison
fair; benchmark threaded code on an idle machine.

# Why

- Each node takes three global spin locks: `ObjectDB` (`add_instance`),
  `NodeProcessTable` and the paged row tables. Construction is already
  thread-safe for loader threads, but not scalable.
- The serial loop that links parents, groups and owners then touches nodes
  built on other cores. The 3600 has two CCXs of 3 cores, each with its own
  L3: 3 tasks fit one CCX (-11%), 6 or more bounce the lock cache lines
  between them (+38%).
- The 3-task gain is about 3% of a full instantiate, add and free cycle, for
  scenes of 1024+ plain nodes, and would need a list of classes whose
  constructors are safe on workers: not worth the risk.
- Running scripts and server-creating constructors (physics bodies without
  a physics thread) on workers would also need a per-class safety list.

# What would help instead

- Whole `instantiate()` calls off the main thread (a level streamer or a
  WorkerThreadPool task, then `add_child()` deferred): the hitch leaves the
  main thread. `modules/level_streaming/` does this already.
- Serial costs: the constructor (allocation per node, three locks), the
  off-tree parent link (477 cycles per node) and group adds.
