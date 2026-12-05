/**************************************************************************/
/*  ecs_population_3d.h                                                   */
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

#include "ecs_world.h"

#include "scene/3d/node_3d.h"
#include "scene/resources/mesh.h"
#include "scene/resources/packed_scene.h"

// Spawns a population of entities that look like a scene, without a node
// per entity. The scene is baked once: its MeshInstance3D nodes become
// mesh parts, each drawn with one MultiMesh for the whole population.
// Other nodes of the scene (scripts, bodies, lights) are not baked; the
// configuration warning names them. The listed behaviors (ECSComponent
// resources) are the entities' components and, through their _update(),
// the systems that move them.
//
// Entities live in global space: moving the population node later does
// not move them (in the editor it respawns the preview). The editor
// shows the spawned layout without running systems.
class ECSPopulation3D : public Node3D {
	GDCLASS(ECSPopulation3D, Node3D);

	struct Part {
		Ref<Mesh> mesh;
		Transform3D local; // Relative to the scene root.
		Ref<Material> material_override;
		AABB aabb; // Mesh AABB in the scene root's space.
		RID multimesh;
		RID instance;
		uint32_t capacity = 0;
	};

	Ref<PackedScene> scene;
	int count = 500;
	Vector3 spawn_extents = Vector3(40, 0, 40);
	bool random_rotation = true;
	int seed = 0;
	TypedArray<ECSComponent> behaviors;
	bool cast_shadows = true;

	Ref<ECSWorld> world;
	uint32_t group = ECSWorld::INVALID;
	LocalVector<Part> parts;
	Ref<Mesh> default_mesh;
	PackedStringArray unbaked_nodes; // "path (Class)" of nodes the bake skipped.
	bool scene_has_meshes = true;
	bool rebuild_queued = false;
	Vector<float> buffer; // Scratch for one part's MultiMesh buffer.

	void _bake_prototype();
	void _free_parts();
	void _queue_rebuild();
	void _rebuild();
	void _clear();
	void _post_tick();
	void _update_visibility();
	void _update_scenario();
	Vector<Ref<ECSComponent>> _get_components() const;
	void _make_spawn_transforms(uint32_t p_count, uint32_t p_seed_offset, LocalVector<Transform3D> &r_transforms) const;

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	void set_scene(const Ref<PackedScene> &p_scene);
	Ref<PackedScene> get_scene() const { return scene; }
	void set_count(int p_count);
	int get_count() const { return count; }
	void set_spawn_extents(const Vector3 &p_extents);
	Vector3 get_spawn_extents() const { return spawn_extents; }
	void set_random_rotation(bool p_enabled);
	bool get_random_rotation() const { return random_rotation; }
	void set_seed(int p_seed);
	int get_seed() const { return seed; }
	void set_behaviors(const TypedArray<ECSComponent> &p_behaviors);
	TypedArray<ECSComponent> get_behaviors() const { return behaviors; }
	void set_cast_shadows(bool p_enabled);
	bool get_cast_shadows() const { return cast_shadows; }

	Ref<ECSWorld> get_world() const { return world; }
	uint32_t get_group() const { return group; }
	int get_entity_count() const;
	PackedInt64Array get_entities() const;
	PackedInt64Array spawn(int p_count);
	int64_t spawn_at(const Transform3D &p_transform);
	void despawn(int64_t p_entity);
	void respawn();
	void set_all(const StringName &p_field, const Variant &p_value);
	AABB get_spawn_aabb() const;

	PackedStringArray get_configuration_warnings() const override;

	ECSPopulation3D();
	~ECSPopulation3D();
};
