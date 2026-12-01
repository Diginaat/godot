/**************************************************************************/
/*  osc_gi_settings.h                                                     */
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

#pragma once

#include "core/typedefs.h"

// All tunable OSC-GI parameters in one place: the quality presets and the
// project settings under rendering/global_illumination/osc_gi/.
//
// A preset fills every value; Custom reads the advanced settings instead.
// The preset numbers are starting points taken from the paper's reference
// configuration and scaled around it. Measured against the path tracer
// in docs/BENCHMARKS.md (Presets).
class OSCGISettings {
public:
	enum Quality {
		QUALITY_LOW,
		QUALITY_MEDIUM,
		QUALITY_HIGH,
		QUALITY_ULTRA,
		QUALITY_CUSTOM,
		QUALITY_MAX,
	};

	struct Values {
		bool enabled = false;
		Quality quality = QUALITY_MEDIUM;

		// What OSC-GI provides. Diffuse GI is the core; reflections need
		// the glossy path (primary cache importance sampling) or the sharp
		// path (dedicated reflection rays into the secondary cache).
		bool diffuse = true;
		bool glossy_reflections = true;
		bool sharp_reflections = false;
		bool emissive_lighting = true;

		// World-space fallback for rays whose hit has no secondary entry
		// yet, and for far or fine geometry (docs/DESIGN_DECISIONS.md D5).
		bool world_space_fallback = true;
		// Foliage policy: alpha-tested surfaces own no on-surface entries
		// and take the world grid instead (D17: less memory and time, but
		// further from the path tracer, so off by default).
		bool foliage_world_grid = false;

		// Meters from the camera within which primary and secondary entries
		// are allocated. Beyond it the fallback or environment light is used.
		float gi_distance = 100.0;

		// Upper bound of the cache pools, in MiB. The allocator never grows
		// past it; when full it evicts the least recently used blocks.
		uint32_t cache_memory_budget_mib = 192;

		// GPU time the scheduler aims at per frame (0 = no time target, only
		// the ray and update budgets apply).
		float gpu_time_budget_ms = 0.0;

		// Primary cache entry size relative to the screen: an entry covers
		// about 2^bias pixels per side (paper: 1.5 to 3.5).
		float primary_mip_bias = 2.5;

		// Side of a secondary cache entry in meters (paper: 0.2 to 0.3).
		float secondary_surface_size = 0.3;

		// Cosine-weighted rays per updated secondary entry (paper: 32).
		uint32_t secondary_rays = 32;

		// Maximum temporal sample count: the blend weight is 1/count, capped
		// at 1/history (paper section 3.3: 4 to 8). 16 here: with the noise-
		// aware change detection (D18) real changes still reset it at once,
		// and dark areas lit by small bright patches need the longer average
		// to look smooth. Glossy reflections come from the filtered SH (D12).
		uint32_t diffuse_history = 16;

		// Frames an entry may go unused before its block is freed (paper: 64).
		uint32_t cache_lifetime_frames = 64;

		// Cache-space blur radius in entries, within an island (paper: 3;
		// 2 measured as good against the path tracer at less cost).
		uint32_t spatial_filter_radius = 2;

		// Below this roughness, sharp reflections trace dedicated rays; above
		// it, the primary cache is importance sampled (paper: 0.2).
		float reflection_roughness_threshold = 0.2;

		// Scales how strongly a lighting or geometry change shortens the
		// temporal history of the entries it touches (0 = never, 1 = default).
		float invalidation_sensitivity = 1.0;

		// With a GPU time budget: lowers the entry update rates (down to a
		// quarter) while OSC-GI's measured GPU time is above the budget, and
		// raises them again below it, with hysteresis.
		bool adaptive_quality = true;

		// Debug view written into the GI buffers instead of indirect light:
		// 0 off, 1 islands, 2 cache entries (dark where not allocated), 3 direct
		// light only (indirect forced to black, for comparisons).
		uint32_t debug_view = 0;
	};

	static Values get_preset(Quality p_quality);

	// Registers the project settings. Called once by the module at the
	// servers initialization level.
	static void register_project_settings();

	// The values the renderer uses this frame: the preset of the quality
	// setting, or the advanced settings for Custom, plus the common toggles.
	static Values read_project_settings();

	// Sanitized copy: clamps every value to the range the GPU code supports.
	static Values clamped(const Values &p_values);

private:
	static bool settings_registered;
};
