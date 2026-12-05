---
type: Proposal
title: Data-driven core beneath the Node API
description: Plan to move hot scene data into data-oriented stores, small scenes first, then big scenes, with Node, scenes and scripts working as they do now.
tags: [data-oriented, scene-tree, transforms, rendering-server, performance, plan]
status: draft
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
---

# Goal

Projects keep working unchanged (nodes, scenes, scripts, signals, editor,
callback order). The engine's own hot paths move to contiguous data,
batched calls and fewer allocations, the way Unity moves GameObjects onto
its ECS runtime ([research](/research/data-oriented-engines.md)). Every
step is measured against a control build of the same source and lands
only with exact behaviour (rules from the [scene runtime work](/project/scene-runtime.md)).

# Steps

| Step | Scene size | What | Measure |
| --- | --- | --- | --- |
| D0 | Small | Small-scene benchmarks next to the existing 100k ones: a level of 1-2k nodes with 50-200 moving bodies, a 500-Control UI, an enemy scene of 50 nodes instanced and freed 20 times a second; release template, Linux and Windows; profile with `perf` | Frame CPU ms (median, p95), instancing ms, memory per node; profile shares |
| D1 | Small | Node3D/Node2D setters with an unchanged value skip propagation (Godot issue 102934); decide which notifications stay | Moving-body level; behaviour tests for notifications |
| D2 | Small | Batched render transforms: moved VisualInstance3D nodes go into one per-frame list sent to the RenderingServer in one call, instead of one queued command each (Entities Graphics style); same for lights and physics-driven bodies | Command queue time, render thread time, frame ms at 200 / 2k / 20k moved instances |
| D3 | Small | Allocations per node and connection: pooled `Node::Data` parts, signal connection storage, StringName reuse in instancing (largest shares in the 2026-11-16 profiles) | Instancing ms, heap calls |
| D4 | Big | Backend ECS, first table: each Node3D in a tree gets a dense slot on enter (ObjectID stays the handle, see [engine IDs](/project/engine-ids-for-ecs.md)); a transform table (parent slot, local, global, dirty version) kept in depth order; propagation skips clean subtrees (Bevy) over contiguous memory; Node3D getters and setters read and write its row; enter, exit and reparent are queued and applied at the transform flush | `heavy`, `deep`, `wide` at 10k-100k; small scenes must not get slower |
| D4b | Big | More tables on the same slots where a profile shows the cost: process callbacks (native and script process lists as rows), render links (instance RID, `gpu_slot`) so moved transforms go to the renderer from the table in one batch (D2) |  Process loop and render sync ms |
| D5 | Big | Parallel propagation per root subtree on `WorkerThreadPool` once D4 lands; small workloads stay inline | Same, plus thread scaling |
| D6 | Huge | Opt-in entity layer for populations (chunk storage, queries, command buffers, baking from PackedScene, bound nodes), per the separate ECS plan; uses D2's render channel | The ECS plan's four-way benchmark |

# Done (2026-12-05, `dev-perf`)

Short benchmark (Linux, mono editor build, 3 runs; `scene_bench.gd`):
moving MeshInstance3D nodes were the outlier, about 420 ns per node in
the scene op against 125 ns for plain Node3D, and 12 ms more per frame at
20k. An `eu-stack` sample profile (400 samples of an unstripped relink)
put 25% of the frame in `update_dirty_instances`, 14% in
`instance_set_transform` (the first read of `Instance::transform`, a cache
miss) and 26% in the transform flush's notification dispatch.

- **Instance hot block**: the fields a move reads and writes are gathered
  at the end of `RendererSceneCull::Instance`, next to the RID validator
  `RID_Alloc` stores after each element.
- **D1, `set_position` only**: an unchanged origin returns before the
  propagation and notifications (the origin is never recomputed from the
  rotation or scale). `set_transform` and the rotation and scale setters
  are left as they are: an equal matrix still resets the cached Euler
  angles, which scripts can observe.
- **D2, batched render transforms**: during a transform flush,
  VisualInstance3D queues its move in two dense arrays on the SceneTree
  (`queue_render_instance_transform()`); the outermost flush sends them in
  one `RenderingServer::instances_set_transforms()` call (engine-internal,
  not bound). Order is kept and a node moved again in the same flush
  queues again, so its last move is its latest transform. Moves outside a
  flush, from another thread or with physics interpolation go as before.
  The cull resolves the RIDs with `RID_Alloc::prefetch()` 8 ahead, and
  `update_dirty_instances()` walks a dense RID array (the hot block 8
  ahead, base data 4, the geometry instance 2) instead of the list.
- **Flush prefetch**: every add to `xform_change_list` also goes into a
  dense array the flush prefetches 8 entries ahead from (never
  dereferenced, so stale entries are harmless).

| Scenario (frame ms) | Base | After |
| --- | --- | --- |
| heavy 20k, visual | 20.6-20.8 | 17.1-17.4 |
| heavy 2k, visual | 0.88-0.89 | 0.88-0.89 |
| heavy / sparse / instance / churn 2k, headless | 0.253 / 0.009 / 1.87 / 0.078 | 0.255 / 0.009 / 1.89 / 0.076 |

Big scenes gain (-16%); 2k fits in cache and shows no change. A render
of moved, hidden-and-shown, reparented and handler-moved instances is
pixel-identical to the base build. Unit tests were not run (the build has
no `tests=yes`).

# D4 done: the Node3D transform table (2026-12-05, `dev-perf`)

`Node3DTransformTable` (`scene/3d/node_3d_transform_table.h`) holds a row
per Node3D inside a tree: dirty bits, propagation epoch, `top_level`,
`disable_scale`, a "wants notification" flag, the parent row, the child
rows, the owner node, and the global and local transforms (144 bytes,
256-row pages). The node is the handle (`Node3D::Data::xform`); outside
a tree the handle points at a row inside the node, so the API never
branches. Propagation walks child rows and the global evaluation walks
parent rows; a node object is touched only to queue its notification
or for a dirty Euler local transform. Rows are taken on tree entry
(after the parent is known) and given back on exit (children leave
first); pages never move, so thread groups can write their rows while
the main thread adds others.

First attempt, rows with transforms only: deep 100k +43% (each node then
cost a node and a row cache miss). With everything the walks read in the
row, and the flags in the first bytes:

| Scenario (op ms) | Before | Table |
| --- | --- | --- |
| deep 100k | 10.8-11.1 | 6.4-6.7 |
| parents 100k | 1.10 | 0.67-0.75 |
| wide 100k | 0.74-1.19 | 0.68-0.74 |
| heavy 100k | 34.9-35.1 | 34.4 |
| deep / heavy 2k | 0.068 / 0.249 | 0.053 / 0.235 |
| instance 2k | 1.86 | 1.93 (+4%, the row taken on entry) |

A behaviour script (out-of-tree setup, top level, disable scale,
reparent keeping the global, Euler paths, a 50-node chain, ignored and
counted notifications, physics interpolation) prints the same on both
builds; the moving-instance render is pixel-identical; the editor opens
a 3D scene without errors.

Not yet: rows kept in depth order (the slot order is tree-entry order,
reused rows break it), and the Node base table (process lists, groups).

**Every subclass is in the table automatically.** The row is taken in the
base class's own `ENTER_TREE` (Node3D, CanvasItem), which runs for every
derived class: engine nodes, editor nodes, plugin nodes, script classes
and GDExtension classes. Nothing registers; a new class gets a row the
first time an instance enters a tree. Later tables follow the same rule.

# D4 done: the CanvasItem transform table (2026-12-05, `dev-perf`)

`CanvasItemTransformTable` (`scene/main/canvas_item_transform_table.h`)
does the same for 2D and UI: one row per CanvasItem in a tree (Node2D,
Control, every other subclass) with the invalid flag, `top_level`, a
wants-notification flag, parent and child rows, the owner and the
global and local transforms (80 bytes). Node2D keeps its local
transform in the row, so the global evaluation reads it without a call;
Control computes its local transform, so the row asks the owner. Both
tables share their page storage, `PagedRowTable<T>`
(`scene/main/paged_row_table.h`).

The old propagation called `_update_oversampling(false)` on the root once
per visited child; the row walk calls it once before and once after (it
only re-validates the root's global, so the state is the same).

| Scenario (op ms, headless) | Node3D table build | CanvasItem table |
| --- | --- | --- |
| heavy2d 2k | 0.336-0.340 | 0.320-0.325 |
| heavy2d 100k | 44.06-44.14 | 43.13-43.60 |
| parents2d 100k | 0.123-0.124 | 0.127 (+3%) |
| deep / heavy / instance 2k (3D) | 0.054 / 0.242 / 1.93 | 0.053 / 0.251 / 1.98 |

The gain is small: 2D propagation was already cheap next to its
notification and drawing work. The 3D rows differ by build noise (the
new build is the plain editor, the old one the mono editor). A 2D
behaviour script (Node2D, nested Controls with pivot and size changes, a
Node2D under a Control, top level, reparent, a 50-node chain,
notification counts) prints the same as the previous build; the 3D
script and render are unchanged; the editor opens projects and a 3D
scene without errors or leaks.

# D4b done: the node process table (2026-12-05, `dev-perf`)

Profile of 100k running Timers (internal process, `eu-stack` sampling):
30% `Node::can_process()` (the node's tree pointer, process mode and
process owner, each a cache line of a scattered 1 KB object), 21% the
notification forward, 8% the loop, and only 34% Timer's own work. 100k
script nodes spend about 2% in the loop; GDScript is the rest.

Research: Unity's [10000 Update() calls](https://unity.com/blog/engine-platform/10000-update-calls)
and its [custom update manager](https://docs.unity.com/en-us/engine/6000.5/manual/scripting/managing-update-order/events-per-frame-optimization)
docs (one dense array instead of per-object native callbacks, worth it
from hundreds of objects); Unreal's [tick groups](https://dev.epicgames.com/documentation/en-us/unreal-engine/actor-ticking-in-unreal-engine)
and [batched ticks](https://forums.unrealengine.com/t/batch-tick-support/2616595)
(batched by tick group and prerequisite, not by type, to cut per-tick
overhead; after Rare's [aggregated ticks](https://www.unrealengine.com/events/unreal-fest-europe-2019/aggregating-ticks-to-manage-scale-in-sea-of-thieves));
Flecs [queries](https://github.com/NrdyBhu1/flecs/blob/master/docs/Queries.md)
(iterate cached matches, skip what has nothing to do). Common rule: a
dense list, each object touched once, for its own work.

`NodeProcessTable` (`scene/main/node_process_table.h`): every node has a
24-byte row for its whole life (constructor to destructor, so every class
is in it; creation order, so an instanced scene's rows are together) with
the four process flags, both priorities, the resolved process mode and the
owner. Process lists hold row pointers; sorting and the can-process check
read rows; the node is touched only for its notification. The resolved
mode is refreshed in `ENTER_TREE` and `_propagate_process_owner()` (the
node whose mode changed and every descendant inheriting it). A row freed
during a pass is given back when the pass ends, as the pass iterates a
copy of the list. Rows prefetched 16 ahead, the node's start and tree
pointer 8 ahead, the script instance 4 ahead (see the
[mistake](/mistakes/removed-reads-were-hidden-prefetches.md)).

| Scenario (frame ms, headless) | Before | Process table |
| --- | --- | --- |
| native (timers) 2k | 0.044-0.050 | 0.033 |
| native 100k | 5.01-5.19 | 3.90-3.97 |
| script 2k | 0.416-0.431 | 0.389-0.403 |
| script 100k | 24.4-31.5 (bimodal) | 26.2-26.6 |
| instance 2k (op) | 1.93-1.98 | 1.99-2.02 (+2-3%, a row per node) |
| churn 2k (op) | 0.075-0.082 | 0.078-0.090 |

A behaviour script (priority ties, every process mode with pause on and
off, a parent disabled mid-frame, a callback that disables, frees and
adds later nodes, pausing mid-frame, reparenting between modes, physics
and internal processing, a sub-thread group) prints the same as the
previous build; the 2D and 3D scripts and the render are unchanged; the
editor runs without errors.

Groups were not moved: M1 and M3 already removed the group scans, and no
profile here shows group cost. A group table waits for one that does.

# D3 (2026-12-05, `dev-perf`): cheaper scene instancing

Editor profile of `instance` (20 scenes of 100 Node3D instanced and freed
per frame): 34% freeing (`remove_child`, exit tree), 32% instantiation,
about 20% malloc and free.

- **Intrusive owned list**: `Node::data.owned` was a `List<Node *>`, a heap
  element per owned node, which is every node of an instanced scene. It is
  now a `SelfList<Node>::List` linked through `Node::owned_link`: instance
  2k 1.99-2.02 to 1.88-1.94 ms (-4%), which more than recovers the
  process rows' cost. Owner bookkeeping (pack, instantiate, unique names,
  `replace_by`, clearing an owner, free) prints the same as before.
- Not done, with the reason: the `emit_signalp` cost in the editor profile
  is the debug-only check that a signal exists (nodes have no signal
  mutex), so release builds don't pay it; skipping the transform row's
  copy-back for nodes about to be freed is unsafe, as a script's
  `_exit_tree()` can move a child out of the subtree being freed.

D0 comes first: the 2026-11 profiles are of 10k-100k node workloads, and
small scenes may spend their time elsewhere (scripts, physics, rendering).
Steps whose share in the D0 profile is too small are skipped and noted.

# Not planned

- An ECS beneath every node (approach C, rejected: callback order, node
  identity and script semantics would all change).
- Converting scripts or nodes automatically into entities.
