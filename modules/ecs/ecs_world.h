/**************************************************************************/
/*  ecs_world.h                                                           */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

#include "ecs_component.h"

#include "core/object/ref_counted.h"
#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"
#include "core/variant/callable.h"

class SceneTree;

// Entity storage and system execution for one SceneTree.
//
// Entities live in archetypes: tables of entities that have the same
// component types and belong to the same group. Every field of every
// component is one column, a packed array (structure of arrays), and the
// entity transforms are one more column. A group is what spawned the
// entities (a population, or one bound node): it holds the component
// resources whose values initialize new entities and whose _update()
// runs as the system for them.
//
// An entity is an int64 handle: slot index in the low 32 bits, slot
// generation in the high 32 bits. Freeing an entity bumps the generation,
// so an old handle never names a newer entity. Handle 0 is never valid.
//
// Frame order (one tick per SceneTree process frame, on the main thread,
// before nodes' _process()): groups' pre-tick callbacks (bound nodes that
// own their transform write it in), every component type's _update() in
// registration order over each archetype that has it, then the commands
// the systems queued (despawns and spawns, in the order issued, with
// _spawned() for the new entities), then the groups' post-tick callbacks
// (populations update their renderers, bound nodes read their transform).
// Systems of groups whose owner node cannot process (paused) are skipped;
// in the editor no system runs.
class ECSWorld : public RefCounted {
	GDCLASS(ECSWorld, RefCounted);

public:
	static constexpr uint32_t INVALID = UINT32_MAX;
	static constexpr uint32_t PENDING = UINT32_MAX - 1; // Spawn queued during a tick.

	// One field of every entity of an archetype.
	struct Column {
		Variant::Type element = Variant::NIL; // NIL: any Variant, in an Array.
		Variant data; // The packed array (or Array).

		void init(Variant::Type p_field_type);
		uint32_t size() const;
		void append(const Variant &p_value, uint32_t p_count);
		void swap_remove(uint32_t p_row);
		Variant get(uint32_t p_row) const;
		bool set(uint32_t p_row, const Variant &p_value);
		Variant slice(uint32_t p_offset, uint32_t p_count) const;
		bool assign(uint32_t p_offset, uint32_t p_count, const Variant &p_values);
	};

	struct ComponentType {
		String key;
		String name;
		LocalVector<ECSComponent::Field> fields;
	};

	struct Group {
		bool used = false;
		ObjectID owner; // The node that created the group (pause, population).
		LocalVector<uint32_t> types; // Component type IDs, sorted.
		LocalVector<Ref<ECSComponent>> components; // Parallel to types.
		LocalVector<uint32_t> archetypes;
		Callable pre_tick;
		Callable post_tick;
	};

	struct Archetype {
		uint32_t group = INVALID;
		LocalVector<uint32_t> types; // Same order as the group's.
		LocalVector<uint32_t> first_column; // Parallel to types.
		LocalVector<Column> columns;
		HashMap<StringName, int> column_names; // -1: ambiguous unqualified name.
		LocalVector<Transform3D> transforms;
		LocalVector<int64_t> entities;
		uint32_t size() const { return entities.size(); }
	};

private:
	struct Slot {
		uint32_t generation = 1;
		uint32_t archetype = INVALID;
		uint32_t row = 0;
	};

	struct PendingSpawn {
		uint32_t group = INVALID;
		LocalVector<int64_t> entities;
		LocalVector<Transform3D> transforms;
	};

	LocalVector<Slot> slots;
	LocalVector<uint32_t> free_slots;
	uint32_t alive_count = 0;

	LocalVector<ComponentType> types;
	HashMap<String, uint32_t> type_ids;
	LocalVector<Group> groups;
	LocalVector<uint32_t> free_groups;
	LocalVector<Archetype> archetypes;

	bool ticking = false;
	uint64_t tick_count = 0;
	LocalVector<int64_t> pending_despawns;
	LocalVector<PendingSpawn> pending_spawns;

	uint32_t _register_type(const Ref<ECSComponent> &p_component);
	uint32_t _archetype_for(uint32_t p_group);
	const Slot *_get_slot(int64_t p_entity) const;
	int64_t _alloc_entity();
	void _append_rows(uint32_t p_archetype, const int64_t *p_entities, const Transform3D *p_transforms, uint32_t p_count);
	void _remove_row(uint32_t p_archetype, uint32_t p_row);
	void _call_spawned(uint32_t p_archetype, uint32_t p_offset, uint32_t p_count);
	void _flush_commands();
	int _resolve_column(const Archetype &p_archetype, const StringName &p_field) const;
	void _on_process_frame();

protected:
	static void _bind_methods();

public:
	// The world of a SceneTree, created on first use (a tree that never
	// uses the ECS has none and pays nothing).
	static Ref<ECSWorld> get_for_tree(SceneTree *p_tree, bool p_create = true);

	// Groups (engine-facing: populations and bound nodes).
	uint32_t create_group(ObjectID p_owner, const Vector<Ref<ECSComponent>> &p_components);
	void free_group(uint32_t p_group);
	void set_group_callbacks(uint32_t p_group, const Callable &p_pre_tick, const Callable &p_post_tick);
	const Group *get_group(uint32_t p_group) const;
	const Archetype *get_archetype(uint32_t p_archetype) const;
	Archetype *get_archetype_mut(uint32_t p_archetype);
	const ComponentType &get_type(uint32_t p_type) const { return types[p_type]; }
	uint32_t get_group_entity_count(uint32_t p_group) const;

	// Spawns p_count entities into a group (deferred to the end of the
	// systems when called during a tick). Returns their handles.
	PackedInt64Array spawn(uint32_t p_group, const Transform3D *p_transforms, uint32_t p_count);
	void despawn(int64_t p_entity);
	void despawn_group(uint32_t p_group);

	// Runs one frame (see the class comment). p_run_systems false updates
	// only commands and callbacks (the editor's preview).
	void tick(double p_delta, bool p_run_systems);
	bool is_ticking() const { return ticking; }

	// Script API.
	bool is_alive(int64_t p_entity) const;
	int get_entity_count() const { return alive_count; }
	Variant get_value(int64_t p_entity, const StringName &p_field) const;
	void set_value(int64_t p_entity, const StringName &p_field, const Variant &p_value);
	Transform3D get_entity_transform(int64_t p_entity) const;
	void set_entity_transform(int64_t p_entity, const Transform3D &p_transform);
	PackedStringArray get_entity_fields(int64_t p_entity) const;
	Dictionary get_entity_data(int64_t p_entity) const;
	int get_archetype_count() const;
	uint64_t get_tick_count() const { return tick_count; }

	// Batch access for ECSBatch.
	Ref<ECSBatch> make_batch(uint32_t p_archetype, uint32_t p_component, uint32_t p_offset, uint32_t p_count);
	int resolve_column(uint32_t p_archetype, uint32_t p_component, const StringName &p_field) const;
	void queue_despawn(int64_t p_entity);
};
