/**************************************************************************/
/*  ecs_batch.h                                                           */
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

#include "core/object/ref_counted.h"
#include "core/variant/typed_array.h"

class ECSWorld;
class Node;

// A view of a contiguous run of entities of one archetype, handed to a
// component's _update() and _spawned(). Field values come as packed arrays
// (PackedFloat64Array for float, PackedInt64Array for int, PackedByteArray
// for bool, PackedVector2/3/4Array, PackedColorArray, Array for any other
// type), indexed like the batch. Reading a column shares its storage; the
// first write to the array copies it, and write() stores it back. A batch
// is valid only during the call it was passed to.
class ECSBatch : public RefCounted {
	GDCLASS(ECSBatch, RefCounted);

	friend class ECSWorld;

	ECSWorld *world = nullptr; // Null once the call has returned.
	uint32_t archetype = 0;
	uint32_t component = 0; // Component type whose fields unqualified names refer to.
	uint32_t offset = 0;
	uint32_t count = 0;

	// Column index of a field name ("speed", or "Type.speed" for a field of
	// another component of the archetype); -1 and an error when missing.
	int _find_column(const StringName &p_field) const;
	bool _check(int p_index = 0) const;

protected:
	static void _bind_methods();

public:
	int get_size() const;
	bool is_valid() const { return world != nullptr; }

	Variant read(const StringName &p_field) const;
	void write(const StringName &p_field, const Variant &p_values);
	bool has_field(const StringName &p_field) const;

	PackedVector3Array get_positions() const;
	void set_positions(const PackedVector3Array &p_positions);
	Transform3D get_transform(int p_index) const;
	void set_transform(int p_index, const Transform3D &p_transform);

	int64_t get_entity(int p_index) const;
	PackedInt64Array get_entities() const;
	// Removes the entity once every system of this frame has run.
	void despawn(int p_index);

	// The population the entities belong to (null if none).
	Node *get_population() const;
};
