# Native ECS (`modules/ecs`): working memory

Status, decisions, commands and the next step for the ECS module. Read it
before working on the module; update it at the end of each session.

- Branch: `ecs` (from `dev` at `0f68857c0ac1445b302cf2f6312d6ebccab844ea`).
- Decision record: [kb/project/native-ecs.md](../../kb/project/native-ecs.md).
- Demo and acceptance check: [misc/ecs_traffic_demo](../../misc/ecs_traffic_demo).

## Milestones

| # | Goal | State |
| --- | --- | --- |
| 1 | Playable editor slice: population node, script components and systems, bound live node, Remote count, demo | Done |
| 2 | Reusable gameplay API: own components, lifetime system, ownership tests, C# use | Next |
| 3 | Packed storage per component set, cached queries, parallel jobs, first benchmarks | |
| 4 | Baking, editor diagnostics, runtime inspection, export | |
| 5 | Comparative benchmarks (4 cases at 1k/10k/50k), polish, walkthrough | |

## What exists (milestone 1)

- `ECSWorld` (`ecs_world.*`): one per `SceneTree`, created lazily by the
  first ECS node and kept as tree meta `_ecs_world`. A scene without ECS
  nodes has no world and no `process_frame` connection, so ordinary scenes
  pay nothing (by construction; not timed).
  - Handles: `int64`, slot index in the low 32 bits, generation in the high
    32; `0` is never valid. Despawn bumps the generation.
  - Storage: one archetype per group (a population or a bound node). Each
    field is a column; columns are Variant packed arrays by type (bool,
    int, float, Vector2/3/4, Color; `Array` for the rest), transforms a
    `LocalVector<Transform3D>`. Removal swaps the last row in.
  - Tick on `SceneTree::process_frame` (before nodes' `_process` and the
    transform flush): pre-tick callbacks, systems by component type, queued
    spawns/despawns, post-tick callbacks. Groups whose owner can't process
    (paused) are skipped. No systems in the editor.
  - Spawn and despawn during a tick are queued (slot state `PENDING`) and
    applied when the systems are done, as in Unity's entity command buffers.
- `ECSComponent` (`ecs_component.*`): a `Resource` script; its stored
  properties are the fields, its values the defaults. `_update(batch, delta)`
  makes it a system, called once per batch; `_spawned(batch)` sets starting
  values. Type identity is the script path.
- `ECSBatch`: array access for a system (`read`/`write` packed arrays,
  positions, transforms, deferred `despawn`). Invalid after the call.
- `ECSPopulation3D`: bakes the scene's `MeshInstance3D` parts once, draws one
  RS MultiMesh per part (buffer written in post-tick, custom AABB from entity
  origins), spawns `count` entities in a box. Warnings: no scene, scene
  without meshes, unbaked nodes (scripts, bodies, ...), empty or plain
  behavior entries, no behaviors, no Camera3D in the edited scene.
  `entity_count` is a read-only editor property, so the Remote tree shows
  the live count. Search keywords in the class doc: ECS, entity, population,
  spawner, crowd, traffic, swarm.
- `ECSEntity3D`: an ordinary node bound to one entity with the population's
  components (same resources). `transform_owner` ECS (node follows after the
  tick) or Node (entity follows before the tick). Bound deferred after
  entering the tree; unbound on exit.

Ownership and tick rules, short: the world owns entity data; a population
owns its group and despawns it on exit; scripts may read/write fields at
any time; structural changes inside systems wait for the end of the tick.

## Commands

```
scons platform=linuxbsd target=editor -j11          # editor (non-mono)
# unit tests: copy modules/ecs into the tests worktree, then
scons platform=linuxbsd target=editor tests=yes -j11
bin/godot.linuxbsd.editor.x86_64 --headless --test --test-case="*ECS*"
# demo acceptance (prints "ECS DEMO OK", exit 0)
bin/godot.linuxbsd.editor.x86_64 --headless --fixed-fps 60 --path misc/ecs_traffic_demo -s tests/verify.gd
```

Regenerate class docs with `--doctool .` and then restore every file outside
`modules/ecs/doc_classes` (the other docs drift and are not this module's).
Never pass `--no-docbase`: it deletes the core docs.

## Results

- Demo (2000 cars + MissionCar, 60 FPS fixed, headless): all checks pass:
  count 2000, world 2001 entities, scene tree 15 nodes, traffic moves,
  `get_node("Traffic/MissionCar").set_value("speed", 0)` stops the car while
  the traffic keeps moving.
- Unit tests (`*ECS*`): 4 cases, 41 assertions pass. Whole suite without
  network tests: 1509 cases pass.

## Known issues

- One archetype per group: two populations with the same components don't
  share storage; queries across them are milestone 3.
- Systems are GDScript calls per batch; no parallel jobs yet.
- Entities don't follow when the population node moves at runtime.
- Configuration warnings aren't reachable from scripts (engine API), so the
  demo's new-user-mistake check lives in the unit tests.

## Next step

Milestone 2: components without a population (a lifetime component that
despawns after N seconds as the first engine-provided system), ownership
tests (a node freed during a tick, a population freed with live bound
nodes), and C# access to the same API.
