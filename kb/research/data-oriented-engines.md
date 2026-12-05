---
type: Reference
title: Data-oriented engine cores (Unity DOTS, Unreal Mass, Bevy, Flecs)
description: How shipped engines make their core data-driven, and how Unity moves GameObjects onto ECS without breaking projects; what applies beneath Godot's Node API.
tags: [research, data-oriented, ecs, scene-tree, transforms, performance]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
sources:
  - id: unity-chunks
    resource: https://learn.unity.com/course/dots-best-practices/unit/part-3-implementation-and-optimization/tutorial/part-3-3-minimizing-cache-misses
    title: Unity DOTS best practices, minimizing cache misses
  - id: unity-structural
    resource: https://docs.unity3d.com/Packages/com.unity.entities@1.3/manual/optimize-structural-changes.html
    title: Unity Entities, optimize structural changes
  - id: unity-ijobchunk
    resource: https://docs.unity3d.com/Packages/com.unity.entities@0.11/manual/chunk_iteration_job.html
    title: Unity Entities, IJobChunk and change filtering
  - id: unity-transforms
    resource: https://docs.unity3d.com/Packages/com.unity.entities@1.3/manual/transforms-concepts.html
    title: Unity Entities, transform concepts
  - id: unity-baking
    resource: https://docs.unity3d.com/Packages/com.unity.entities@1.2/manual/baking-phases.html
    title: Unity Entities, baking phases
  - id: unity-graphics
    resource: https://docs.unity3d.com/Packages/com.unity.entities.graphics@1.2/manual/entities-graphics-performance.html
    title: Unity Entities Graphics performance
  - id: unity-ecs-for-all
    resource: https://discussions.unity.com/t/ecs-development-status-for-unity-6-6/1724480
    title: Unity, ECS development status for Unity 6.6 (ECS for all)
  - id: unity-roadmap
    resource: https://digitalproduction.com/2025/11/26/unitys-2026-roadmap-coreclr-verified-packages-fewer-surprises/
    title: Unity 2026 roadmap summary (Unite 2025)
  - id: mass
    resource: https://dev.epicgames.com/documentation/unreal-engine/overview-of-mass-entity-in-unreal-engine
    title: Unreal Engine, MassEntity overview
  - id: bevy
    resource: https://docs.rs/crate/bevy_transform/0.19.0/source/src/systems.rs
    title: bevy_transform 0.19 propagation systems (source)
  - id: flecs
    resource: https://ajmmertens.medium.com/building-an-ecs-data-oriented-hierarchies-62fb2847d100
    title: Mertens, Building an ECS, data-oriented hierarchies
  - id: godot-noop
    resource: https://github.com/godotengine/godot/issues/102934
    title: Godot issue 102934, setters with an unchanged value still propagate
  - id: godot-cpu
    resource: https://docs.godotengine.org/en/stable/tutorials/performance/cpu_optimization.html
    title: Godot docs, CPU optimization (node cost)
---

# Summary

**Unity DOTS (Entities).**

- Storage: entities with the same component set (archetype) share 16 KB
  chunks, one array per component inside the chunk. Many unique
  archetypes waste memory (100k unique archetypes: over 1.5 GB of mostly
  empty chunks).[^unity-chunks]
- Work: jobs run once per chunk (`IJobChunk`); a chunk-level change
  version lets a system skip chunks nobody wrote to since its last run
  (whole chunks, not entities).[^unity-ijobchunk]
- Structural changes (add/remove component, create/destroy) are sync
  points; they are recorded in entity command buffers and played back at
  fixed points.[^unity-structural]
- Transforms: `ParentSystem` applies hierarchy changes, then
  `LocalToWorldSystem` recomputes world matrices once per frame per
  hierarchy; roots are the cheap case. `LocalToWorld` may be a frame
  stale; exact reads use a separate compute call.[^unity-transforms]
- Authoring: GameObjects in a subscene are **baked** (bakers per
  component, then baking systems) into entity data, serialized, and
  re-baked incrementally on edit.[^unity-baking]
- Rendering: Entities Graphics builds instanced batches through
  BatchRendererGroup with per-chunk bounds as a first culling test;
  batching overhead makes it slower when few objects share a batch.[^unity-graphics]
- Direction: "ECS for all". Entities become core packages (6.4), a
  common `EntityId` for GameObjects and entities, ECS components on
  GameObjects, one hierarchy window: an incremental unification without
  re-architecting projects, still in progress in 6.6.[^unity-ecs-for-all][^unity-roadmap]

**Unreal Mass.** Archetypes in cache-sized chunks, stateless processors
with entity queries, traits (fragments + processors per feature) authored
as config assets, and chunks grouped by simulation LOD; changing an
entity's composition mid-processing moves it between archetypes and is
deferred.[^mass]

**Bevy.** Transform propagation pushes a dirty bit up to the ancestors and
skips every subtree without it; the tracking costs more than it saves in
very dynamic scenes (0.18 turned it off above 30% moving entities, 0.19
keeps it on with a parallel producer and traversal).[^bevy]

**Flecs.** Hierarchies as relationships; cascade queries iterate parents
before children (breadth first by depth), so a transform system walks
tables in depth order over contiguous data.[^flecs]

**Godot upstream.** Every node costs; per-frame callbacks and transform
propagation go node by node.[^godot-cpu] Node3D setters propagate even when
the value is unchanged (issue 102934, not merged).[^godot-noop]

# For this fork

- Unity's "ECS for all" is the model for the request: keep the authoring
  API (here: Node, Node3D, scenes, scripts) and move the hot data beneath
  it into data-oriented stores, one subsystem at a time, each measured.
- Candidates that keep the Node API, by scene size:
  - Small scenes: per-object overheads that every project pays
    (allocations per node, signal connections, StringName construction,
    no-op setters, one RenderingServer command per moved visual instance).
  - Big scenes: a per-tree transform store in depth order with dirty
    subtree skipping (Bevy, Unity `LocalToWorldSystem`, Flecs cascade), a
    batched render transform channel (Entities Graphics), parallel
    propagation per root on `WorkerThreadPool`.
  - Huge populations: an opt-in entity layer with chunk storage, queries,
    command buffers and baking from PackedScene (the separate ECS plan).
- The fork's own history: approach A (fixes inside the existing
  structures) is done; B (contiguous transform store) was left as a
  measured experiment; C (ECS beneath every node) was rejected for its
  semantic cost ([scene runtime](/project/scene-runtime.md)). See
  [the plan](/project/data-driven-core-plan.md).

[^unity-chunks]: Unity DOTS best practices, part 3.3
[^unity-ijobchunk]: Unity Entities manual, IJobChunk, skipping unchanged chunks
[^unity-structural]: Unity Entities manual, optimize structural changes
[^unity-transforms]: Unity Entities manual, transform concepts
[^unity-baking]: Unity Entities manual, baking phases
[^unity-graphics]: Entities Graphics manual, performance
[^unity-ecs-for-all]: Unity Discussions, ECS status for 6.6
[^unity-roadmap]: Digital Production, Unite 2025 roadmap summary
[^mass]: Epic, MassEntity overview
[^bevy]: bevy_transform 0.18/0.19 systems.rs and plugin docs
[^flecs]: Mertens, data-oriented hierarchies
[^godot-noop]: godotengine/godot#102934
[^godot-cpu]: Godot docs, CPU optimization
