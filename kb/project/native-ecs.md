---
type: Decision
title: Native ECS module (modules/ecs), milestone 1
description: A native ECS in its own module, not Flecs: script-defined components and batch systems, generation-checked handles, a population node drawn with MultiMesh, and live nodes bound to entities. Milestone 1 (playable editor slice) works end to end.
tags: [ecs, data-oriented, scene-tree, module, decision]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
sources:
  - id: flecs
    resource: https://github.com/SanderMertens/flecs
    title: Flecs, a fast entity component system for C and C++ (README, license)
  - id: unity-ecb
    resource: https://docs.unity3d.com/Packages/com.unity.entities@1.0/manual/systems-entity-command-buffers.html
    title: Unity Entities manual, entity command buffers
  - id: godex
    resource: https://github.com/godotecs/godex
    title: Godex, an ECS module for Godot
---

# Decision

Write the ECS natively in `modules/ecs` instead of embedding Flecs.

Flecs is MIT licensed, dependency-free C99 shipped as one source and header
pair, and fast[^flecs]. Its components are C structs registered from C or C++.
This build needs components defined by project scripts without recompiling,
stored as Variant types the Inspector can edit, and read by systems as
packed arrays. With Flecs every one of those would cross a translation layer
(script value to C struct and back), plus a large third-party file to keep
in sync. Natively, a column is a Godot packed array and a component is a
`Resource`, so the Inspector, saving and GDScript work unchanged. Godex[^godex]
took the native route too, for the same editor reasons.

The engine side of the handle question was settled earlier: see
[engine IDs as ECS entity handles](/project/engine-ids-for-ecs.md).

# Design (milestone 1)

- One `ECSWorld` per `SceneTree`, created only when an ECS node enters it.
  Ordinary scenes have no world and no per-frame cost.
- Handles are `int64`: slot index and generation. A stale handle never
  reaches another entity.
- A component is an `ECSComponent` script: stored properties are fields,
  resource values are defaults, `_update(batch, delta)` makes it a system
  called once per batch, `_spawned(batch)` sets starting values.
- Columns are packed arrays by field type; removal swaps the last row in.
- Structural changes during systems are queued and applied when the systems
  finish, the model of Unity's entity command buffers[^unity-ecb].
- `ECSPopulation3D` bakes a scene's meshes and draws one MultiMesh per mesh;
  `ECSEntity3D` is an ordinary node bound to one entity, with explicit
  transform ownership (ECS or node).
- Field writes use strict conversion: numbers convert to each other, a
  String never silently becomes 0 (found by the unit tests).

# Evidence

- Demo `misc/ecs_traffic_demo`: 2000 cars plus a bound `MissionCar`; the
  acceptance script passes (count, 15 nodes in the tree for 2001 entities,
  movement, a script stops the bound car while traffic moves).
- Unit tests `modules/ecs/tests/test_ecs.h`: 4 cases, 41 assertions pass
  (handles and generations, swap removal, deferred commands, ambiguous and
  mistyped fields, population, binding and warnings).

Working state, commands and next steps: `docs/ecs/MEMORY.md`.

[^flecs]: Flecs README and license, SanderMertens/flecs on GitHub.
[^unity-ecb]: Unity Entities 1.0 manual, "Entity command buffers".
[^godex]: godotecs/godex on GitHub.
