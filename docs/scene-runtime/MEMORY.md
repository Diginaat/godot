# Scene runtime: session memory

Entry point for the hybrid data-oriented SceneTree work. Read this first,
then the [roadmap](../implementation/scene-runtime-roadmap.md). Keep it
short; details go in the linked files.

## State

| Item | Value |
| --- | --- |
| Branch | `feat/scene-runtime` (from `feat/core-stl-simd-modernization` at `12cd0e0924`), worktree `GodotPhysxDev-core` |
| Phase | Complete (M0-M9), 2026-11-16 |
| Completed | M0: source analysis, three approaches compared, A chosen ([architecture](../architecture/hybrid-scene-runtime.md)), scenario benchmark and baseline ([numbers](../benchmarks/scene-runtime.md)); M1: `add_to_group` without the linear duplicate check (`instance` 100k -60%, `churn` 100k -51%); M2: children cache holes compacted on read (`churn_read` -15-17%); M3: group removals by recorded position (`churn` 100k -81%, `instance` 100k -70%); M4: Node3D propagation stops at dirty subtrees walked in the current notification epoch (`heavy` op 100k -32%); M5: node groups in a vector, `SNAME` in instancing (`instance` -20-24%, `churn` -8-10%, node -24 bytes); M6: prefetch in the process loop (`native` 100k -40%, `script` 100k -5%); M7 skipped; M8 not needed (2D already has the early-out; `heavy2d`, `parents2d` scenarios added) |
| Next | Roadmap complete (M9 done). Further ideas only from a new profile; candidates in the roadmap's not-done notes |
| Builds | Editor `production=yes tests=yes debug_symbols=yes`; release `target=template_release production=yes debug_symbols=yes disable_path_overrides=no` (for `--path`) |

## Design decisions

- S001: approach A first (targeted fixes inside the existing structures, no
  duplicate state); B (contiguous transform store) only as a measured
  experiment for deep / heavy-update scenes; C (ECS beneath the nodes)
  rejected for its semantic and maintenance cost.
- S002: compare candidates against a control build of the same source when
  effects are a few percent (code layout moves a build by about 1.5%).
- S003: judge scene-side changes on `op` time and headless runs
  (`--headless --visual` for MeshInstance3D notifications); windowed
  `-Visual` frames are renderer-bound and move 2-11% with code layout.
- S004 (M4): no work per transform notification. The early-out's
  invariant is kept by an epoch (`SceneTree::xform_change_epoch`, bumped
  per non-empty flush and when a dirty node starts to want notifications),
  not by cleaning notified nodes.

## Benchmark findings

- 2026-12-05 (`dev-perf`, D4): Node3D transform state lives in rows of
  `Node3DTransformTable` while in a tree; propagation and
  `get_global_transform()` walk rows (deep 100k -41%). A row must hold
  everything a walk reads: splitting transforms from the dirty bits made
  every node two cache misses (+43%).
- 2026-12-05 (D4): CanvasItem has the same table
  (`CanvasItemTransformTable`); Node2D's local transform is in the row.
  Rows are taken in the base class's ENTER_TREE, so every subclass
  (editor, plugin, script, GDExtension) is in the table automatically.
- 2026-12-05 (D4b): process lists hold `NodeProcessTable` rows (flags,
  priorities, resolved mode, owner; every node has one from constructor to
  destructor). The loop touches a node only to notify it; prefetch the
  script instance or script nodes lose what the old reads hid.
- 2026-12-05 (D5, D6): transform rows live from constructor to destructor
  (no copy in the node); a move with 4096+ child rows propagates on the
  worker threads; MeshInstance3D and friends are render links, queued by
  row and turned into render batch entries on the workers; concurrent
  global evaluation has one writer per row (`DIRTY_EVALUATING_GLOBAL`),
  which also fixes an upstream thread-group race. heavy2d "+10%" in release
  turned out to be a per-run layout mode (40.4 or 47.2 ms), not a
  regression. Details in kb/project/data-driven-core-plan.md.
- 2026-12-05: render links in 512-row tasks from 4096 rows (release
  sweep); the scene cull refits the geometry BVH (`DynamicBVH::refit_leaf()`,
  `refit_end()`) instead of reinserting each moved leaf: windowed release
  parents 100k 76.8 to 40.5 ms. Then the dirty instance update runs on the
  worker threads from 2048 instances (moved meshes; the rest and the
  shared-state follow-ups stay serial): 100k 41.1 to 22.8 ms, 20k 7.5 to
  4.15. Next on the main thread: the script's `rotate_y()` and the serial
  dirty marking in `_propagate_transform_rows()`.

- 2026-12-05 (`dev-perf`): moved VisualInstance3D nodes send their render
  transforms in one batch per flush (`SceneTree::queue_render_instance_transform()`,
  `RenderingServer::instances_set_transforms()`), with prefetched cull
  loops and flush: `heavy` 20k visual 20.7 to 17.3 ms. Details in
  [kb/project/data-driven-core-plan.md](../../kb/project/data-driven-core-plan.md).

- 2026-12-06 (`dev-render-mt`): creating instantiate's nodes on worker
  threads is slower past 3 tasks (40 ms serial, 35 on 3, 55 on 6-12 per
  100k nodes);
  serial profile: constructor 51%, off-tree parent link 26%, groups 13%.
  [kb/project/parallel-node-creation-measured.md](../../kb/project/parallel-node-creation-measured.md).

- Profiles (core branch): children cache rebuilds 5.8% and group add
  scans 2.0% of a node-churn main thread; allocations 14.6% of scene
  instancing (signals, renderer tracking, ClassDB creation).
- Baseline: `instance` and `churn` scale quadratically (group scans);
  `deep`, `wide`, `parents`, `heavy` turn memory-bound at 100k nodes (a
  Node3D is about 1.45 KB). Release is 10-25% faster than editor builds
  where allocations or scripts dominate.
- The benchmark project needs `low_processor_mode_sleep_usec=0` (headless
  sleeps 6.9 ms per frame otherwise); release templates need
  `disable_path_overrides=no` and an editor-made `.godot` cache.

- New per-node fields go into existing padding: M2's first layout made
  each node 8 bytes larger and `wide` at 100k 9% slower.

- Group scans were the whole quadratic cost: after M1 and M3, `churn` at
  100k is 97.1 to 9.05 ms, `instance` 2,000 to 247 ms.

- 2026-11-27 (engine performance brief, `docs/optimization/`): the M6
  prefetch missed the script instance pointer, the script instance and
  Node3D's local transform; GDScript notifications allocated per call.
  `script` 100k 36.1 to 23.6 ms. Adding prefetches for every node slows
  `native` at 100k: extra lines only for scripted nodes
  ([kb/project/process-loop-misses.md](../../kb/project/process-loop-misses.md)).

## Known issues

- Editor builds measure with `DEBUG_ENABLED` allocation accounting; use the
  release template for final numbers.
- The worktree's `bin/` needs the Streamline runtime (`sl.*`, `nvngx_*`,
  copied from the main checkout) or the PhysX smoke checks fail on the
  DLSS init error.
- `scene_bench.ps1` list parameters need `& script -Scenarios @(...)`;
  `powershell -File` passes a comma list as one string.

## Failed experiments

- M5 rest (on paper): `AHashMap` for the children map reorders on erase
  (child notification order); a shared element pool would gain about 2%.

- M4 by cleaning notified nodes (in the handler, or after the handlers in
  the flush): 50-75 ns per notified node.

## Resume

1. `git status -sb`, `git log -3 --oneline` in `GodotPhysxDev-core`.
   Read `kb/mistakes/iterated-builds-instead-of-design.md` and
   `kb/mistakes/renderer-bound-frame-for-scene-changes.md`.
2. Read the roadmap row of the next milestone and the benchmark page.
3. Build, run `devtools/test/scene_bench.ps1` for the touched scenarios
   with the previous binary copied as a baseline.
