/**************************************************************************/
/*  ecs_world.cpp                                                         */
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

#include "ecs_world.h"

#include "core/config/engine.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/variant/variant_internal.h"
#include "scene/main/node.h"
#include "scene/main/scene_tree.h"

static const StringName &_world_meta_name() {
	static const StringName name = StringName("_ecs_world");
	return name;
}

// Column storage type for a field type: the packed array element when
// there is one, else NIL (an Array of Variants).
static Variant::Type _column_element(Variant::Type p_field_type) {
	switch (p_field_type) {
		case Variant::BOOL:
		case Variant::INT:
		case Variant::FLOAT:
		case Variant::VECTOR2:
		case Variant::VECTOR3:
		case Variant::VECTOR4:
		case Variant::COLOR:
			return p_field_type;
		default:
			return Variant::NIL;
	}
}

static Variant::Type _packed_type(Variant::Type p_element) {
	switch (p_element) {
		case Variant::BOOL:
			return Variant::PACKED_BYTE_ARRAY;
		case Variant::INT:
			return Variant::PACKED_INT64_ARRAY;
		case Variant::FLOAT:
			return Variant::PACKED_FLOAT64_ARRAY;
		case Variant::VECTOR2:
			return Variant::PACKED_VECTOR2_ARRAY;
		case Variant::VECTOR3:
			return Variant::PACKED_VECTOR3_ARRAY;
		case Variant::VECTOR4:
			return Variant::PACKED_VECTOR4_ARRAY;
		case Variant::COLOR:
			return Variant::PACKED_COLOR_ARRAY;
		default:
			return Variant::ARRAY;
	}
}

// Converts a value to a field's type; false when it can't be. Strict:
// numbers convert to each other, but a String never silently becomes 0.
static bool _convert(const Variant &p_value, Variant::Type p_type, Variant &r_out) {
	if (p_type == Variant::NIL || p_value.get_type() == p_type) {
		r_out = p_value;
		return true;
	}
	if (!Variant::can_convert_strict(p_value.get_type(), p_type)) {
		return false;
	}
	const Variant *args[1] = { &p_value };
	Callable::CallError ce;
	Variant::construct(p_type, r_out, args, 1, ce);
	return ce.error == Callable::CallError::CALL_OK;
}

// Calls p_func with the column's typed vector (Vector<T>) and the element
// value converter, for the packed element types.
#define ECS_COLUMN_DISPATCH(m_data, m_element, m_func) \
	switch (m_element) { \
		case Variant::BOOL: { \
			auto &vec = *VariantInternal::get_byte_array(&m_data); \
			auto to = [](const Variant &v) { return uint8_t(bool(v)); }; \
			auto from = [](uint8_t e) { return Variant(bool(e)); }; \
			m_func; \
		} break; \
		case Variant::INT: { \
			auto &vec = *VariantInternal::get_int64_array(&m_data); \
			auto to = [](const Variant &v) { return int64_t(v); }; \
			auto from = [](int64_t e) { return Variant(e); }; \
			m_func; \
		} break; \
		case Variant::FLOAT: { \
			auto &vec = *VariantInternal::get_float64_array(&m_data); \
			auto to = [](const Variant &v) { return double(v); }; \
			auto from = [](double e) { return Variant(e); }; \
			m_func; \
		} break; \
		case Variant::VECTOR2: { \
			auto &vec = *VariantInternal::get_vector2_array(&m_data); \
			auto to = [](const Variant &v) { return Vector2(v); }; \
			auto from = [](const Vector2 &e) { return Variant(e); }; \
			m_func; \
		} break; \
		case Variant::VECTOR3: { \
			auto &vec = *VariantInternal::get_vector3_array(&m_data); \
			auto to = [](const Variant &v) { return Vector3(v); }; \
			auto from = [](const Vector3 &e) { return Variant(e); }; \
			m_func; \
		} break; \
		case Variant::VECTOR4: { \
			auto &vec = *VariantInternal::get_vector4_array(&m_data); \
			auto to = [](const Variant &v) { return Vector4(v); }; \
			auto from = [](const Vector4 &e) { return Variant(e); }; \
			m_func; \
		} break; \
		case Variant::COLOR: { \
			auto &vec = *VariantInternal::get_color_array(&m_data); \
			auto to = [](const Variant &v) { return Color(v); }; \
			auto from = [](const Color &e) { return Variant(e); }; \
			m_func; \
		} break; \
		default: { \
			auto &vec = *VariantInternal::get_array(&m_data); \
			auto to = [](const Variant &v) { return v; }; \
			auto from = [](const Variant &e) { return e; }; \
			m_func; \
		} break; \
	}

void ECSWorld::Column::init(Variant::Type p_field_type) {
	element = _column_element(p_field_type);
	Callable::CallError ce;
	Variant::construct(_packed_type(element), data, nullptr, 0, ce);
}

uint32_t ECSWorld::Column::size() const {
	Variant &d = const_cast<Variant &>(data);
	uint32_t s = 0;
	ECS_COLUMN_DISPATCH(d, element, { (void)to; (void)from; s = vec.size(); });
	return s;
}

void ECSWorld::Column::append(const Variant &p_value, uint32_t p_count) {
	ECS_COLUMN_DISPATCH(data, element, {
		(void)from;
		const uint32_t base = vec.size();
		vec.resize(base + p_count);
		const auto value = to(p_value);
		for (uint32_t i = 0; i < p_count; i++) {
			vec.set(base + i, value);
		}
	});
}

void ECSWorld::Column::swap_remove(uint32_t p_row) {
	ECS_COLUMN_DISPATCH(data, element, {
		(void)to;
		(void)from;
		const uint32_t last = vec.size() - 1;
		if (p_row != last) {
			vec.set(p_row, vec[last]);
		}
		vec.resize(last);
	});
}

Variant ECSWorld::Column::get(uint32_t p_row) const {
	Variant &d = const_cast<Variant &>(data);
	Variant ret;
	ECS_COLUMN_DISPATCH(d, element, { (void)to; ret = from(vec[p_row]); });
	return ret;
}

bool ECSWorld::Column::set(uint32_t p_row, const Variant &p_value) {
	Variant converted;
	if (!_convert(p_value, element, converted)) {
		return false;
	}
	ECS_COLUMN_DISPATCH(data, element, { (void)from; vec.set(p_row, to(converted)); });
	return true;
}

Variant ECSWorld::Column::slice(uint32_t p_offset, uint32_t p_count) const {
	if (p_offset == 0 && p_count == size()) {
		return data; // Shares the storage; the caller's first write copies it.
	}
	Variant &d = const_cast<Variant &>(data);
	Variant ret;
	ECS_COLUMN_DISPATCH(d, element, { (void)to; (void)from; ret = vec.slice(p_offset, p_offset + p_count); });
	return ret;
}

bool ECSWorld::Column::assign(uint32_t p_offset, uint32_t p_count, const Variant &p_values) {
	ERR_FAIL_COND_V_MSG(p_values.get_type() != data.get_type(), false, vformat("Expected a %s for this field, got %s.", Variant::get_type_name(data.get_type()), Variant::get_type_name(p_values.get_type())));
	Variant &src_v = const_cast<Variant &>(p_values);
	uint32_t src_size = 0;
	ECS_COLUMN_DISPATCH(src_v, element, { (void)to; (void)from; src_size = vec.size(); });
	ERR_FAIL_COND_V_MSG(src_size != p_count, false, vformat("Expected %d values for this field, got %d.", p_count, src_size));
	if (p_offset == 0 && p_count == size()) {
		if (element == Variant::NIL) {
			// Arrays are shared by reference: copy so the column stays ours.
			data = VariantInternal::get_array(&src_v)->duplicate();
		} else {
			data = p_values; // Shares the caller's array (copy on write).
		}
		return true;
	}
	// Element-wise copy through Variants: partial writes happen only for
	// the spawn callback's range, which is small next to a frame's work.
	for (uint32_t i = 0; i < p_count; i++) {
		set(p_offset + i, src_v.get(i));
	}
	return true;
}

// Entities.

const ECSWorld::Slot *ECSWorld::_get_slot(int64_t p_entity) const {
	const uint32_t index = uint32_t(uint64_t(p_entity) & 0xFFFFFFFF);
	const uint32_t generation = uint32_t(uint64_t(p_entity) >> 32);
	if (index >= slots.size() || slots[index].generation != generation || slots[index].archetype == INVALID) {
		return nullptr;
	}
	return &slots[index];
}

int64_t ECSWorld::_alloc_entity() {
	uint32_t index;
	if (free_slots.size()) {
		index = free_slots[free_slots.size() - 1];
		free_slots.resize(free_slots.size() - 1);
	} else {
		index = slots.size();
		slots.push_back(Slot());
	}
	alive_count++;
	return int64_t((uint64_t(slots[index].generation) << 32) | index);
}

bool ECSWorld::is_alive(int64_t p_entity) const {
	return _get_slot(p_entity) != nullptr;
}

// Component types and groups.

uint32_t ECSWorld::_register_type(const Ref<ECSComponent> &p_component) {
	const String key = p_component->get_type_key();
	if (const uint32_t *id = type_ids.getptr(key)) {
		return *id;
	}
	ComponentType type;
	type.key = key;
	type.name = p_component->get_type_name();
	p_component->get_fields(type.fields);
	const uint32_t id = types.size();
	types.push_back(type);
	type_ids.insert(key, id);
	return id;
}

uint32_t ECSWorld::create_group(ObjectID p_owner, const Vector<Ref<ECSComponent>> &p_components) {
	uint32_t id;
	if (free_groups.size()) {
		id = free_groups[free_groups.size() - 1];
		free_groups.resize(free_groups.size() - 1);
	} else {
		id = groups.size();
		groups.push_back(Group());
	}
	Group &g = groups[id];
	g = Group();
	g.used = true;
	g.owner = p_owner;
	// Types sorted by ID (one component per type; a duplicate type keeps
	// its first resource), so archetypes of equal sets match.
	LocalVector<Pair<uint32_t, Ref<ECSComponent>>> sorted;
	for (const Ref<ECSComponent> &c : p_components) {
		if (c.is_null()) {
			continue;
		}
		const uint32_t type = _register_type(c);
		bool duplicate = false;
		for (const Pair<uint32_t, Ref<ECSComponent>> &s : sorted) {
			duplicate = duplicate || s.first == type;
		}
		if (duplicate) {
			WARN_PRINT(vformat("ECS: component \"%s\" is listed twice; the first one is used.", types[type].name));
			continue;
		}
		sorted.push_back(Pair<uint32_t, Ref<ECSComponent>>(type, c));
	}
	sorted.sort_custom<PairSort<uint32_t, Ref<ECSComponent>>>();
	for (const Pair<uint32_t, Ref<ECSComponent>> &s : sorted) {
		g.types.push_back(s.first);
		g.components.push_back(s.second);
	}
	return id;
}

void ECSWorld::free_group(uint32_t p_group) {
	ERR_FAIL_UNSIGNED_INDEX(p_group, groups.size());
	ERR_FAIL_COND(!groups[p_group].used);
	despawn_group(p_group);
	// Spawns still queued for the group are dropped with it.
	for (PendingSpawn &ps : pending_spawns) {
		if (ps.group == p_group) {
			for (int64_t e : ps.entities) {
				const uint32_t index = uint32_t(uint64_t(e) & 0xFFFFFFFF);
				slots[index].archetype = INVALID;
				slots[index].generation++;
				free_slots.push_back(index);
				alive_count--;
			}
			ps.entities.clear();
			ps.group = INVALID;
		}
	}
	// The group's archetypes are empty now; keep them as free tables
	// (archetype IDs stay stable) and drop their component references.
	for (uint32_t a : groups[p_group].archetypes) {
		archetypes[a].group = INVALID;
	}
	groups[p_group] = Group();
	free_groups.push_back(p_group);
}

void ECSWorld::set_group_callbacks(uint32_t p_group, const Callable &p_pre_tick, const Callable &p_post_tick) {
	ERR_FAIL_UNSIGNED_INDEX(p_group, groups.size());
	groups[p_group].pre_tick = p_pre_tick;
	groups[p_group].post_tick = p_post_tick;
}

const ECSWorld::Group *ECSWorld::get_group(uint32_t p_group) const {
	ERR_FAIL_UNSIGNED_INDEX_V(p_group, groups.size(), nullptr);
	return groups[p_group].used ? &groups[p_group] : nullptr;
}

const ECSWorld::Archetype *ECSWorld::get_archetype(uint32_t p_archetype) const {
	ERR_FAIL_UNSIGNED_INDEX_V(p_archetype, archetypes.size(), nullptr);
	return &archetypes[p_archetype];
}

ECSWorld::Archetype *ECSWorld::get_archetype_mut(uint32_t p_archetype) {
	ERR_FAIL_UNSIGNED_INDEX_V(p_archetype, archetypes.size(), nullptr);
	return &archetypes[p_archetype];
}

uint32_t ECSWorld::get_group_entity_count(uint32_t p_group) const {
	ERR_FAIL_UNSIGNED_INDEX_V(p_group, groups.size(), 0);
	uint32_t n = 0;
	for (uint32_t a : groups[p_group].archetypes) {
		n += archetypes[a].size();
	}
	return n;
}

int ECSWorld::get_archetype_count() const {
	int n = 0;
	for (const Archetype &a : archetypes) {
		n += a.group != INVALID ? 1 : 0;
	}
	return n;
}

uint32_t ECSWorld::_archetype_for(uint32_t p_group) {
	Group &g = groups[p_group];
	if (g.archetypes.size()) {
		return g.archetypes[0];
	}
	// Reuse a freed table, else make one.
	uint32_t id = INVALID;
	for (uint32_t i = 0; i < archetypes.size(); i++) {
		if (archetypes[i].group == INVALID && archetypes[i].size() == 0) {
			id = i;
			break;
		}
	}
	if (id == INVALID) {
		id = archetypes.size();
		archetypes.push_back(Archetype());
	}
	Archetype &a = archetypes[id];
	a = Archetype();
	a.group = p_group;
	a.types = g.types;
	for (uint32_t t : g.types) {
		a.first_column.push_back(a.columns.size());
		const ComponentType &type = types[t];
		for (const ECSComponent::Field &f : type.fields) {
			const int column = a.columns.size();
			Column c;
			c.init(f.type);
			a.columns.push_back(c);
			a.column_names.insert(StringName(type.name + "." + String(f.name)), column);
			if (a.column_names.has(f.name)) {
				a.column_names[f.name] = -1; // Two components share the name: qualify it.
			} else {
				a.column_names.insert(f.name, column);
			}
		}
	}
	g.archetypes.push_back(id);
	return id;
}

void ECSWorld::_append_rows(uint32_t p_archetype, const int64_t *p_entities, const Transform3D *p_transforms, uint32_t p_count) {
	Archetype &a = archetypes[p_archetype];
	const Group &g = groups[a.group];
	const uint32_t base = a.size();
	for (uint32_t i = 0; i < p_count; i++) {
		a.entities.push_back(p_entities[i]);
		a.transforms.push_back(p_transforms[i]);
		const uint32_t index = uint32_t(uint64_t(p_entities[i]) & 0xFFFFFFFF);
		slots[index].archetype = p_archetype;
		slots[index].row = base + i;
	}
	// New rows take the values of the group's component resources.
	for (uint32_t ti = 0; ti < a.types.size(); ti++) {
		const ComponentType &type = types[a.types[ti]];
		const Ref<ECSComponent> &res = g.components[ti];
		for (uint32_t fi = 0; fi < type.fields.size(); fi++) {
			Column &c = a.columns[a.first_column[ti] + fi];
			Variant value = res->get(type.fields[fi].name);
			Variant converted;
			if (!_convert(value, c.element, converted)) {
				Callable::CallError ce;
				Variant::construct(c.element, converted, nullptr, 0, ce);
			}
			c.append(converted, p_count);
		}
	}
}

void ECSWorld::_remove_row(uint32_t p_archetype, uint32_t p_row) {
	Archetype &a = archetypes[p_archetype];
	const uint32_t last = a.size() - 1;
	const int64_t removed = a.entities[p_row];
	if (p_row != last) {
		// The last row moves into the hole: point its entity at it.
		const int64_t moved = a.entities[last];
		a.entities[p_row] = moved;
		a.transforms[p_row] = a.transforms[last];
		slots[uint32_t(uint64_t(moved) & 0xFFFFFFFF)].row = p_row;
	}
	a.entities.resize(last);
	a.transforms.resize(last);
	for (Column &c : a.columns) {
		c.swap_remove(p_row);
	}
	const uint32_t index = uint32_t(uint64_t(removed) & 0xFFFFFFFF);
	slots[index].archetype = INVALID;
	slots[index].generation++;
	if (slots[index].generation == 0) {
		slots[index].generation = 1; // Keep handle 0 invalid after wrapping.
	}
	free_slots.push_back(index);
	alive_count--;
}

PackedInt64Array ECSWorld::spawn(uint32_t p_group, const Transform3D *p_transforms, uint32_t p_count) {
	PackedInt64Array handles;
	ERR_FAIL_UNSIGNED_INDEX_V(p_group, groups.size(), handles);
	ERR_FAIL_COND_V(!groups[p_group].used, handles);
	handles.resize(p_count);
	int64_t *w = handles.ptrw();
	for (uint32_t i = 0; i < p_count; i++) {
		w[i] = _alloc_entity();
	}
	if (ticking) {
		// Systems are iterating: the rows are added after they finish.
		PendingSpawn ps;
		ps.group = p_group;
		for (uint32_t i = 0; i < p_count; i++) {
			ps.entities.push_back(w[i]);
			ps.transforms.push_back(p_transforms[i]);
			slots[uint32_t(uint64_t(w[i]) & 0xFFFFFFFF)].archetype = PENDING;
		}
		pending_spawns.push_back(ps);
		return handles;
	}
	const uint32_t archetype = _archetype_for(p_group);
	const uint32_t base = archetypes[archetype].size();
	_append_rows(archetype, w, p_transforms, p_count);
	_call_spawned(archetype, base, p_count);
	return handles;
}

void ECSWorld::_call_spawned(uint32_t p_archetype, uint32_t p_offset, uint32_t p_count) {
	if (p_count == 0 || Engine::get_singleton()->is_editor_hint()) {
		return;
	}
	const uint32_t group = archetypes[p_archetype].group;
	for (uint32_t ti = 0; ti < archetypes[p_archetype].types.size(); ti++) {
		Ref<ECSComponent> c = groups[group].components[ti];
		if (c->has_spawned()) {
			const bool was_ticking = ticking;
			ticking = true; // Structural changes from the callback are queued.
			Ref<ECSBatch> batch = make_batch(p_archetype, archetypes[p_archetype].types[ti], p_offset, p_count);
			c->call_spawned(batch);
			batch->world = nullptr;
			ticking = was_ticking;
		}
	}
	if (!ticking) {
		_flush_commands();
	}
}

void ECSWorld::despawn(int64_t p_entity) {
	if (ticking) {
		queue_despawn(p_entity);
		return;
	}
	const uint32_t index = uint32_t(uint64_t(p_entity) & 0xFFFFFFFF);
	ERR_FAIL_COND_MSG(!is_alive(p_entity), "ECS: despawn of an entity that is not alive.");
	ERR_FAIL_COND_MSG(slots[index].archetype == PENDING, "ECS: despawn of an entity whose spawn is still queued.");
	_remove_row(slots[index].archetype, slots[index].row);
}

void ECSWorld::queue_despawn(int64_t p_entity) {
	pending_despawns.push_back(p_entity);
}

void ECSWorld::despawn_group(uint32_t p_group) {
	ERR_FAIL_UNSIGNED_INDEX(p_group, groups.size());
	for (uint32_t a : groups[p_group].archetypes) {
		if (ticking) {
			for (int64_t e : archetypes[a].entities) {
				queue_despawn(e);
			}
			continue;
		}
		// Free from the end: no row moves.
		while (archetypes[a].size()) {
			_remove_row(a, archetypes[a].size() - 1);
		}
	}
}

void ECSWorld::_flush_commands() {
	// Spawns may queue more commands from _spawned(); loop until settled.
	while (pending_despawns.size() || pending_spawns.size()) {
		LocalVector<int64_t> despawns = std::move(pending_despawns);
		pending_despawns.clear();
		for (int64_t e : despawns) {
			const Slot *slot = _get_slot(e);
			if (slot && slot->archetype != PENDING) {
				_remove_row(slot->archetype, slot->row);
			} else if (slot) {
				// Despawn of an entity spawned in the same frame: drop it
				// from its queued spawn.
				for (PendingSpawn &ps : pending_spawns) {
					for (uint32_t i = 0; i < ps.entities.size(); i++) {
						if (ps.entities[i] == e) {
							ps.entities.remove_at(i);
							ps.transforms.remove_at(i);
							const uint32_t index = uint32_t(uint64_t(e) & 0xFFFFFFFF);
							slots[index].archetype = INVALID;
							slots[index].generation++;
							free_slots.push_back(index);
							alive_count--;
							break;
						}
					}
				}
			}
		}
		LocalVector<PendingSpawn> spawns = std::move(pending_spawns);
		pending_spawns.clear();
		for (PendingSpawn &ps : spawns) {
			if (ps.group == INVALID || ps.entities.is_empty()) {
				continue;
			}
			const uint32_t archetype = _archetype_for(ps.group);
			const uint32_t base = archetypes[archetype].size();
			_append_rows(archetype, ps.entities.ptr(), ps.transforms.ptr(), ps.entities.size());
			ticking = true;
			_call_spawned(archetype, base, ps.entities.size());
			ticking = false;
		}
	}
}

// Frame.

void ECSWorld::tick(double p_delta, bool p_run_systems) {
	ERR_FAIL_COND_MSG(ticking, "ECS: tick() called from inside a tick.");
	tick_count++;
	for (uint32_t g = 0; g < groups.size(); g++) {
		if (groups[g].used && groups[g].pre_tick.is_valid()) {
			groups[g].pre_tick.call();
		}
	}
	if (p_run_systems) {
		ticking = true;
		// Systems run type by type (registration order), each over every
		// archetype that has the type.
		for (uint32_t t = 0; t < types.size(); t++) {
			for (uint32_t ai = 0; ai < archetypes.size(); ai++) {
				Archetype &a = archetypes[ai];
				if (a.group == INVALID || a.size() == 0) {
					continue;
				}
				int ti = -1;
				for (uint32_t i = 0; i < a.types.size(); i++) {
					if (a.types[i] == t) {
						ti = i;
						break;
					}
				}
				if (ti < 0) {
					continue;
				}
				Group &g = groups[a.group];
				Node *owner = ObjectDB::get_instance<Node>(g.owner);
				if (owner && !owner->can_process()) {
					continue; // Paused with its owner.
				}
				Ref<ECSComponent> c = g.components[ti];
				if (c->has_update()) {
					Ref<ECSBatch> batch = make_batch(ai, t, 0, a.size());
					c->call_update(batch, p_delta);
					batch->world = nullptr;
				}
			}
		}
		ticking = false;
	}
	_flush_commands();
	for (uint32_t g = 0; g < groups.size(); g++) {
		if (groups[g].used && groups[g].post_tick.is_valid()) {
			groups[g].post_tick.call();
		}
	}
}

void ECSWorld::_on_process_frame() {
	SceneTree *tree = SceneTree::get_singleton();
	const double delta = tree ? tree->get_process_time() : 0.0;
	tick(delta, !Engine::get_singleton()->is_editor_hint());
}

Ref<ECSWorld> ECSWorld::get_for_tree(SceneTree *p_tree, bool p_create) {
	ERR_FAIL_NULL_V(p_tree, Ref<ECSWorld>());
	if (p_tree->has_meta(_world_meta_name())) {
		return p_tree->get_meta(_world_meta_name());
	}
	if (!p_create) {
		return Ref<ECSWorld>();
	}
	Ref<ECSWorld> world;
	world.instantiate();
	p_tree->set_meta(_world_meta_name(), world);
	p_tree->connect(SNAME("process_frame"), callable_mp(world.ptr(), &ECSWorld::_on_process_frame));
	return world;
}

// Field access.

int ECSWorld::_resolve_column(const Archetype &p_archetype, const StringName &p_field) const {
	const int *c = p_archetype.column_names.getptr(p_field);
	ERR_FAIL_NULL_V_MSG(c, -1, vformat("ECS: the entity has no field \"%s\".", p_field));
	ERR_FAIL_COND_V_MSG(*c < 0, -1, vformat("ECS: more than one component has a field \"%s\"; write it as \"Component.%s\".", p_field, p_field));
	return *c;
}

int ECSWorld::resolve_column(uint32_t p_archetype, uint32_t p_component, const StringName &p_field) const {
	const Archetype &a = archetypes[p_archetype];
	// A batch's own component wins for unqualified names.
	const String field = p_field;
	if (!field.contains_char('.')) {
		for (uint32_t ti = 0; ti < a.types.size(); ti++) {
			if (a.types[ti] != p_component) {
				continue;
			}
			const ComponentType &type = types[p_component];
			for (uint32_t fi = 0; fi < type.fields.size(); fi++) {
				if (type.fields[fi].name == p_field) {
					return a.first_column[ti] + fi;
				}
			}
		}
	}
	return _resolve_column(a, p_field);
}

Variant ECSWorld::get_value(int64_t p_entity, const StringName &p_field) const {
	const Slot *slot = _get_slot(p_entity);
	ERR_FAIL_NULL_V_MSG(slot, Variant(), "ECS: the entity is not alive.");
	ERR_FAIL_COND_V_MSG(slot->archetype == PENDING, Variant(), "ECS: the entity's spawn is still queued (spawned during this frame's systems).");
	const Archetype &a = archetypes[slot->archetype];
	const int c = _resolve_column(a, p_field);
	ERR_FAIL_COND_V(c < 0, Variant());
	return a.columns[c].get(slot->row);
}

void ECSWorld::set_value(int64_t p_entity, const StringName &p_field, const Variant &p_value) {
	const Slot *slot = _get_slot(p_entity);
	ERR_FAIL_NULL_MSG(slot, "ECS: the entity is not alive.");
	ERR_FAIL_COND_MSG(slot->archetype == PENDING, "ECS: the entity's spawn is still queued (spawned during this frame's systems).");
	Archetype &a = archetypes[slot->archetype];
	const int c = _resolve_column(a, p_field);
	ERR_FAIL_COND(c < 0);
	ERR_FAIL_COND_MSG(!a.columns[c].set(slot->row, p_value), vformat("ECS: can't store a %s in field \"%s\".", Variant::get_type_name(p_value.get_type()), p_field));
}

Transform3D ECSWorld::get_entity_transform(int64_t p_entity) const {
	const Slot *slot = _get_slot(p_entity);
	ERR_FAIL_NULL_V_MSG(slot, Transform3D(), "ECS: the entity is not alive.");
	ERR_FAIL_COND_V(slot->archetype == PENDING, Transform3D());
	return archetypes[slot->archetype].transforms[slot->row];
}

void ECSWorld::set_entity_transform(int64_t p_entity, const Transform3D &p_transform) {
	const Slot *slot = _get_slot(p_entity);
	ERR_FAIL_NULL_MSG(slot, "ECS: the entity is not alive.");
	ERR_FAIL_COND(slot->archetype == PENDING);
	archetypes[slot->archetype].transforms[slot->row] = p_transform;
}

PackedStringArray ECSWorld::get_entity_fields(int64_t p_entity) const {
	PackedStringArray ret;
	const Slot *slot = _get_slot(p_entity);
	ERR_FAIL_NULL_V_MSG(slot, ret, "ECS: the entity is not alive.");
	ERR_FAIL_COND_V(slot->archetype == PENDING, ret);
	const Archetype &a = archetypes[slot->archetype];
	for (uint32_t t : a.types) {
		for (const ECSComponent::Field &f : types[t].fields) {
			ret.push_back(types[t].name + "." + String(f.name));
		}
	}
	return ret;
}

Dictionary ECSWorld::get_entity_data(int64_t p_entity) const {
	Dictionary ret;
	const Slot *slot = _get_slot(p_entity);
	ERR_FAIL_NULL_V_MSG(slot, ret, "ECS: the entity is not alive.");
	ERR_FAIL_COND_V(slot->archetype == PENDING, ret);
	const Archetype &a = archetypes[slot->archetype];
	ret["transform"] = a.transforms[slot->row];
	for (uint32_t ti = 0; ti < a.types.size(); ti++) {
		const ComponentType &type = types[a.types[ti]];
		for (uint32_t fi = 0; fi < type.fields.size(); fi++) {
			ret[type.name + "." + String(type.fields[fi].name)] = a.columns[a.first_column[ti] + fi].get(slot->row);
		}
	}
	return ret;
}

Ref<ECSBatch> ECSWorld::make_batch(uint32_t p_archetype, uint32_t p_component, uint32_t p_offset, uint32_t p_count) {
	Ref<ECSBatch> batch;
	batch.instantiate();
	batch->world = this;
	batch->archetype = p_archetype;
	batch->component = p_component;
	batch->offset = p_offset;
	batch->count = p_count;
	return batch;
}

void ECSWorld::_bind_methods() {
	ClassDB::bind_method(D_METHOD("is_alive", "entity"), &ECSWorld::is_alive);
	ClassDB::bind_method(D_METHOD("despawn", "entity"), &ECSWorld::despawn);
	ClassDB::bind_method(D_METHOD("get_entity_count"), &ECSWorld::get_entity_count);
	ClassDB::bind_method(D_METHOD("get_value", "entity", "field"), &ECSWorld::get_value);
	ClassDB::bind_method(D_METHOD("set_value", "entity", "field", "value"), &ECSWorld::set_value);
	ClassDB::bind_method(D_METHOD("get_entity_transform", "entity"), &ECSWorld::get_entity_transform);
	ClassDB::bind_method(D_METHOD("set_entity_transform", "entity", "transform"), &ECSWorld::set_entity_transform);
	ClassDB::bind_method(D_METHOD("get_entity_fields", "entity"), &ECSWorld::get_entity_fields);
	ClassDB::bind_method(D_METHOD("get_entity_data", "entity"), &ECSWorld::get_entity_data);
	ClassDB::bind_method(D_METHOD("get_archetype_count"), &ECSWorld::get_archetype_count);
	ClassDB::bind_method(D_METHOD("get_tick_count"), &ECSWorld::get_tick_count);
}
