/**************************************************************************/
/*  ecs_batch.cpp                                                         */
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

#include "ecs_batch.h"

#include "ecs_world.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/object/object_id.h"
#include "scene/main/node.h"

bool ECSBatch::_check(int p_index) const {
	ERR_FAIL_NULL_V_MSG(world, false, "ECS: this batch is no longer valid (use a batch only during the call it was passed to).");
	ERR_FAIL_INDEX_V(p_index, int(count) == 0 ? 1 : int(count), false);
	return true;
}

int ECSBatch::_find_column(const StringName &p_field) const {
	return world->resolve_column(archetype, component, p_field);
}

int ECSBatch::get_size() const {
	return world ? int(count) : 0;
}

bool ECSBatch::has_field(const StringName &p_field) const {
	ERR_FAIL_NULL_V(world, false);
	const ECSWorld::Archetype *a = world->get_archetype(archetype);
	const int *c = a->column_names.getptr(p_field);
	return c && *c >= 0;
}

Variant ECSBatch::read(const StringName &p_field) const {
	if (!_check()) {
		return Variant();
	}
	const int c = _find_column(p_field);
	ERR_FAIL_COND_V(c < 0, Variant());
	return world->get_archetype(archetype)->columns[c].slice(offset, count);
}

void ECSBatch::write(const StringName &p_field, const Variant &p_values) {
	if (!_check()) {
		return;
	}
	const int c = _find_column(p_field);
	ERR_FAIL_COND(c < 0);
	world->get_archetype_mut(archetype)->columns[c].assign(offset, count, p_values);
}

PackedVector3Array ECSBatch::get_positions() const {
	PackedVector3Array ret;
	if (!_check()) {
		return ret;
	}
	const ECSWorld::Archetype *a = world->get_archetype(archetype);
	ret.resize(count);
	Vector3 *w = ret.ptrw();
	for (uint32_t i = 0; i < count; i++) {
		w[i] = a->transforms[offset + i].origin;
	}
	return ret;
}

void ECSBatch::set_positions(const PackedVector3Array &p_positions) {
	if (!_check()) {
		return;
	}
	ERR_FAIL_COND_MSG(uint32_t(p_positions.size()) != count, vformat("ECS: expected %d positions, got %d.", count, p_positions.size()));
	ECSWorld::Archetype *a = world->get_archetype_mut(archetype);
	const Vector3 *r = p_positions.ptr();
	for (uint32_t i = 0; i < count; i++) {
		a->transforms[offset + i].origin = r[i];
	}
}

Transform3D ECSBatch::get_transform(int p_index) const {
	if (!_check(p_index)) {
		return Transform3D();
	}
	return world->get_archetype(archetype)->transforms[offset + p_index];
}

void ECSBatch::set_transform(int p_index, const Transform3D &p_transform) {
	if (!_check(p_index)) {
		return;
	}
	world->get_archetype_mut(archetype)->transforms[offset + p_index] = p_transform;
}

int64_t ECSBatch::get_entity(int p_index) const {
	if (!_check(p_index)) {
		return 0;
	}
	return world->get_archetype(archetype)->entities[offset + p_index];
}

PackedInt64Array ECSBatch::get_entities() const {
	PackedInt64Array ret;
	if (!_check()) {
		return ret;
	}
	const ECSWorld::Archetype *a = world->get_archetype(archetype);
	ret.resize(count);
	memcpy(ret.ptrw(), a->entities.ptr() + offset, sizeof(int64_t) * count);
	return ret;
}

void ECSBatch::despawn(int p_index) {
	if (!_check(p_index)) {
		return;
	}
	world->queue_despawn(world->get_archetype(archetype)->entities[offset + p_index]);
}

Node *ECSBatch::get_population() const {
	ERR_FAIL_NULL_V(world, nullptr);
	const ECSWorld::Archetype *a = world->get_archetype(archetype);
	const ECSWorld::Group *g = world->get_group(a->group);
	return g ? ObjectDB::get_instance<Node>(g->owner) : nullptr;
}

void ECSBatch::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_size"), &ECSBatch::get_size);
	ClassDB::bind_method(D_METHOD("is_valid"), &ECSBatch::is_valid);
	ClassDB::bind_method(D_METHOD("read", "field"), &ECSBatch::read);
	ClassDB::bind_method(D_METHOD("write", "field", "values"), &ECSBatch::write);
	ClassDB::bind_method(D_METHOD("has_field", "field"), &ECSBatch::has_field);
	ClassDB::bind_method(D_METHOD("get_positions"), &ECSBatch::get_positions);
	ClassDB::bind_method(D_METHOD("set_positions", "positions"), &ECSBatch::set_positions);
	ClassDB::bind_method(D_METHOD("get_transform", "index"), &ECSBatch::get_transform);
	ClassDB::bind_method(D_METHOD("set_transform", "index", "transform"), &ECSBatch::set_transform);
	ClassDB::bind_method(D_METHOD("get_entity", "index"), &ECSBatch::get_entity);
	ClassDB::bind_method(D_METHOD("get_entities"), &ECSBatch::get_entities);
	ClassDB::bind_method(D_METHOD("despawn", "index"), &ECSBatch::despawn);
	ClassDB::bind_method(D_METHOD("get_population"), &ECSBatch::get_population);
}
