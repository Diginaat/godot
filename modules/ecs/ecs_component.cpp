/**************************************************************************/
/*  ecs_component.cpp                                                     */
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

#include "ecs_component.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/object/script_language.h"

// Properties of ECSComponent and its bases (Resource, RefCounted, Object):
// these are never fields.
static const HashSet<StringName> &_base_properties() {
	static HashSet<StringName> names;
	if (names.is_empty()) {
		List<PropertyInfo> list;
		ClassDB::get_property_list(SNAME("ECSComponent"), &list);
		for (const PropertyInfo &pi : list) {
			names.insert(pi.name);
		}
		names.insert(CoreStringName(script));
	}
	return names;
}

void ECSComponent::get_fields(LocalVector<Field> &r_fields) const {
	r_fields.clear();
	List<PropertyInfo> list;
	get_property_list(&list);
	const HashSet<StringName> &skip = _base_properties();
	for (const PropertyInfo &pi : list) {
		if (!(pi.usage & PROPERTY_USAGE_STORAGE) || (pi.usage & (PROPERTY_USAGE_CATEGORY | PROPERTY_USAGE_GROUP | PROPERTY_USAGE_SUBGROUP))) {
			continue;
		}
		if (skip.has(pi.name)) {
			continue;
		}
		Field f;
		f.name = pi.name;
		f.type = pi.type;
		r_fields.push_back(f);
	}
}

String ECSComponent::get_type_key() const {
	Ref<Script> script = get_script();
	if (script.is_valid()) {
		const String path = script->get_path();
		return path.is_empty() ? vformat("script:%d", uint64_t(script->get_instance_id())) : path;
	}
	return get_class();
}

String ECSComponent::get_type_name() const {
	Ref<Script> script = get_script();
	if (script.is_valid()) {
		const StringName global = script->get_global_name();
		if (global != StringName()) {
			return global;
		}
		const String path = script->get_path();
		if (!path.is_empty() && !path.contains("::")) {
			return path.get_file().get_basename().to_pascal_case();
		}
	}
	return get_class();
}

bool ECSComponent::has_update() const {
	return GDVIRTUAL_IS_OVERRIDDEN(_update);
}

bool ECSComponent::has_spawned() const {
	return GDVIRTUAL_IS_OVERRIDDEN(_spawned);
}

void ECSComponent::call_update(const Ref<ECSBatch> &p_batch, double p_delta) {
	GDVIRTUAL_CALL(_update, p_batch, p_delta);
}

void ECSComponent::call_spawned(const Ref<ECSBatch> &p_batch) {
	GDVIRTUAL_CALL(_spawned, p_batch);
}

void ECSComponent::_bind_methods() {
	GDVIRTUAL_BIND(_update, "batch", "delta");
	GDVIRTUAL_BIND(_spawned, "batch");
}
