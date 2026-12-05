/**************************************************************************/
/*  ecs_entity_3d.h                                                       */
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

class ECSPopulation3D;

// An ordinary node bound to one entity of a population's simulation. The
// node keeps its identity, children, scripts and signals; the entity gets
// the population's components, so the population's systems move it like
// the others. Scripts reach the entity's data with get_value() and
// set_value() (for example to stop one car while the rest drive on).
//
// Transform ownership is explicit: with TRANSFORM_OWNER_ECS (default) the
// systems move the entity and the node follows after each tick; with
// TRANSFORM_OWNER_NODE the node (a script, an animation, a physics body)
// moves itself and the entity follows before each tick.
//
// The entity exists while the node is in the tree, at runtime only. A node
// that leaves the tree loses its entity; entering again makes a new one
// with the population's default values.
class ECSEntity3D : public Node3D {
	GDCLASS(ECSEntity3D, Node3D);

public:
	enum TransformOwner {
		TRANSFORM_OWNER_ECS,
		TRANSFORM_OWNER_NODE,
	};

private:
	NodePath population_path;
	TransformOwner transform_owner = TRANSFORM_OWNER_ECS;

	Ref<ECSWorld> world;
	uint32_t group = ECSWorld::INVALID;
	int64_t entity = 0;
	bool bind_queued = false;

	ECSPopulation3D *_find_population() const;
	void _bind_entity();
	void _unbind_entity();
	void _pre_tick();
	void _post_tick();

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	void set_population_path(const NodePath &p_path);
	NodePath get_population_path() const { return population_path; }
	void set_transform_owner(TransformOwner p_owner);
	TransformOwner get_transform_owner() const { return transform_owner; }

	ECSPopulation3D *get_population() const;
	Ref<ECSWorld> get_world() const { return world; }
	int64_t get_entity() const { return entity; }
	bool is_bound() const;
	Variant get_value(const StringName &p_field) const;
	void set_value(const StringName &p_field, const Variant &p_value);
	Dictionary get_entity_data() const;

	PackedStringArray get_configuration_warnings() const override;
};

VARIANT_ENUM_CAST(ECSEntity3D::TransformOwner);
