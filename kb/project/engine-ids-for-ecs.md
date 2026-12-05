---
type: Finding
title: Engine IDs as ECS entity handles
description: Every Object (nodes, meshes, materials, shaders) has an ObjectID and all server data has RIDs; both are index plus generation handles, enough to run an ECS beneath the Node API, with four gaps to close.
tags: [data-oriented, ecs, object, rid, scene-tree]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
sources:
  - id: entt
    resource: https://skypjack.github.io/2019-05-06-ecs-baf-part-3
    title: ECS back and forth part 3, sparse sets and entity versions
  - id: unity-entityid
    resource: https://docs.unity3d.com/6000.5/Documentation/Manual/instanceid-to-entityid-migration.html
    title: Unity manual, migrate from InstanceID to EntityId
  - id: mass-representation
    resource: https://dev.epicgames.com/documentation/unreal-engine/overview-of-mass-gameplay-in-unreal-engine
    title: Unreal Engine, MassGameplay overview (representation LOD)
  - id: godex
    resource: https://github.com/godotecs/godex
    title: Godex, an ECS module for Godot
---

# What exists (checked in the source, 2026-12-05)

| Thing | ID | Layout | Where the data lives |
| --- | --- | --- | --- |
| Every Object: Node, Resource (Mesh, Material, Shader, Script) | `ObjectID` | 64 bit: slot index (24 bits, up to 16.7M objects), validator (39 bits, a generation), ref-counted bit | One global `ObjectDB` slot table (`core/object/object.h`), pointer to the object |
| Server data: meshes, materials, shaders, render instances, physics bodies | `RID` | 64 bit: index (32 bits), validator (32 bits) | Per type `RID_Owner` / `RID_Alloc`: structs in 64 KB chunks (`mesh_owner`, `material_owner`, `shader_owner`, `instance_owner`) |
| Culling data of render instances | array index | dense | `RendererSceneCull::Scenario::instance_aabbs`, `instance_data` (`PagedArray`, packed for culling) |
| GPU instances, material parameters (this fork) | `gpu_slot`, `table_slot` | dense | GPU instance table, material parameter tables |

Back-links exist: render instances and physics bodies store the node's
ObjectID (`instance_attach_object_instance_id`,
`body_attach_object_instance_id`).

Both ID kinds are the handle ECS libraries use: an index into storage plus
a generation that catches stale handles after reuse.[^entt] Unity moved
GameObjects and entities onto one 64-bit `EntityId` the same way, reused
after destruction, so stored IDs must be checked.[^unity-entityid]

# Gaps for an ECS beneath the nodes

1. **Not dense per type.** ObjectDB slots mix every object (nodes,
   resources, editor objects), so "all Node3D in this tree" is not a
   contiguous range. Systems need their own dense tables: a sparse set
   from the ObjectID slot to a dense row,[^entt] or a dense slot assigned
   when the node enters the tree (as `gpu_slot` is for GPU instances).
2. **Lookups take a lock.** `ObjectDB::get_instance()` takes a global
   spin lock per call. Hot loops must hold dense rows or pointers, never
   resolve IDs per element.
3. **One node, several IDs.** A `MeshInstance3D` is its ObjectID plus a
   render instance RID, mesh and material RIDs, maybe a physics body RID.
   The ObjectID (or a dense row) is the entity; the RIDs are links in its
   rows. Meshes, materials and shaders are shared data (Unity shared
   components, Mass shared fragments): grouping by them is what the
   render backend's buckets and material tables already do.
4. **Tree lifetime, not object lifetime.** Rows must follow enter/exit
   tree, reparenting and `queue_free`, and structural changes must land
   at fixed points (command buffers), which map to the existing flush
   points (transform notification flush, process list rebuild).

Unreal's Mass keeps both worlds the same way: entities in chunks, actors
spawned only where a full object is needed (representation LOD).[^mass-representation]
Godex shows an ECS module can live inside the engine beside the scene
tree.[^godex]

# Consequence

No new ID system is needed. The backend ECS uses ObjectID as the stable
entity handle and adds dense, system-owned tables keyed by tree slots;
the Node API reads and writes those rows. See
[the plan](/project/data-driven-core-plan.md).

[^entt]: Sparse sets: index plus version, stale handles detected by version
[^unity-entityid]: Unity 6.4+ EntityId migration guide
[^mass-representation]: MassGameplay overview, representation subsystem
[^godex]: Godex README
