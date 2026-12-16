/**************************************************************************/
/*  osc_gi_cache.h                                                        */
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

#ifdef RD_ENABLED

#include "../core/osc_gi_settings.h"
#include "../core/osc_gi_types.h"
#include "modules/osc_gi/shaders/osc_gi_cache.glsl.gen.h"
#include "osc_gi_gpu_scene.h"

class RenderDataRD;
class RenderSceneBuffersRD;

// The GPU radiance caches and the passes that run them each frame
// (shaders/osc_gi_cache.glsl, one variant per Mode).
//
// One pool of blocks (2 x 2 entries) holds primary and secondary entries;
// the key's secondary bit tells them apart. Capacity comes from the memory
// budget and never grows. The hash table is rebuilt every frame from the
// live blocks (MODE_EVICT), so it never fills with tombstones.
//
// Ownership: everything here is a RenderingDevice resource created on the
// render thread and freed by free() (called from the provider's
// free_resources() while the device exists). Shared by all views: the
// caches are view independent (the paper's multi-viewer reuse).
class OSCGICache {
public:
	enum Mode {
		MODE_EVICT,
		MODE_CLAMP,
		MODE_VISIBILITY,
		MODE_SECONDARY,
		MODE_COMMIT,
		MODE_PRIMARY,
		MODE_FILTER,
		MODE_RESOLVE,
		MODE_REFLECT,
		MODE_GRID,
		MODE_MAX,
	};

	// std140, shaders/osc_gi_cache.glsl FrameParamsBlock.
	struct FrameParams {
		float camera_position[4];
		float sky[4];
		float miss_color[4];
		uint32_t frame;
		uint32_t block_capacity;
		uint32_t table_mask;
		uint32_t lifetime;
		uint32_t max_primary_updates;
		uint32_t max_secondary_updates;
		uint32_t light_count;
		uint32_t secondary_rays;
		float diffuse_history;
		float primary_mip_bias;
		float secondary_size;
		float pixel_angle;
		uint32_t debug_mode;
		uint32_t geometry_count;
		uint32_t emissive_count;
		float emissive_exposure;
		float reflection[4]; // Roughness threshold, glossy on, sharp on, unused.
		uint32_t grid[4]; // World grid cells - 1 (D5), alpha test on, foliage in the grid, grid on.
		float options[4]; // Spatial filter radius, invalidation sensitivity, flags (1 diffuse, 2 emissive lighting), update rate scale.
	};
	static_assert(sizeof(FrameParams) == 160, "FrameParams must match std140 in the shader.");

	// Bytes per block of entry data (4 entries), for the memory budget.
	static constexpr uint32_t ENTRY_BYTES = 2 * 16 + 64 * 8 + 2 * 9 * 16 + 2 * 16; // Surface, radiance, SH and filtered SH, material.
	static constexpr uint32_t BLOCK_BYTES = 4 * ENTRY_BYTES + 16 + 4 + 2 * 4; // Entries, meta, free list, table.
	static constexpr uint32_t SCRATCH_ENTRY_BYTES = 64 * 8;
	static constexpr uint32_t GRID_DATA_STRIDE = OSCGI::GRID_DATA_STRIDE;
	static constexpr uint32_t GRID_CELL_BYTES = 4 + GRID_DATA_STRIDE * 16;

	struct Statistics {
		uint32_t block_capacity = 0;
		uint64_t memory_bytes = 0;
		// Read back once per STATISTICS_FRAMES with --verbose only (it waits
		// for the GPU): the previous frame's counters.
		uint32_t free_blocks = 0;
		uint32_t live_blocks = 0;
		uint32_t allocated_blocks = 0; // New blocks in that frame.
		uint32_t failed_allocations = 0; // Pool empty.
		uint32_t table_full = 0;
		uint32_t grid_cells = 0;
		uint32_t grid_updates = 0; // Cells updated by MODE_GRID in that frame.
		uint32_t grid_full = 0; // Grid lookups that found no free cell.
	};
	static constexpr uint32_t STATISTICS_FRAMES = 120;

private:
	OscGiCacheShaderRD *shader = nullptr;
	RID shader_version;
	RID pipelines[MODE_MAX];

	RID table;
	RID block_meta;
	RID free_list;
	RID counters;
	RID update_list;
	RID dispatch_args;
	RID entry_surface;
	RID entry_radiance;
	RID entry_scratch;
	RID entry_sh;
	RID entry_sh_filtered;
	RID entry_material;
	RID hemisphere_tables;
	RID lights;
	RID frame_params;
	RID empty_emissive; // Bound when the scene has no emissive meshes.
	RID grid_keys;
	RID grid_data;
	uint32_t grid_cells = 0;
	// Set 1 of the ray modes: the material textures RT_MaterialData indexes
	// (the path tracer's bindless list, in a set made for this shader).
	RID material_texture_set;
	uint64_t material_texture_version = UINT64_MAX;

	// Adaptive quality: the entry update rates' scale (0.25 to 1), from
	// OSC-GI's GPU time in the last frame RenderingDevice reported.
	float update_scale = 1.0f;
	uint64_t timing_frame = UINT64_MAX;
	double last_gpu_ms = 0.0;
	void _update_adaptive_quality(const OSCGISettings::Values &p_settings);

	uint32_t block_capacity = 0;
	uint32_t table_size = 0;
	uint32_t max_primary_updates = 0;
	uint32_t max_secondary_updates = 0;
	Statistics statistics;

	bool _create_shader();
	void _create_buffers();

public:
	bool is_initialized() const { return shader != nullptr && table.is_valid(); }
	uint32_t get_block_capacity() const { return block_capacity; }
	const Statistics &get_statistics() const { return statistics; }

	// Creates the pool for a memory budget (OSCGISettings::cache_memory_budget_mib).
	bool initialize(uint64_t p_budget_bytes);
	void free();

	// Runs one frame of the caches for a view and writes its GI ambient and
	// reflection buffers (resolve, or the debug view).
	void process(RenderDataRD *p_render_data, RenderSceneBuffersRD *p_render_buffers, const RID *p_normal_roughness_slices, const RenderGIRaytracingSceneRD &p_raytracing, const OSCGIGPUScene &p_scene, const OSCGISettings::Values &p_settings, uint32_t p_frame);

	~OSCGICache();
};

#endif // RD_ENABLED
