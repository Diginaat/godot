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

D0 comes first: the 2026-11 profiles are of 10k-100k node workloads, and
small scenes may spend their time elsewhere (scripts, physics, rendering).
Steps whose share in the D0 profile is too small are skipped and noted.

# Not planned

- An ECS beneath every node (approach C, rejected: callback order, node
  identity and script semantics would all change).
- Converting scripts or nodes automatically into entities.
