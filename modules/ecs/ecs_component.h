/**************************************************************************/
/*  ecs_component.h                                                       */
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

#include "ecs_batch.h"

#include "core/io/resource.h"
#include "core/object/gdvirtual.gen.h"

// A component type of the ECS. A project defines one by extending this
// Resource in a script; its stored (exported) properties are the
// component's fields. Every entity that has the component gets its own
// copy of each field, initialized from the values set in the Inspector on
// the resource the population lists.
//
// A component that implements _update() is also a system: the world calls
// it once per frame for each batch of entities that have the component,
// on the main thread, with packed arrays of the batch's field values (see
// ECSBatch). Script code runs once per batch, never once per entity from
// native code. _spawned() runs once for each batch of newly spawned
// entities, before their first _update().
class ECSComponent : public Resource {
	GDCLASS(ECSComponent, Resource);

protected:
	static void _bind_methods();

	GDVIRTUAL2(_update, Ref<ECSBatch>, double)
	GDVIRTUAL1(_spawned, Ref<ECSBatch>)

public:
	// Field described by a stored property of the component.
	struct Field {
		StringName name;
		Variant::Type type = Variant::NIL; // NIL: any Variant (stored in an Array).
	};

	// Stored properties declared below ECSComponent (by a script, a C#
	// class, an extension or a native subclass), in declaration order.
	void get_fields(LocalVector<Field> &r_fields) const;
	// Key that identifies the component type: the script's path (or its
	// instance ID when unsaved) or the class name.
	String get_type_key() const;
	// Name used to qualify fields ("TrafficMovement.speed"): the script's
	// global class name, else its file name, else the class name.
	String get_type_name() const;

	bool has_update() const;
	bool has_spawned() const;
	void call_update(const Ref<ECSBatch> &p_batch, double p_delta);
	void call_spawned(const Ref<ECSBatch> &p_batch);
};
