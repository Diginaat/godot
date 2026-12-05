/**************************************************************************/
/*  ecs_population_3d.cpp                                                 */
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

#include "ecs_population_3d.h"

#include "core/config/engine.h"
#include "core/math/random_pcg.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "scene/3d/camera_3d.h"
#include "scene/3d/mesh_instance_3d.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"
#include "scene/resources/3d/primitive_meshes.h"
#include "scene/resources/3d/world_3d.h"
#include "servers/rendering/rendering_server.h"

// Bake.

void ECSPopulation3D::_free_parts() {
	RenderingServer *rs = RenderingServer::get_singleton();
	for (Part &p : parts) {
		if (p.instance.is_valid()) {
			rs->free_rid(p.instance);
		}
		if (p.multimesh.is_valid()) {
			rs->free_rid(p.multimesh);
		}
	}
	parts.clear();
}

void ECSPopulation3D::_bake_prototype() {
	_free_parts();
	unbaked_nodes.clear();
	scene_has_meshes = true;

	if (scene.is_valid()) {
		// Instantiate once to read the layout; no node per entity.
		Node *root = scene->instantiate(PackedScene::GEN_EDIT_STATE_DISABLED);
		ERR_FAIL_NULL_MSG(root, "ECSPopulation3D: the scene could not be instantiated.");
		LocalVector<Node *> stack;
		stack.push_back(root);
		while (stack.size()) {
			Node *n = stack[stack.size() - 1];
			stack.resize(stack.size() - 1);
			for (int i = n->get_child_count() - 1; i >= 0; i--) {
				stack.push_back(n->get_child(i));
			}
			MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(n);
			const bool plain_node = n->get_class_name() == SNAME("Node3D") || n->get_class_name() == SNAME("Node");
			if (mi && mi->get_mesh().is_valid()) {
				Part p;
				p.mesh = mi->get_mesh();
				p.material_override = mi->get_material_override();
				if (p.material_override.is_null() && mi->get_surface_override_material_count() > 0) {
					// One MultiMesh draws the mesh's own materials; a single
					// overridden surface is taken as the whole override.
					p.material_override = mi->get_surface_override_material(0);
				}
				// Transform relative to the scene root.
				Transform3D xform;
				for (Node *walk = n; walk && walk != root; walk = walk->get_parent()) {
					if (Node3D *n3d = Object::cast_to<Node3D>(walk)) {
						xform = n3d->get_transform() * xform;
					}
				}
				p.local = xform;
				p.aabb = xform.xform(p.mesh->get_aabb());
				parts.push_back(p);
			} else if (n != root && !plain_node && !mi) {
				unbaked_nodes.push_back(vformat("%s (%s)", String(root->get_path_to(n)), n->get_class()));
			}
			if (n->get_script_instance() && n != root) {
				unbaked_nodes.push_back(vformat("%s (script)", String(root->get_path_to(n))));
			}
		}
		if (root->get_script_instance()) {
			unbaked_nodes.push_back(vformat("%s (script on the root)", root->get_name()));
		}
		memdelete(root);
		scene_has_meshes = !parts.is_empty();
	}

	if (scene.is_null()) {
		// Defaults draw something: a box per entity.
		if (default_mesh.is_null()) {
			Ref<BoxMesh> box;
			box.instantiate();
			box->set_size(Vector3(1, 1, 2));
			default_mesh = box;
		}
		Part p;
		p.mesh = default_mesh;
		p.aabb = default_mesh->get_aabb();
		parts.push_back(p);
	}

	RenderingServer *rs = RenderingServer::get_singleton();
	for (Part &p : parts) {
		p.multimesh = rs->multimesh_create();
		rs->multimesh_set_mesh(p.multimesh, p.mesh->get_rid());
		p.instance = rs->instance_create();
		rs->instance_set_base(p.instance, p.multimesh);
		if (p.material_override.is_valid()) {
			rs->instance_geometry_set_material_override(p.instance, p.material_override->get_rid());
		}
		rs->instance_geometry_set_cast_shadows_setting(p.instance, cast_shadows ? RSE::SHADOW_CASTING_SETTING_ON : RSE::SHADOW_CASTING_SETTING_OFF);
	}
	_update_scenario();
	_update_visibility();
}

void ECSPopulation3D::_update_scenario() {
	RenderingServer *rs = RenderingServer::get_singleton();
	const RID scenario = is_inside_tree() && get_world_3d().is_valid() ? get_world_3d()->get_scenario() : RID();
	for (Part &p : parts) {
		rs->instance_set_scenario(p.instance, scenario);
	}
}

void ECSPopulation3D::_update_visibility() {
	RenderingServer *rs = RenderingServer::get_singleton();
	const bool visible = is_inside_tree() && is_visible_in_tree();
	for (Part &p : parts) {
		rs->instance_set_visible(p.instance, visible);
	}
}

// Spawning.

Vector<Ref<ECSComponent>> ECSPopulation3D::_get_components() const {
	Vector<Ref<ECSComponent>> ret;
	for (int i = 0; i < behaviors.size(); i++) {
		Ref<ECSComponent> c = behaviors[i];
		if (c.is_valid()) {
			ret.push_back(c);
		}
	}
	return ret;
}

void ECSPopulation3D::_make_spawn_transforms(uint32_t p_count, uint32_t p_seed_offset, LocalVector<Transform3D> &r_transforms) const {
	RandomPCG rng(uint64_t(seed) * 2654435761ULL + p_seed_offset + 1);
	const Transform3D base = get_global_transform();
	r_transforms.resize(p_count);
	for (uint32_t i = 0; i < p_count; i++) {
		Transform3D local;
		local.origin = Vector3(
				(rng.randf() * 2.0f - 1.0f) * spawn_extents.x,
				(rng.randf() * 2.0f - 1.0f) * spawn_extents.y,
				(rng.randf() * 2.0f - 1.0f) * spawn_extents.z);
		if (random_rotation) {
			local.basis = Basis(Vector3(0, 1, 0), rng.randf() * Math::TAU);
		}
		r_transforms[i] = base * local;
	}
}

void ECSPopulation3D::_queue_rebuild() {
	if (!is_inside_tree() || rebuild_queued) {
		return;
	}
	rebuild_queued = true;
	callable_mp(this, &ECSPopulation3D::_rebuild).call_deferred();
}

void ECSPopulation3D::_clear() {
	if (world.is_valid() && group != ECSWorld::INVALID) {
		world->free_group(group);
	}
	group = ECSWorld::INVALID;
	_free_parts();
}

void ECSPopulation3D::_rebuild() {
	rebuild_queued = false;
	if (!is_inside_tree()) {
		return;
	}
	_clear();
	world = ECSWorld::get_for_tree(get_tree());
	_bake_prototype();
	group = world->create_group(get_instance_id(), _get_components());
	world->set_group_callbacks(group, Callable(), callable_mp(this, &ECSPopulation3D::_post_tick));
	if (count > 0) {
		LocalVector<Transform3D> xforms;
		_make_spawn_transforms(count, 0, xforms);
		world->spawn(group, xforms.ptr(), xforms.size());
	}
	_post_tick(); // Draw now, not one frame later.
	update_configuration_warnings();
}

void ECSPopulation3D::_post_tick() {
	if (group == ECSWorld::INVALID || world.is_null()) {
		return;
	}
	const ECSWorld::Group *g = world->get_group(group);
	ERR_FAIL_NULL(g);
	uint32_t total = 0;
	for (uint32_t a : g->archetypes) {
		total += world->get_archetype(a)->size();
	}
	RenderingServer *rs = RenderingServer::get_singleton();
	for (Part &p : parts) {
		if (total > p.capacity) {
			// Grow by half again so steady spawning reallocates rarely.
			p.capacity = MAX(total, p.capacity + p.capacity / 2);
			rs->multimesh_allocate_data(p.multimesh, p.capacity, RSE::MULTIMESH_TRANSFORM_3D);
		}
		if (p.capacity == 0) {
			continue;
		}
		buffer.resize(p.capacity * 12);
		float *w = buffer.ptrw();
		AABB bounds;
		bool first = true;
		uint32_t row = 0;
		const bool identity = p.local == Transform3D();
		for (uint32_t a : g->archetypes) {
			const ECSWorld::Archetype *arch = world->get_archetype(a);
			for (const Transform3D &entity_xform : arch->transforms) {
				const Transform3D t = identity ? entity_xform : entity_xform * p.local;
				float *d = w + row * 12;
				d[0] = t.basis.rows[0][0];
				d[1] = t.basis.rows[0][1];
				d[2] = t.basis.rows[0][2];
				d[3] = t.origin.x;
				d[4] = t.basis.rows[1][0];
				d[5] = t.basis.rows[1][1];
				d[6] = t.basis.rows[1][2];
				d[7] = t.origin.y;
				d[8] = t.basis.rows[2][0];
				d[9] = t.basis.rows[2][1];
				d[10] = t.basis.rows[2][2];
				d[11] = t.origin.z;
				// Bounds from entity origins, padded by the part's extent below.
				if (first) {
					bounds = AABB(entity_xform.origin, Vector3());
					first = false;
				} else {
					bounds.expand_to(entity_xform.origin);
				}
				row++;
			}
		}
		// Unused capacity: zero scale, never drawn (visible instances cut it).
		memset(w + row * 12, 0, sizeof(float) * 12 * (p.capacity - row));
		rs->multimesh_set_buffer(p.multimesh, buffer);
		rs->multimesh_set_visible_instances(p.multimesh, row);
		// The MultiMesh would otherwise compute its AABB from every instance
		// on the CPU each frame; pad the origins' box by the part's reach.
		const real_t reach = p.aabb.get_position().length() + p.aabb.get_size().length();
		rs->multimesh_set_custom_aabb(p.multimesh, first ? AABB() : bounds.grow(reach));
	}
}

// Script API.

int ECSPopulation3D::get_entity_count() const {
	return world.is_valid() && group != ECSWorld::INVALID ? int(world->get_group_entity_count(group)) : 0;
}

PackedInt64Array ECSPopulation3D::get_entities() const {
	PackedInt64Array ret;
	if (world.is_null() || group == ECSWorld::INVALID) {
		return ret;
	}
	for (uint32_t a : world->get_group(group)->archetypes) {
		const ECSWorld::Archetype *arch = world->get_archetype(a);
		const int base = ret.size();
		ret.resize(base + arch->size());
		memcpy(ret.ptrw() + base, arch->entities.ptr(), sizeof(int64_t) * arch->size());
	}
	return ret;
}

PackedInt64Array ECSPopulation3D::spawn(int p_count) {
	ERR_FAIL_COND_V_MSG(group == ECSWorld::INVALID, PackedInt64Array(), "ECSPopulation3D: spawn() needs the node in the tree.");
	ERR_FAIL_COND_V(p_count < 0, PackedInt64Array());
	LocalVector<Transform3D> xforms;
	_make_spawn_transforms(p_count, uint32_t(world->get_tick_count() * 7919 + world->get_entity_count()), xforms);
	return world->spawn(group, xforms.ptr(), xforms.size());
}

int64_t ECSPopulation3D::spawn_at(const Transform3D &p_transform) {
	ERR_FAIL_COND_V_MSG(group == ECSWorld::INVALID, 0, "ECSPopulation3D: spawn_at() needs the node in the tree.");
	PackedInt64Array h = world->spawn(group, &p_transform, 1);
	return h.size() ? h[0] : 0;
}

void ECSPopulation3D::despawn(int64_t p_entity) {
	ERR_FAIL_COND(world.is_null());
	world->despawn(p_entity);
}

void ECSPopulation3D::respawn() {
	if (is_inside_tree()) {
		_rebuild();
	}
}

void ECSPopulation3D::set_all(const StringName &p_field, const Variant &p_value) {
	ERR_FAIL_COND(world.is_null() || group == ECSWorld::INVALID);
	for (uint32_t a : world->get_group(group)->archetypes) {
		ECSWorld::Archetype *arch = world->get_archetype_mut(a);
		const int *c = arch->column_names.getptr(p_field);
		ERR_FAIL_NULL_MSG(c, vformat("ECSPopulation3D: no field \"%s\".", p_field));
		ERR_FAIL_COND_MSG(*c < 0, vformat("ECSPopulation3D: more than one component has a field \"%s\"; write it as \"Component.%s\".", p_field, p_field));
		ECSWorld::Column &col = arch->columns[*c];
		for (uint32_t row = 0; row < arch->size(); row++) {
			ERR_FAIL_COND_MSG(!col.set(row, p_value), vformat("ECSPopulation3D: can't store a %s in field \"%s\".", Variant::get_type_name(p_value.get_type()), p_field));
		}
	}
}

AABB ECSPopulation3D::get_spawn_aabb() const {
	const Transform3D base = is_inside_tree() ? get_global_transform() : get_transform();
	return base.xform(AABB(-spawn_extents, spawn_extents * 2.0));
}

// Properties.

void ECSPopulation3D::set_scene(const Ref<PackedScene> &p_scene) {
	scene = p_scene;
	_queue_rebuild();
	update_configuration_warnings();
}

void ECSPopulation3D::set_count(int p_count) {
	count = MAX(p_count, 0);
	_queue_rebuild();
}

void ECSPopulation3D::set_spawn_extents(const Vector3 &p_extents) {
	spawn_extents = p_extents.abs();
	_queue_rebuild();
}

void ECSPopulation3D::set_random_rotation(bool p_enabled) {
	random_rotation = p_enabled;
	_queue_rebuild();
}

void ECSPopulation3D::set_seed(int p_seed) {
	seed = p_seed;
	_queue_rebuild();
}

void ECSPopulation3D::set_behaviors(const TypedArray<ECSComponent> &p_behaviors) {
	behaviors = p_behaviors;
	_queue_rebuild();
	update_configuration_warnings();
}

void ECSPopulation3D::set_cast_shadows(bool p_enabled) {
	cast_shadows = p_enabled;
	for (Part &p : parts) {
		RenderingServer::get_singleton()->instance_geometry_set_cast_shadows_setting(p.instance, cast_shadows ? RSE::SHADOW_CASTING_SETTING_ON : RSE::SHADOW_CASTING_SETTING_OFF);
	}
}

PackedStringArray ECSPopulation3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (scene.is_null()) {
		warnings.push_back(RTR("No Scene is set, so every entity is drawn as a box. Drag a scene with MeshInstance3D nodes (a car, a tree, a crate) into the Scene property."));
	} else if (!scene_has_meshes) {
		warnings.push_back(RTR("The scene has no MeshInstance3D with a mesh, so the population draws nothing. Use a scene whose look comes from MeshInstance3D nodes."));
	}
	if (!unbaked_nodes.is_empty()) {
		warnings.push_back(vformat(RTR("Only MeshInstance3D nodes of the scene are baked into the population. These are not, and entities won't have them:\n%s\nFor an instance that needs them, add the scene as an ordinary node under an ECSEntity3D instead."), String("\n").join(unbaked_nodes)));
	}
	bool any_system = false;
	for (int i = 0; i < behaviors.size(); i++) {
		Ref<ECSComponent> c = behaviors[i];
		if (c.is_null()) {
			warnings.push_back(RTR("A Behaviors entry is empty. Pick a behavior for it (for example \"New <YourBehavior>\") or remove the entry."));
		} else if (c->get_script().get_type() == Variant::NIL && c->get_class_name() == SNAME("ECSComponent")) {
			warnings.push_back(RTR("A Behaviors entry is a plain ECSComponent, which has no fields and does nothing. Pick a behavior script that extends ECSComponent instead."));
		} else {
			any_system = true;
		}
	}
	if (!any_system && behaviors.is_empty()) {
		warnings.push_back(RTR("No Behaviors are set, so the entities stand still. Add one (for example a movement behavior) to make them move."));
	}
#ifdef TOOLS_ENABLED
	if (is_inside_tree() && Engine::get_singleton()->is_editor_hint()) {
		Node *edited = get_tree()->get_edited_scene_root();
		if (edited && edited->find_children("*", "Camera3D", true, false).is_empty() && !Object::cast_to<Camera3D>(edited)) {
			warnings.push_back(RTR("The scene has no Camera3D, so nothing will be visible when you press Play. Add a Camera3D (and a DirectionalLight3D) to the scene and point it at the population."));
		}
	}
#endif
	return warnings;
}

void ECSPopulation3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			if (Engine::get_singleton()->is_editor_hint()) {
				set_notify_transform(true); // Respawn the preview when moved.
			}
			_rebuild();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			_clear();
			world.unref();
		} break;
		case NOTIFICATION_ENTER_WORLD: {
			_update_scenario();
		} break;
		case NOTIFICATION_EXIT_WORLD: {
			for (Part &p : parts) {
				RenderingServer::get_singleton()->instance_set_scenario(p.instance, RID());
			}
		} break;
		case NOTIFICATION_VISIBILITY_CHANGED: {
			_update_visibility();
		} break;
		case NOTIFICATION_TRANSFORM_CHANGED: {
			if (Engine::get_singleton()->is_editor_hint()) {
				_queue_rebuild();
			}
		} break;
	}
}

void ECSPopulation3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_scene", "scene"), &ECSPopulation3D::set_scene);
	ClassDB::bind_method(D_METHOD("get_scene"), &ECSPopulation3D::get_scene);
	ClassDB::bind_method(D_METHOD("set_count", "count"), &ECSPopulation3D::set_count);
	ClassDB::bind_method(D_METHOD("get_count"), &ECSPopulation3D::get_count);
	ClassDB::bind_method(D_METHOD("set_spawn_extents", "extents"), &ECSPopulation3D::set_spawn_extents);
	ClassDB::bind_method(D_METHOD("get_spawn_extents"), &ECSPopulation3D::get_spawn_extents);
	ClassDB::bind_method(D_METHOD("set_random_rotation", "enabled"), &ECSPopulation3D::set_random_rotation);
	ClassDB::bind_method(D_METHOD("get_random_rotation"), &ECSPopulation3D::get_random_rotation);
	ClassDB::bind_method(D_METHOD("set_seed", "seed"), &ECSPopulation3D::set_seed);
	ClassDB::bind_method(D_METHOD("get_seed"), &ECSPopulation3D::get_seed);
	ClassDB::bind_method(D_METHOD("set_behaviors", "behaviors"), &ECSPopulation3D::set_behaviors);
	ClassDB::bind_method(D_METHOD("get_behaviors"), &ECSPopulation3D::get_behaviors);
	ClassDB::bind_method(D_METHOD("set_cast_shadows", "enabled"), &ECSPopulation3D::set_cast_shadows);
	ClassDB::bind_method(D_METHOD("get_cast_shadows"), &ECSPopulation3D::get_cast_shadows);

	ClassDB::bind_method(D_METHOD("get_world"), &ECSPopulation3D::get_world);
	ClassDB::bind_method(D_METHOD("get_entity_count"), &ECSPopulation3D::get_entity_count);
	ClassDB::bind_method(D_METHOD("get_entities"), &ECSPopulation3D::get_entities);
	ClassDB::bind_method(D_METHOD("spawn", "count"), &ECSPopulation3D::spawn);
	ClassDB::bind_method(D_METHOD("spawn_at", "transform"), &ECSPopulation3D::spawn_at);
	ClassDB::bind_method(D_METHOD("despawn", "entity"), &ECSPopulation3D::despawn);
	ClassDB::bind_method(D_METHOD("respawn"), &ECSPopulation3D::respawn);
	ClassDB::bind_method(D_METHOD("set_all", "field", "value"), &ECSPopulation3D::set_all);
	ClassDB::bind_method(D_METHOD("get_spawn_aabb"), &ECSPopulation3D::get_spawn_aabb);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "scene", PROPERTY_HINT_RESOURCE_TYPE, "PackedScene"), "set_scene", "get_scene");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "count", PROPERTY_HINT_RANGE, "0,100000,1,or_greater"), "set_count", "get_count");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "behaviors", PROPERTY_HINT_ARRAY_TYPE, MAKE_RESOURCE_TYPE_HINT("ECSComponent")), "set_behaviors", "get_behaviors");
	ADD_GROUP("Spawn", "");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "spawn_extents", PROPERTY_HINT_NONE, "suffix:m"), "set_spawn_extents", "get_spawn_extents");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "random_rotation"), "set_random_rotation", "get_random_rotation");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "seed"), "set_seed", "get_seed");
	ADD_GROUP("Rendering", "");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "cast_shadows"), "set_cast_shadows", "get_cast_shadows");
	ADD_GROUP("", "");
	// Live count, for the Inspector and the Remote scene tree (not saved).
	ADD_PROPERTY(PropertyInfo(Variant::INT, "entity_count", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_EDITOR | PROPERTY_USAGE_READ_ONLY), "", "get_entity_count");
}

ECSPopulation3D::ECSPopulation3D() {
}

ECSPopulation3D::~ECSPopulation3D() {
	_free_parts();
}
