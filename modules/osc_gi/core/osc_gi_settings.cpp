/**************************************************************************/
/*  osc_gi_settings.cpp                                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the       */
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

#include "osc_gi_settings.h"

#include "core/config/project_settings.h"
#include "core/math/math_funcs.h"

bool OSCGISettings::settings_registered = false;

static constexpr const char *SETTINGS_PREFIX = "rendering/global_illumination/osc_gi/";

static String _setting(const char *p_name) {
	return String(SETTINGS_PREFIX) + p_name;
}

OSCGISettings::Values OSCGISettings::get_preset(Quality p_quality) {
	Values v;
	v.quality = p_quality;
	switch (p_quality) {
		case QUALITY_LOW:
			// Diffuse only, coarse entries, short reach.
			v.glossy_reflections = false;
			v.sharp_reflections = false;
			v.gi_distance = 50.0;
			v.cache_memory_budget_mib = 96;
			v.primary_mip_bias = 3.0;
			v.secondary_surface_size = 0.4;
			v.secondary_rays = 16;
			v.spatial_filter_radius = 2;
			break;
		case QUALITY_MEDIUM:
			// The paper's reference configuration.
			break;
		case QUALITY_HIGH:
			v.sharp_reflections = true;
			v.gi_distance = 200.0;
			v.cache_memory_budget_mib = 384;
			v.primary_mip_bias = 2.0;
			v.secondary_surface_size = 0.25;
			break;
		case QUALITY_ULTRA:
			v.sharp_reflections = true;
			v.gi_distance = 400.0;
			v.cache_memory_budget_mib = 768;
			v.primary_mip_bias = 1.5;
			v.secondary_surface_size = 0.2;
			v.secondary_rays = 64;
			break;
		case QUALITY_CUSTOM:
		case QUALITY_MAX:
			break;
	}
	return v;
}

void OSCGISettings::register_project_settings() {
	if (settings_registered) {
		return;
	}
	settings_registered = true;

	const Values d = get_preset(QUALITY_MEDIUM);

	// Common settings.
	GLOBAL_DEF(_setting("enabled"), false);
	GLOBAL_DEF(PropertyInfo(Variant::INT, _setting("quality"), PROPERTY_HINT_ENUM, "Low (Fastest),Medium,High,Ultra (Slowest),Custom"), int(QUALITY_MEDIUM));
	GLOBAL_DEF(_setting("diffuse"), d.diffuse);
	GLOBAL_DEF(_setting("glossy_reflections"), d.glossy_reflections);
	GLOBAL_DEF(_setting("sharp_reflections"), d.sharp_reflections);
	GLOBAL_DEF(_setting("emissive_lighting"), d.emissive_lighting);
	GLOBAL_DEF(_setting("world_space_fallback"), d.world_space_fallback);
	GLOBAL_DEF(_setting("foliage_world_grid"), d.foliage_world_grid);
	GLOBAL_DEF(_setting("adaptive_quality"), d.adaptive_quality);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, _setting("gpu_time_budget_ms"), PROPERTY_HINT_RANGE, "0,16,0.1,or_greater"), d.gpu_time_budget_ms);
	GLOBAL_DEF(PropertyInfo(Variant::INT, _setting("debug_view"), PROPERTY_HINT_ENUM, "Disabled,Islands,Cache Entries,Direct Light Only,Single Bounce,World Grid Hits"), 0);

	// Advanced settings, used only with the Custom quality.
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, _setting("custom_gi_distance"), PROPERTY_HINT_RANGE, "10,2000,1,or_greater,suffix:m"), d.gi_distance);
	GLOBAL_DEF(PropertyInfo(Variant::INT, _setting("custom_cache_memory_budget_mib"), PROPERTY_HINT_RANGE, "32,4096,1,suffix:MiB"), int(d.cache_memory_budget_mib));
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, _setting("custom_primary_mip_bias"), PROPERTY_HINT_RANGE, "0,5,0.25"), d.primary_mip_bias);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, _setting("custom_secondary_surface_size"), PROPERTY_HINT_RANGE, "0.05,2,0.01,suffix:m"), d.secondary_surface_size);
	GLOBAL_DEF(PropertyInfo(Variant::INT, _setting("custom_secondary_rays"), PROPERTY_HINT_RANGE, "4,128,4"), int(d.secondary_rays));
	GLOBAL_DEF(PropertyInfo(Variant::INT, _setting("custom_diffuse_history"), PROPERTY_HINT_RANGE, "1,32,1"), int(d.diffuse_history));
	GLOBAL_DEF(PropertyInfo(Variant::INT, _setting("custom_glossy_history"), PROPERTY_HINT_RANGE, "1,32,1"), int(d.glossy_history));
	GLOBAL_DEF(PropertyInfo(Variant::INT, _setting("custom_cache_lifetime_frames"), PROPERTY_HINT_RANGE, "8,1024,1"), int(d.cache_lifetime_frames));
	GLOBAL_DEF(PropertyInfo(Variant::INT, _setting("custom_spatial_filter_radius"), PROPERTY_HINT_RANGE, "0,8,1"), int(d.spatial_filter_radius));
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, _setting("custom_reflection_roughness_threshold"), PROPERTY_HINT_RANGE, "0,1,0.01"), d.reflection_roughness_threshold);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, _setting("custom_invalidation_sensitivity"), PROPERTY_HINT_RANGE, "0,4,0.05"), d.invalidation_sensitivity);
}

OSCGISettings::Values OSCGISettings::read_project_settings() {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	ERR_FAIL_NULL_V(ps, Values());

	const int quality = CLAMP(int(GLOBAL_GET(_setting("quality"))), 0, int(QUALITY_CUSTOM));
	Values v = get_preset(Quality(quality));

	if (quality == QUALITY_CUSTOM) {
		v.gi_distance = GLOBAL_GET(_setting("custom_gi_distance"));
		v.cache_memory_budget_mib = int(GLOBAL_GET(_setting("custom_cache_memory_budget_mib")));
		v.primary_mip_bias = GLOBAL_GET(_setting("custom_primary_mip_bias"));
		v.secondary_surface_size = GLOBAL_GET(_setting("custom_secondary_surface_size"));
		v.secondary_rays = int(GLOBAL_GET(_setting("custom_secondary_rays")));
		v.diffuse_history = int(GLOBAL_GET(_setting("custom_diffuse_history")));
		v.glossy_history = int(GLOBAL_GET(_setting("custom_glossy_history")));
		v.cache_lifetime_frames = int(GLOBAL_GET(_setting("custom_cache_lifetime_frames")));
		v.spatial_filter_radius = int(GLOBAL_GET(_setting("custom_spatial_filter_radius")));
		v.reflection_roughness_threshold = GLOBAL_GET(_setting("custom_reflection_roughness_threshold"));
		v.invalidation_sensitivity = GLOBAL_GET(_setting("custom_invalidation_sensitivity"));
	}

	// The feature toggles apply to every preset; a preset only turns
	// reflections off, never on against the user's choice.
	v.enabled = GLOBAL_GET(_setting("enabled"));
	v.diffuse = GLOBAL_GET(_setting("diffuse"));
	v.glossy_reflections = v.glossy_reflections && bool(GLOBAL_GET(_setting("glossy_reflections")));
	v.sharp_reflections = (v.sharp_reflections || quality == QUALITY_CUSTOM) && bool(GLOBAL_GET(_setting("sharp_reflections")));
	v.emissive_lighting = GLOBAL_GET(_setting("emissive_lighting"));
	v.world_space_fallback = GLOBAL_GET(_setting("world_space_fallback"));
	v.foliage_world_grid = GLOBAL_GET(_setting("foliage_world_grid"));
	v.adaptive_quality = GLOBAL_GET(_setting("adaptive_quality"));
	v.gpu_time_budget_ms = GLOBAL_GET(_setting("gpu_time_budget_ms"));
	v.debug_view = CLAMP(int(GLOBAL_GET(_setting("debug_view"))), 0, 5);

	return clamped(v);
}

OSCGISettings::Values OSCGISettings::clamped(const Values &p_values) {
	Values v = p_values;
	v.gi_distance = CLAMP(v.gi_distance, 1.0f, 100000.0f);
	v.cache_memory_budget_mib = CLAMP(v.cache_memory_budget_mib, 16u, 16384u);
	v.gpu_time_budget_ms = MAX(v.gpu_time_budget_ms, 0.0f);
	v.primary_mip_bias = CLAMP(v.primary_mip_bias, 0.0f, 6.0f);
	v.secondary_surface_size = CLAMP(v.secondary_surface_size, 0.01f, 10.0f);
	v.secondary_rays = CLAMP(v.secondary_rays, 1u, 256u);
	v.diffuse_history = CLAMP(v.diffuse_history, 1u, 64u);
	v.glossy_history = CLAMP(v.glossy_history, 1u, 64u);
	v.cache_lifetime_frames = CLAMP(v.cache_lifetime_frames, 2u, 65535u);
	v.spatial_filter_radius = MIN(v.spatial_filter_radius, 8u);
	v.reflection_roughness_threshold = CLAMP(v.reflection_roughness_threshold, 0.0f, 1.0f);
	v.invalidation_sensitivity = CLAMP(v.invalidation_sensitivity, 0.0f, 16.0f);
	if (!Math::is_finite(v.gi_distance) || !Math::is_finite(v.primary_mip_bias)) {
		return get_preset(QUALITY_MEDIUM);
	}
	return v;
}
