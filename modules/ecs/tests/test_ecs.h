/**************************************************************************/
/*  test_ecs.h                                                            */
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

#include "../ecs_entity_3d.h"
#include "../ecs_population_3d.h"
#include "../ecs_world.h"

#include "scene/main/scene_tree.h"
#include "scene/main/window.h"
#include "tests/test_macros.h"

#include "modules/modules_enabled.gen.h" // For MODULE_GDSCRIPT_ENABLED.

#ifdef MODULE_GDSCRIPT_ENABLED
#include "modules/gdscript/gdscript.h"
#endif

namespace TestECS {

#ifdef MODULE_GDSCRIPT_ENABLED

// Builds a component from GDScript source (no file), the way a project
// defines its own components and systems without recompiling.
static Ref<ECSComponent> _component(const String &p_source) {
	GDScriptLanguage::get_singleton()->init();
	Ref<GDScript> script;
	script.instantiate();
	script->set_source_code(p_source);
	ERR_PRINT_OFF; // reload() prints a spurious message on success.
	const Error err = script->reload();
	ERR_PRINT_ON;
	REQUIRE(err == OK);
	Ref<ECSComponent> component;
	component.instantiate();
	component->set_script(script);
	return component;
}

// Moves entities along +X at their speed; _spawned() tags every new one.
static const char *MOVE_SOURCE = R"(
extends ECSComponent
@export var speed := 2.0
@export var tag := 0

func _spawned(batch: ECSBatch) -> void:
	var tags := PackedInt64Array()
	tags.resize(batch.get_size())
	tags.fill(7)
	batch.write(&"tag", tags)

func _update(batch: ECSBatch, delta: float) -> void:
	var p := batch.get_positions()
	var s: PackedFloat64Array = batch.read(&"speed")
	for i in p.size():
		p[i].x += s[i] * delta
	batch.set_positions(p)
)";

// Despawns the first entity of each batch every tick (a deferred command).
static const char *CULL_SOURCE = R"(
extends ECSComponent
@export var tag := 1

func _update(batch: ECSBatch, _delta: float) -> void:
	if batch.get_size() > 0:
		batch.despawn(0)
)";

static Vector<Ref<ECSComponent>> _list(const Ref<ECSComponent> &p_a, const Ref<ECSComponent> &p_b = Ref<ECSComponent>()) {
	Vector<Ref<ECSComponent>> list;
	list.push_back(p_a);
	if (p_b.is_valid()) {
		list.push_back(p_b);
	}
	return list;
}

static PackedInt64Array _spawn(const Ref<ECSWorld> &p_world, uint32_t p_group, int p_count) {
	LocalVector<Transform3D> xforms;
	for (int i = 0; i < p_count; i++) {
		xforms.push_back(Transform3D(Basis(), Vector3(0, 0, i)));
	}
	return p_world->spawn(p_group, xforms.ptr(), xforms.size());
}

TEST_CASE("[ECS] Handles, generations and swap removal") {
	Ref<ECSWorld> world;
	world.instantiate();
	const uint32_t group = world->create_group(ObjectID(), _list(_component(MOVE_SOURCE)));
	const PackedInt64Array e = _spawn(world, group, 3);
	REQUIRE(e.size() == 3);
	CHECK(world->get_entity_count() == 3);
	for (int64_t h : e) {
		CHECK(h != 0);
		CHECK(world->is_alive(h));
	}
	// Defaults come from the component resource; _spawned() ran.
	CHECK(double(world->get_value(e[1], "speed")) == doctest::Approx(2.0));
	CHECK(int64_t(world->get_value(e[1], "tag")) == 7);

	// Removing the first row moves the last into its place; the moved
	// entity's handle still finds its own data.
	world->set_value(e[2], "speed", 5.0);
	world->despawn(e[0]);
	CHECK_FALSE(world->is_alive(e[0]));
	CHECK(world->get_entity_count() == 2);
	CHECK(double(world->get_value(e[2], "speed")) == doctest::Approx(5.0));
	CHECK(world->get_entity_transform(e[2]).origin.z == doctest::Approx(2.0));

	// The freed slot is reused with a new generation: the stale handle
	// stays dead and never aliases the new entity.
	const PackedInt64Array again = _spawn(world, group, 1);
	CHECK(again[0] != e[0]);
	CHECK((again[0] & 0xFFFFFFFF) == (e[0] & 0xFFFFFFFF));
	CHECK_FALSE(world->is_alive(e[0]));
	ERR_PRINT_OFF;
	CHECK(world->get_value(e[0], "speed").get_type() == Variant::NIL);
	ERR_PRINT_ON;
	CHECK_FALSE(world->is_alive(0));
}

TEST_CASE("[ECS] Systems run per batch; commands wait for the end of the tick") {
	Ref<ECSWorld> world;
	world.instantiate();
	const uint32_t group = world->create_group(ObjectID(), _list(_component(MOVE_SOURCE), _component(CULL_SOURCE)));
	const PackedInt64Array e = _spawn(world, group, 4);
	world->tick(0.5, true);
	// Move ran on all four before the cull's despawn was applied.
	CHECK(world->get_entity_count() == 3);
	CHECK_FALSE(world->is_alive(e[0]));
	CHECK(world->get_entity_transform(e[1]).origin.x == doctest::Approx(1.0));
	// Without systems (the editor), nothing changes.
	world->tick(0.5, false);
	CHECK(world->get_entity_count() == 3);
	CHECK(world->get_entity_transform(e[1]).origin.x == doctest::Approx(1.0));
}

TEST_CASE("[ECS] A field name in two components must be qualified") {
	Ref<ECSWorld> world;
	world.instantiate();
	// Both components have a "tag" field.
	const uint32_t group = world->create_group(ObjectID(), _list(_component(MOVE_SOURCE), _component(CULL_SOURCE)));
	const PackedInt64Array e = _spawn(world, group, 1);
	ERR_PRINT_OFF;
	CHECK(world->get_value(e[0], "tag").get_type() == Variant::NIL);
	ERR_PRINT_ON;
	const Dictionary fields = world->get_entity_data(e[0]);
	CHECK(fields.size() > 0);
	// A field of the wrong type is refused rather than stored.
	ERR_PRINT_OFF;
	world->set_value(e[0], "speed", "fast");
	ERR_PRINT_ON;
	CHECK(double(world->get_value(e[0], "speed")) == doctest::Approx(2.0));
}

TEST_CASE("[SceneTree][ECS] Population spawns, binds a live node and warns on mistakes") {
	ECSPopulation3D *population = memnew(ECSPopulation3D);
	population->set_count(10);
	TypedArray<ECSComponent> behaviors;
	behaviors.push_back(_component(MOVE_SOURCE));
	population->set_behaviors(behaviors);
	ECSEntity3D *live = memnew(ECSEntity3D);
	population->add_child(live);
	SceneTree::get_singleton()->get_root()->add_child(population);
	SceneTree::get_singleton()->process(0.0); // Runs the deferred bind.

	CHECK(population->get_entity_count() == 10);
	CHECK(live->is_bound());
	CHECK(double(live->get_value("speed")) == doctest::Approx(2.0));
	// One entity per population entity plus the live node; no nodes.
	CHECK(population->get_child_count() == 1);

	// No scene: drawn as boxes, and the warning says so.
	bool no_scene_warning = false;
	bool empty_entry_warning = false;
	for (const String &w : population->get_configuration_warnings()) {
		no_scene_warning |= w.contains("No Scene");
	}
	CHECK(no_scene_warning);
	// A new user's mistake: an empty Behaviors entry.
	behaviors.push_back(Ref<ECSComponent>());
	population->set_behaviors(behaviors);
	for (const String &w : population->get_configuration_warnings()) {
		empty_entry_warning |= w.contains("entry is empty");
	}
	CHECK(empty_entry_warning);

	memdelete(population);
	Ref<ECSWorld> world = ECSWorld::get_for_tree(SceneTree::get_singleton(), false);
	REQUIRE(world.is_valid());
	CHECK(world->get_entity_count() == 0);
}

#endif // MODULE_GDSCRIPT_ENABLED

} // namespace TestECS
