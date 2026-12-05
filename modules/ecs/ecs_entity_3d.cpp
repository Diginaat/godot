/**************************************************************************/
/*  ecs_entity_3d.cpp                                                     */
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

#include "ecs_entity_3d.h"

#include "ecs_population_3d.h"

#include "core/config/engine.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "scene/main/scene_tree.h"

ECSPopulation3D *ECSEntity3D::_find_population() const {
	if (!is_inside_tree()) {
		return nullptr;
	}
	if (!population_path.is_empty()) {
		return Object::cast_to<ECSPopulation3D>(get_node_or_null(population_path));
	}
	// Default: the nearest ECSPopulation3D above this node.
	for (Node *p = get_parent(); p; p = p->get_parent()) {
		if (ECSPopulation3D *pop = Object::cast_to<ECSPopulation3D>(p)) {
			return pop;
		}
	}
	return nullptr;
}

ECSPopulation3D *ECSEntity3D::get_population() const {
	return _find_population();
}

void ECSEntity3D::_bind_entity() {
	bind_queued = false;
	if (!is_inside_tree() || Engine::get_singleton()->is_editor_hint() || group != ECSWorld::INVALID) {
		return;
	}
	ECSPopulation3D *pop = _find_population();
	ERR_FAIL_NULL_MSG(pop, vformat("ECSEntity3D \"%s\": no population to bind to. Set Population Path, or put the node under an ECSPopulation3D.", get_name()));
	world = ECSWorld::get_for_tree(get_tree());
	// The population's components (the same resources): its systems run
	// for this entity too, with the population's defaults.
	Vector<Ref<ECSComponent>> components;
	const TypedArray<ECSComponent> behaviors = pop->get_behaviors();
	for (int i = 0; i < behaviors.size(); i++) {
		Ref<ECSComponent> c = behaviors[i];
		if (c.is_valid()) {
			components.push_back(c);
		}
	}
	group = world->create_group(get_instance_id(), components);
	world->set_group_callbacks(group, callable_mp(this, &ECSEntity3D::_pre_tick), callable_mp(this, &ECSEntity3D::_post_tick));
	const Transform3D xform = get_global_transform();
	PackedInt64Array h = world->spawn(group, &xform, 1);
	entity = h.size() ? h[0] : 0;
}

void ECSEntity3D::_unbind_entity() {
	if (world.is_valid() && group != ECSWorld::INVALID) {
		world->free_group(group);
	}
	group = ECSWorld::INVALID;
	entity = 0;
	world.unref();
}

bool ECSEntity3D::is_bound() const {
	return world.is_valid() && world->is_alive(entity);
}

void ECSEntity3D::_pre_tick() {
	if (transform_owner == TRANSFORM_OWNER_NODE && is_bound()) {
		world->set_entity_transform(entity, get_global_transform());
	}
}

void ECSEntity3D::_post_tick() {
	if (transform_owner == TRANSFORM_OWNER_ECS && is_bound()) {
		const Transform3D xform = world->get_entity_transform(entity);
		if (!xform.is_equal_approx(get_global_transform())) {
			set_global_transform(xform);
		}
	}
}

Variant ECSEntity3D::get_value(const StringName &p_field) const {
	ERR_FAIL_COND_V_MSG(!is_bound(), Variant(), vformat("ECSEntity3D \"%s\" has no entity (it gets one when it enters the tree at runtime).", get_name()));
	return world->get_value(entity, p_field);
}

void ECSEntity3D::set_value(const StringName &p_field, const Variant &p_value) {
	ERR_FAIL_COND_MSG(!is_bound(), vformat("ECSEntity3D \"%s\" has no entity (it gets one when it enters the tree at runtime).", get_name()));
	world->set_value(entity, p_field, p_value);
}

Dictionary ECSEntity3D::get_entity_data() const {
	if (!is_bound()) {
		return Dictionary();
	}
	Dictionary d = world->get_entity_data(entity);
	d["transform_owner"] = transform_owner == TRANSFORM_OWNER_ECS ? "ECS (systems move it; the node follows)" : "Node (the node moves it; the entity follows)";
	return d;
}

void ECSEntity3D::set_population_path(const NodePath &p_path) {
	population_path = p_path;
	if (is_bound()) {
		_unbind_entity();
		_bind_entity();
	}
	update_configuration_warnings();
}

void ECSEntity3D::set_transform_owner(TransformOwner p_owner) {
	transform_owner = p_owner;
}

PackedStringArray ECSEntity3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (is_inside_tree() && !_find_population()) {
		if (population_path.is_empty()) {
			warnings.push_back(RTR("This node is not under an ECSPopulation3D, so it has no simulation to join. Move it under one, or set Population Path."));
		} else {
			warnings.push_back(RTR("Population Path does not point to an ECSPopulation3D. Pick the population this node should join."));
		}
	}
	return warnings;
}

void ECSEntity3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			// Bound after the frame's tree changes, so a population entering
			// after this node (a later sibling) is found.
			if (!Engine::get_singleton()->is_editor_hint() && !bind_queued) {
				bind_queued = true;
				callable_mp(this, &ECSEntity3D::_bind_entity).call_deferred();
			}
		} break;
		case NOTIFICATION_EXIT_TREE: {
			_unbind_entity();
		} break;
		case NOTIFICATION_PARENTED:
		case NOTIFICATION_UNPARENTED: {
			update_configuration_warnings();
		} break;
	}
}

void ECSEntity3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_population_path", "path"), &ECSEntity3D::set_population_path);
	ClassDB::bind_method(D_METHOD("get_population_path"), &ECSEntity3D::get_population_path);
	ClassDB::bind_method(D_METHOD("set_transform_owner", "owner"), &ECSEntity3D::set_transform_owner);
	ClassDB::bind_method(D_METHOD("get_transform_owner"), &ECSEntity3D::get_transform_owner);
	ClassDB::bind_method(D_METHOD("get_population"), &ECSEntity3D::get_population);
	ClassDB::bind_method(D_METHOD("get_world"), &ECSEntity3D::get_world);
	ClassDB::bind_method(D_METHOD("get_entity"), &ECSEntity3D::get_entity);
	ClassDB::bind_method(D_METHOD("is_bound"), &ECSEntity3D::is_bound);
	ClassDB::bind_method(D_METHOD("get_value", "field"), &ECSEntity3D::get_value);
	ClassDB::bind_method(D_METHOD("set_value", "field", "value"), &ECSEntity3D::set_value);
	ClassDB::bind_method(D_METHOD("get_entity_data"), &ECSEntity3D::get_entity_data);

	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "population_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "ECSPopulation3D"), "set_population_path", "get_population_path");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "transform_owner", PROPERTY_HINT_ENUM, "ECS,Node"), "set_transform_owner", "get_transform_owner");
	// Live data, for the Remote scene tree's Inspector (not saved).
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "entity_data", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_EDITOR | PROPERTY_USAGE_READ_ONLY), "", "get_entity_data");

	BIND_ENUM_CONSTANT(TRANSFORM_OWNER_ECS);
	BIND_ENUM_CONSTANT(TRANSFORM_OWNER_NODE);
}
