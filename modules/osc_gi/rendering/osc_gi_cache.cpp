/**************************************************************************/
/*  osc_gi_cache.cpp                                                      */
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

#ifdef RD_ENABLED

#include "osc_gi_cache.h"

#include "../core/radiance_hemisphere.h"

#include "servers/rendering/renderer_rd/environment/gi.h"
#include "servers/rendering/renderer_rd/forward_clustered/render_raytracing.h"
#include "servers/rendering/renderer_rd/renderer_scene_render_rd.h"
#include "servers/rendering/renderer_rd/storage_rd/material_storage.h"
#include "servers/rendering/renderer_rd/storage_rd/render_data_rd.h"
#include "servers/rendering/renderer_rd/storage_rd/render_scene_buffers_rd.h"
#include "servers/rendering/renderer_rd/storage_rd/texture_storage.h"
#include "servers/rendering/renderer_rd/uniform_set_cache_rd.h"

#include "core/math/math_funcs_binary.h"
#include "core/os/os.h"

using namespace RendererSceneRenderImplementation;

// The shader reads RenderRaytracing's records by word offset; these pin the
// offsets it uses (osc_fetch_triangle(), material reads).
static_assert(offsetof(RT_GeometryData, vertex_buffer_address) == 0, "OSC-GI reads vertex_buffer_address at word 0.");
static_assert(offsetof(RT_GeometryData, index_buffer_address) == 16, "OSC-GI reads index_buffer_address at word 4.");
static_assert(offsetof(RT_GeometryData, position_stride) == 28, "OSC-GI reads position_stride at word 7.");
static_assert(offsetof(RT_GeometryData, index_format) == 60, "OSC-GI reads index_format at word 15.");
static_assert(offsetof(RT_GeometryData, flags) == 68, "OSC-GI reads flags at word 17.");
static_assert(sizeof(RT_GeometryData) == 128, "OSC-GI reads 32 words per geometry.");
static_assert(offsetof(RT_MaterialData, albedo_color) == 16, "OSC-GI reads albedo_color at word 4.");
static_assert(offsetof(RT_MaterialData, emission_color) == 32, "OSC-GI reads emission_color at word 8.");
static_assert(offsetof(RT_MaterialData, emission_strength) == 44, "OSC-GI reads emission_strength at word 11.");
static_assert(sizeof(RT_MaterialData) == 96, "OSC-GI reads 24 words per material.");
static_assert(sizeof(RT_LightData) == 80, "OSC-GI reads 20 floats per light.");
static_assert(offsetof(RT_EmissiveMeshData, center) == 48, "OSC-GI reads the emissive mesh center at float 12.");
static_assert(offsetof(RT_EmissiveMeshData, geometry_idx) == 64, "OSC-GI reads geometry_idx at float 16.");
static_assert(offsetof(RT_EmissiveMeshData, power) == 72, "OSC-GI reads power at float 18.");
static_assert(offsetof(RT_EmissiveMeshData, half_extents) == 80, "OSC-GI reads half_extents at float 20.");
static_assert(sizeof(RT_EmissiveMeshData) == 96, "OSC-GI reads 24 floats per emissive mesh.");

static constexpr uint32_t MAX_LIGHTS = RT_LIGHTS_MAX;
static constexpr uint32_t COUNTER_COUNT = 8;

bool OSCGICache::_create_shader() {
	if (shader != nullptr) {
		return true;
	}
	shader = memnew(OscGiCacheShaderRD);
	Vector<String> modes;
	modes.push_back("\n#define MODE_EVICT\n");
	modes.push_back("\n#define MODE_CLAMP\n");
	modes.push_back("\n#define MODE_VISIBILITY\n");
	modes.push_back("\n#define MODE_SECONDARY\n");
	modes.push_back("\n#define MODE_COMMIT\n");
	modes.push_back("\n#define MODE_PRIMARY\n");
	modes.push_back("\n#define MODE_FILTER\n");
	modes.push_back("\n#define MODE_RESOLVE\n");
	modes.push_back("\n#define MODE_REFLECT\n");
	modes.push_back("\n#define MODE_GRID\n");
	shader->initialize(modes, vformat("\n#define OSC_GRID_STRIDE %du\n", GRID_DATA_STRIDE));
	shader_version = shader->version_create();
	for (int i = 0; i < MODE_MAX; i++) {
		const RID s = shader->version_get_shader(shader_version, i);
		ERR_FAIL_COND_V_MSG(s.is_null(), false, vformat("OSC-GI: cache shader variant %d failed to compile.", i));
		pipelines[i] = RD::get_singleton()->compute_pipeline_create(s);
	}
	return true;
}

void OSCGICache::_create_buffers() {
	RD *rd = RD::get_singleton();
	const uint32_t entries = block_capacity * 4;
	auto zeroed = [rd](uint32_t p_bytes, uint32_t p_usage = 0) {
		const RID buffer = rd->storage_buffer_create(p_bytes, {}, p_usage);
		rd->buffer_clear(buffer, 0, p_bytes);
		return buffer;
	};
	table = zeroed(table_size * 4);
	block_meta = zeroed(block_capacity * 16);
	update_list = zeroed((max_primary_updates + max_secondary_updates) * 4);
	dispatch_args = zeroed(6 * 4, RD::STORAGE_BUFFER_USAGE_DISPATCH_INDIRECT);
	entry_surface = zeroed(entries * 2 * 16);
	entry_radiance = zeroed(entries * 64 * 8);
	entry_scratch = zeroed(max_secondary_updates * SCRATCH_ENTRY_BYTES);
	entry_sh = zeroed(entries * 9 * 16);
	entry_sh_filtered = zeroed(entries * 9 * 16);
	entry_material = zeroed(entries * 2 * 16);
	lights = zeroed(MAX_LIGHTS * sizeof(RT_LightData));
	empty_emissive = zeroed(sizeof(RT_EmissiveMeshData));
	grid_keys = zeroed(grid_cells * 4);
	grid_data = zeroed(grid_cells * GRID_DATA_STRIDE * 16);

	// Every block starts free.
	LocalVector<uint32_t> free_blocks;
	free_blocks.resize(block_capacity);
	for (uint32_t i = 0; i < block_capacity; i++) {
		free_blocks[i] = block_capacity - 1 - i;
	}
	free_list = rd->storage_buffer_create(block_capacity * 4, Span<uint8_t>(reinterpret_cast<const uint8_t *>(free_blocks.ptr()), block_capacity * 4));
	uint32_t counter_values[COUNTER_COUNT] = { block_capacity };
	counters = rd->storage_buffer_create(sizeof(counter_values), Span<uint8_t>(reinterpret_cast<const uint8_t *>(counter_values), sizeof(counter_values)));

	// The exact texel integrals (core/radiance_hemisphere.h): mean direction
	// per texel, then the mean SH basis as 3 vec4 per texel.
	const OSCGI::HemisphereTexelIntegrals &integrals = OSCGI::hemisphere_texel_integrals();
	LocalVector<float> tables;
	tables.resize((64 + 192) * 4);
	for (uint32_t t = 0; t < 64; t++) {
		tables[t * 4 + 0] = integrals.mean_direction[t].x;
		tables[t * 4 + 1] = integrals.mean_direction[t].y;
		tables[t * 4 + 2] = integrals.mean_direction[t].z;
		tables[t * 4 + 3] = 0.0f;
		for (uint32_t k = 0; k < 12; k++) {
			tables[(64 + t * 3) * 4 + k] = k < OSCGI::SH_COEFFICIENTS ? integrals.mean_sh[t][k] : 0.0f;
		}
	}
	hemisphere_tables = rd->uniform_buffer_create(tables.size() * sizeof(float), Span<uint8_t>(reinterpret_cast<const uint8_t *>(tables.ptr()), tables.size() * sizeof(float)));
	frame_params = rd->uniform_buffer_create(sizeof(FrameParams));

	statistics.block_capacity = block_capacity;
	statistics.memory_bytes = uint64_t(block_capacity) * BLOCK_BYTES + uint64_t(table_size - block_capacity * 2) * 4 + uint64_t(max_secondary_updates) * SCRATCH_ENTRY_BYTES + uint64_t(grid_cells) * GRID_CELL_BYTES;
	statistics.grid_cells = grid_cells;
}

bool OSCGICache::initialize(uint64_t p_budget_bytes) {
	free();
	if (!_create_shader()) {
		return false;
	}
	// Room for the scratch buffer first, then whole blocks.
	max_primary_updates = 32768;
	max_secondary_updates = 16384;
	// The world grid (D5): about 1/16 of the budget, a power of two of
	// cells (Medium: 131,072 cells, 8.5 MiB).
	grid_cells = CLAMP(Math::next_power_of_2(uint32_t(MIN(p_budget_bytes / 16 / GRID_CELL_BYTES, uint64_t(1u << 22)))) / 2, 1u << 14, 1u << 20);
	const uint64_t scratch = uint64_t(max_secondary_updates) * SCRATCH_ENTRY_BYTES + uint64_t(grid_cells) * GRID_CELL_BYTES;
	const uint64_t for_blocks = p_budget_bytes > scratch ? p_budget_bytes - scratch : 0;
	block_capacity = uint32_t(CLAMP(for_blocks / BLOCK_BYTES, uint64_t(1024), uint64_t(1u << 22)));
	table_size = Math::next_power_of_2(block_capacity * 2);
	_create_buffers();
	print_verbose(vformat("OSC-GI: cache of %d blocks (%d entries), world grid of %d cells, %.1f MiB.", block_capacity, block_capacity * 4, grid_cells, double(statistics.memory_bytes) / (1024.0 * 1024.0)));
	return true;
}

void OSCGICache::free() {
	RD *rd = RD::get_singleton();
	for (RID *buffer : { &table, &block_meta, &free_list, &counters, &update_list, &dispatch_args, &entry_surface, &entry_radiance, &entry_scratch, &entry_sh, &entry_sh_filtered, &entry_material, &hemisphere_tables, &lights, &frame_params, &empty_emissive, &grid_keys, &grid_data }) {
		if (buffer->is_valid() && rd) {
			rd->free_rid(*buffer);
		}
		*buffer = RID();
	}
	if (material_texture_set.is_valid() && rd && rd->uniform_set_is_valid(material_texture_set)) {
		rd->free_rid(material_texture_set);
	}
	material_texture_set = RID();
	material_texture_version = UINT64_MAX;
	if (shader != nullptr && rd) {
		shader->version_free(shader_version); // Frees the pipelines too.
		memdelete(shader);
	}
	shader = nullptr;
	shader_version = RID();
	for (RID &pipeline : pipelines) {
		pipeline = RID();
	}
	block_capacity = 0;
	grid_cells = 0;
	statistics = Statistics();
}

void OSCGICache::_update_adaptive_quality(const OSCGISettings::Values &p_settings) {
	if (!p_settings.adaptive_quality || p_settings.gpu_time_budget_ms <= 0.0f) {
		update_scale = 1.0f;
		return;
	}
	// OSC-GI's passes in the last frame whose GPU timestamps are back: each
	// "OSC-GI <pass>" lasts until the next timestamp ("OSC-GI Done" ends
	// the group), summed over the frame's views.
	RD *rd = RD::get_singleton();
	const uint64_t captured = rd->get_captured_timestamps_frame();
	const uint32_t count = rd->get_captured_timestamps_count();
	if (captured == timing_frame || count < 2) {
		return;
	}
	timing_frame = captured;
	double ms = 0.0;
	bool found = false;
	for (uint32_t i = 0; i + 1 < count; i++) {
		const String name = rd->get_captured_timestamp_name(i);
		if (name.begins_with("OSC-GI ") && name != "OSC-GI Done") {
			ms += double(rd->get_captured_timestamp_gpu_time(i + 1) - rd->get_captured_timestamp_gpu_time(i)) / 1000000.0;
			found = true;
		}
	}
	if (!found) {
		return;
	}
	last_gpu_ms = ms;
	// Hysteresis: lower by 10% while 5% over the budget, raise by 5% while
	// 15% under it, so the rate settles instead of swinging every frame.
	const double budget = p_settings.gpu_time_budget_ms;
	if (ms > budget * 1.05) {
		update_scale = MAX(0.25f, update_scale * 0.9f);
	} else if (ms < budget * 0.85) {
		update_scale = MIN(1.0f, update_scale * 1.05f);
	}
}

void OSCGICache::process(RenderDataRD *p_render_data, RenderSceneBuffersRD *p_render_buffers, const RID *p_normal_roughness_slices, const RenderGIRaytracingSceneRD &p_raytracing, const OSCGIGPUScene &p_scene, const OSCGISettings::Values &p_settings, uint32_t p_frame) {
	ERR_FAIL_COND(!is_initialized());
	RD *rd = RD::get_singleton();
	RendererSceneRenderRD *scene_render = RendererSceneRenderRD::get_singleton();
	const RenderSceneDataRD *scene_data = p_render_data->scene_data;
	const uint32_t view_count = scene_data->view_count;
	const Size2i size = p_render_buffers->get_internal_size();

	// Per-view outputs: the pixel -> entry image lives in the view's buffers.
	static const StringName scope = SNAME("osc_gi");
	static const StringName pixel_entry_name = SNAME("pixel_entry");
	static const StringName pixel_weight_name = SNAME("pixel_weight");
	if (p_render_buffers->has_texture(scope, pixel_entry_name)) {
		const RD::TextureFormat f = p_render_buffers->get_texture_format(scope, pixel_entry_name);
		if (f.width != uint32_t(size.x) || f.height != uint32_t(size.y)) {
			p_render_buffers->clear_context(scope);
		}
	}
	if (!p_render_buffers->has_texture(scope, pixel_entry_name)) {
		p_render_buffers->create_texture(scope, pixel_entry_name, RD::DATA_FORMAT_R32G32B32A32_UINT, RD::TEXTURE_USAGE_STORAGE_BIT, RD::TEXTURE_SAMPLES_1, size);
		p_render_buffers->create_texture(scope, pixel_weight_name, RD::DATA_FORMAT_R32G32B32A32_SFLOAT, RD::TEXTURE_USAGE_STORAGE_BIT, RD::TEXTURE_SAMPLES_1, size);
	}

	// Frame parameters.
	FrameParams fp = {};
	const Vector3 camera = scene_data->cam_transform.origin;
	fp.camera_position[0] = camera.x;
	fp.camera_position[1] = camera.y;
	fp.camera_position[2] = camera.z;
	fp.camera_position[3] = p_settings.gi_distance;
	RID sky_texture;
	const RID environment = p_render_data->environment;
	if (p_raytracing.sky_radiance.is_valid()) {
		sky_texture = p_raytracing.sky_radiance;
		fp.sky[0] = p_raytracing.sky_border;
		fp.sky[1] = 1.0f - p_raytracing.sky_border * 2.0f;
		fp.sky[2] = scene_render->environment_get_bg_energy_multiplier(environment);
		fp.sky[3] = 2.0f; // A blurred level: one texel per direction texel is enough.
		fp.miss_color[3] = 1.0f;
	} else if (environment.is_valid() && scene_render->environment_get_background(environment) == RSE::ENV_BG_COLOR) {
		const Color c = scene_render->environment_get_bg_color(environment).srgb_to_linear() * scene_render->environment_get_bg_energy_multiplier(environment);
		fp.miss_color[0] = c.r;
		fp.miss_color[1] = c.g;
		fp.miss_color[2] = c.b;
	}
	if (sky_texture.is_null()) {
		sky_texture = RendererRD::TextureStorage::get_singleton()->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
	}
	fp.frame = p_frame;
	fp.block_capacity = block_capacity;
	fp.table_mask = table_size - 1;
	fp.lifetime = p_settings.cache_lifetime_frames;
	fp.max_primary_updates = max_primary_updates;
	fp.max_secondary_updates = max_secondary_updates;
	fp.light_count = MIN(p_raytracing.light_count, MAX_LIGHTS);
	fp.secondary_rays = MIN(p_settings.secondary_rays, 64u);
	fp.diffuse_history = float(p_settings.diffuse_history);
	fp.primary_mip_bias = p_settings.primary_mip_bias;
	fp.secondary_size = p_settings.secondary_surface_size;
	// Radians per pixel: the vertical field of view over the height.
	const Projection &projection = scene_data->cam_projection;
	fp.pixel_angle = 2.0f / (MAX(Math::abs(projection.columns[1][1]), 1e-6f) * float(MAX(size.y, 1)));
	fp.debug_mode = p_settings.debug_view;
	fp.geometry_count = p_raytracing.geometry_count;
	fp.emissive_count = p_raytracing.emissive_mesh_buffer.is_valid() ? p_raytracing.emissive_mesh_count : 0;
	fp.emissive_exposure = scene_data->emissive_exposure_normalization > 0.0f ? scene_data->emissive_exposure_normalization : 1.0f;
	fp.reflection[0] = p_settings.reflection_roughness_threshold;
	fp.reflection[1] = p_settings.glossy_reflections ? 1.0f : 0.0f;
	fp.reflection[2] = p_settings.sharp_reflections ? 1.0f : 0.0f;
	fp.grid[0] = grid_cells - 1;
	fp.grid[1] = p_raytracing.non_opaque_instance_count > 0 ? 1 : 0; // Alpha test the rays' candidates.
	fp.grid[2] = p_settings.foliage_world_grid && p_settings.world_space_fallback ? 1 : 0; // Foliage policy (needs the grid).
	fp.grid[3] = p_settings.world_space_fallback ? 1 : 0; // Without it, no grid cell is found or made.
	fp.options[0] = float(p_settings.spatial_filter_radius);
	fp.options[1] = p_settings.invalidation_sensitivity;
	fp.options[2] = float((p_settings.diffuse ? 1 : 0) | (p_settings.emissive_lighting ? 2 : 0));
	if (!p_settings.emissive_lighting) {
		fp.emissive_count = 0; // No emissive meshes sampled as lights either.
	}
	_update_adaptive_quality(p_settings);
	fp.options[3] = update_scale;
	rd->buffer_update(frame_params, 0, sizeof(FrameParams), &fp);
	if (fp.light_count > 0 && p_raytracing.lights != nullptr) {
		rd->buffer_update(lights, 0, fp.light_count * sizeof(RT_LightData), p_raytracing.lights);
	}

	if (OS::get_singleton()->is_stdout_verbose() && p_frame % STATISTICS_FRAMES == 0) {
		const Vector<uint8_t> data = rd->buffer_get_data(counters, 0, COUNTER_COUNT * 4);
		if (data.size() == COUNTER_COUNT * 4) {
			const uint32_t *c = reinterpret_cast<const uint32_t *>(data.ptr());
			statistics.free_blocks = c[0];
			statistics.failed_allocations = c[1];
			statistics.allocated_blocks = c[2];
			statistics.live_blocks = c[3];
			statistics.table_full = c[4];
			statistics.grid_updates = c[6];
			statistics.grid_full = c[7];
			print_verbose(vformat("OSC-GI cache: %d of %d blocks live (%.1f MiB), %d free, %d new, %d failed, %d not in the table; world grid %d updates, %d full; update rate %d%% (%.2f ms GPU); history resets %d primary, %d secondary.", statistics.live_blocks, block_capacity, double(statistics.live_blocks) * BLOCK_BYTES / (1024.0 * 1024.0), statistics.free_blocks, statistics.allocated_blocks, statistics.failed_allocations, statistics.table_full, statistics.grid_updates, statistics.grid_full, int(update_scale * 100.0f + 0.5f), last_gpu_ms, c[5] & 0xFFFF, c[5] >> 16));
		}
	}

	// Per-frame resets: the table is rebuilt from the live blocks; the
	// update counts and the statistics counters start at zero (the free
	// count, counter 0, carries over).
	rd->buffer_clear(table, 0, table_size * 4);
	rd->buffer_clear(dispatch_args, 0, 6 * 4);
	rd->buffer_clear(counters, 4, (COUNTER_COUNT - 1) * 4);

	const RID linear_sampler = RendererRD::MaterialStorage::get_singleton()->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	const RID material_sampler = RendererRD::MaterialStorage::get_singleton()->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS, RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED);

	// The material textures for the ray hits' albedo, emission and alpha
	// test. The path tracer's bindless set is made for its own shader's
	// stages, so this shader gets its own set with the same list; it is
	// remade when an index gets a different texture, or when a texture in
	// it was freed (RenderingDevice then drops the set).
	const bool material_set_stale = material_texture_set.is_null() || !rd->uniform_set_is_valid(material_texture_set) || material_texture_version != p_raytracing.material_textures_version;
	if (material_set_stale) {
		if (material_texture_set.is_valid() && rd->uniform_set_is_valid(material_texture_set)) {
			rd->free_rid(material_texture_set);
		}
		const RID white = RendererRD::TextureStorage::get_singleton()->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
		RD::Uniform u;
		u.uniform_type = RD::UNIFORM_TYPE_TEXTURE;
		u.binding = 0;
		u.variable_count = true;
		if (p_raytracing.material_textures != nullptr) {
			for (const RID &texture : *p_raytracing.material_textures) {
				u.append_id(rd->texture_is_valid(texture) ? texture : white);
			}
		}
		if (u.get_id_count() == 0) {
			u.append_id(white);
		}
		Vector<RD::Uniform> set_uniforms;
		set_uniforms.push_back(u);
		material_texture_set = rd->uniform_set_create(set_uniforms, shader->version_get_shader(shader_version, MODE_SECONDARY), 1);
		material_texture_version = p_raytracing.material_textures_version;
	}
	Projection correction;
	correction.set_depth_correction(true);

	for (uint32_t v = 0; v < view_count; v++) {
		// The superset of every mode's bindings; each variant uses its own
		// part (RenderingDevice ignores the rest).
		LocalVector<RD::Uniform> uniforms;
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 0, p_render_buffers->get_depth_texture(v)));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER, 1, linear_sampler));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_ACCELERATION_STRUCTURE, 2, p_raytracing.tlas));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 3, p_scene.get_geometry_map_buffer()));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 4, p_scene.get_surfaces_buffer()));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 5, p_scene.get_triangles_buffer()));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 6, p_scene.get_islands_buffer()));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 7, p_raytracing.geometry_buffer));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 8, p_raytracing.material_buffer));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 9, table));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 10, block_meta));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 11, free_list));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 12, counters));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 13, update_list));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 14, dispatch_args));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 15, entry_surface));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 16, entry_radiance));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 17, entry_scratch));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 18, entry_sh));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 19, entry_material));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 20, hemisphere_tables));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 21, lights));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 22, sky_texture));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 23, p_render_buffers->get_texture_slice(scope, pixel_entry_name, v, 0)));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 24, p_normal_roughness_slices[v]));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 25, p_render_buffers->get_texture_slice(RB_SCOPE_GI, RB_TEX_AMBIENT, v, 0)));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 26, p_render_buffers->get_texture_slice(RB_SCOPE_GI, RB_TEX_REFLECTION, v, 0)));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 27, frame_params));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 28, p_render_buffers->get_texture_slice(scope, pixel_weight_name, v, 0)));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 29, entry_sh_filtered));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 30, fp.emissive_count > 0 ? p_raytracing.emissive_mesh_buffer : empty_emissive));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 31, p_scene.get_moved_slots_buffer()));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 32, grid_keys));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 33, grid_data));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER, 34, material_sampler));

		struct ViewPush {
			float inv_projection[16];
			float view_to_world[12];
			int32_t size[2];
			uint32_t pad[2];
		} push = {};
		static_assert(sizeof(ViewPush) == 128, "OSC-GI view push constant must match the shader.");
		RendererRD::MaterialStorage::store_camera((correction * scene_data->view_projection[v]).inverse(), push.inv_projection);
		const Transform3D &cam = scene_data->cam_transform;
		for (int r = 0; r < 3; r++) {
			push.view_to_world[r * 4 + 0] = cam.basis.rows[r][0];
			push.view_to_world[r * 4 + 1] = cam.basis.rows[r][1];
			push.view_to_world[r * 4 + 2] = cam.basis.rows[r][2];
			push.view_to_world[r * 4 + 3] = cam.origin[r];
		}
		push.size[0] = size.x;
		push.size[1] = size.y;

		auto bind = [&](RD::ComputeListID p_list, Mode p_mode) {
			rd->compute_list_bind_compute_pipeline(p_list, pipelines[p_mode]);
			rd->compute_list_bind_uniform_set(p_list, UniformSetCacheRD::get_singleton()->get_cache_vec(shader->version_get_shader(shader_version, p_mode), 0, uniforms), 0);
			if (p_mode == MODE_VISIBILITY || p_mode == MODE_SECONDARY || p_mode == MODE_PRIMARY || p_mode == MODE_REFLECT || p_mode == MODE_GRID) {
				rd->compute_list_bind_uniform_set(p_list, material_texture_set, 1); // The ray modes (USES_RAYS).
			}
		};

		// Each pass group in its own compute list, with a GPU timestamp
		// before it (the test project's --bench prints them as osc_* with
		// --gpu-profile; capture_timestamp() needs no open list).
		RD::ComputeListID list = RD::ComputeListID();
		bool list_open = false;
		auto stage = [&](const char *p_name) {
			if (list_open) {
				rd->compute_list_end();
			}
			rd->capture_timestamp(p_name);
			list = rd->compute_list_begin();
			list_open = true;
		};
		if (v == 0) {
			stage("OSC-GI Evict");
			rd->draw_command_begin_label("OSC-GI Evict");
			bind(list, MODE_EVICT);
			rd->compute_list_dispatch_threads(list, block_capacity, 1, 1);
			rd->compute_list_add_barrier(list);
			bind(list, MODE_CLAMP);
			rd->compute_list_dispatch(list, 1, 1, 1);
			rd->compute_list_add_barrier(list);
			rd->draw_command_end_label();
		}

		stage("OSC-GI Visibility");
		rd->draw_command_begin_label("OSC-GI Visibility");
		bind(list, MODE_VISIBILITY);
		rd->compute_list_set_push_constant(list, &push, sizeof(push));
		rd->compute_list_dispatch_threads(list, size.x, size.y, 1);
		rd->compute_list_add_barrier(list);
		rd->draw_command_end_label();

		if (v == 0) {
			stage("OSC-GI Secondary");
			rd->draw_command_begin_label("OSC-GI Secondary");
			bind(list, MODE_SECONDARY);
			rd->compute_list_dispatch_indirect(list, dispatch_args, 3 * 4);
			rd->compute_list_add_barrier(list);
			bind(list, MODE_COMMIT);
			rd->compute_list_dispatch_indirect(list, dispatch_args, 3 * 4);
			rd->compute_list_add_barrier(list);
			rd->draw_command_end_label();

			if (p_settings.world_space_fallback) {
				stage("OSC-GI World Grid");
				rd->draw_command_begin_label("OSC-GI World Grid");
				bind(list, MODE_GRID);
				rd->compute_list_dispatch_threads(list, grid_cells, 1, 1);
				rd->compute_list_add_barrier(list);
				rd->draw_command_end_label();
			}

			stage("OSC-GI Primary");
			rd->draw_command_begin_label("OSC-GI Primary");
			bind(list, MODE_PRIMARY);
			rd->compute_list_dispatch_indirect(list, dispatch_args, 0);
			rd->compute_list_add_barrier(list);
			rd->draw_command_end_label();

			stage("OSC-GI Filter");
			rd->draw_command_begin_label("OSC-GI Filter");
			bind(list, MODE_FILTER);
			rd->compute_list_dispatch_threads(list, max_primary_updates, 1, 1);
			rd->compute_list_add_barrier(list);
			rd->draw_command_end_label();
		}

		if (p_settings.debug_view == 0 || p_settings.debug_view >= 4) {
			// With reflections, MODE_REFLECT resolves the ambient light too
			// (one read of the pixel's entries, normal and roughness).
			const bool reflections = p_settings.glossy_reflections || p_settings.sharp_reflections;
			stage("OSC-GI Resolve");
			rd->draw_command_begin_label("OSC-GI Resolve");
			bind(list, reflections ? MODE_REFLECT : MODE_RESOLVE);
			rd->compute_list_set_push_constant(list, &push, sizeof(push));
			rd->compute_list_dispatch_threads(list, size.x, size.y, 1);
			rd->draw_command_end_label();
		}
		if (list_open) {
			rd->compute_list_end();
		}
		rd->capture_timestamp("OSC-GI Done");
	}
}

OSCGICache::~OSCGICache() {
	free();
}

#endif // RD_ENABLED
