/**************************************************************************/
/*  osc_gi_renderer.cpp                                                   */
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

#include "osc_gi_renderer.h"

#include "core/config/project_settings.h"
#include "servers/rendering/renderer_compositor.h"
#include "servers/rendering/renderer_geometry_instance.h"
#include "servers/rendering/renderer_rd/environment/gi.h"
#include "servers/rendering/renderer_rd/renderer_scene_render_rd.h"
#include "servers/rendering/renderer_rd/storage_rd/material_storage.h"
#include "servers/rendering/renderer_rd/uniform_set_cache_rd.h"
#include "servers/rendering/renderer_rd/storage_rd/mesh_storage.h"
#include "servers/rendering/rendering_server_globals.h"
#include "servers/rendering/renderer_rd/storage_rd/render_data_rd.h"
#include "servers/rendering/renderer_rd/storage_rd/render_scene_buffers_rd.h"

bool OSCGIRenderer::_is_enabled_for(const RenderDataRD *p_render_data) {
	// Cheapest test first: with the project setting off (the default) a view
	// costs one cached lookup.
	if (!GLOBAL_GET_CACHED(bool, "rendering/global_illumination/osc_gi/enabled")) {
		return false;
	}
	if (p_render_data->environment.is_null()) {
		return false;
	}
	RendererSceneRenderRD *scene_render = RendererSceneRenderRD::get_singleton();
	if (scene_render == nullptr || !scene_render->environment_get_osc_gi_enabled(p_render_data->environment)) {
		return false;
	}
	if (!capabilities_known) {
		capabilities = OSCGICapabilities::query();
		capabilities_known = true;
		print_verbose(capabilities.describe());
	}
	if (!capabilities.supports_hardware_tracing()) {
		WARN_PRINT_ONCE(capabilities.describe() + " The view keeps its other global illumination.");
		return false;
	}
	return true;
}

void OSCGIRenderer::_free_view(RenderSceneBuffersRD *p_render_buffers) {
	if (!p_render_buffers->has_custom_data(VIEW_DATA_NAME)) {
		return;
	}
	Ref<ViewData> data = p_render_buffers->get_custom_data(VIEW_DATA_NAME);
	if (data.is_valid()) {
		data->free_data();
	}
	// set_custom_data() with a null reference only removes the entry; the
	// data was freed above.
	p_render_buffers->set_custom_data(VIEW_DATA_NAME, Ref<RenderBufferCustomDataRD>());
	statistics.views_freed++;
	print_verbose("OSC-GI: view state freed.");

}

bool OSCGIRenderer::begin_view(RenderDataRD *p_render_data) {
	RenderSceneBuffersRD *render_buffers = p_render_data->render_buffers.ptr();
	if (render_buffers == nullptr) {
		return false;
	}
	if (!_is_enabled_for(p_render_data)) {
		_free_view(render_buffers);
		// No view used OSC-GI for a while: keep no island memory either.
		if (!island_cache.is_empty() && uint32_t(uint32_t(RSG::rasterizer->get_frame_number()) - last_enabled_frame) > RELEASE_AFTER_FRAMES) {
			island_cache.clear();
			print_verbose("OSC-GI: island cache cleared.");
		}
		return false;
	}
	last_enabled_frame = uint32_t(RSG::rasterizer->get_frame_number());

	Ref<ViewData> data;
	if (render_buffers->has_custom_data(VIEW_DATA_NAME)) {
		data = render_buffers->get_custom_data(VIEW_DATA_NAME);
	} else {
		data.instantiate();
		render_buffers->set_custom_data(VIEW_DATA_NAME, data);
		statistics.views_created++;
		print_verbose("OSC-GI: view state created.");
	}
	data->settings = OSCGISettings::read_project_settings();
	data->frames_prepared++;
	statistics.frames_prepared++;

	// Once per frame, whatever the number of views.
	frame = uint32_t(RSG::rasterizer->get_frame_number());
	if (frame != last_cache_update_frame) {
		last_cache_update_frame = frame;
		island_cache.update(frame);
		const OSCGIIslandCache::Statistics &s = island_cache.get_statistics();
		if (frame % STATISTICS_LOG_INTERVAL_FRAMES == 0 && s.ready != last_logged_ready) {
			last_logged_ready = s.ready;
			print_verbose(vformat("OSC-GI islands: %d surfaces ready, %d reading, %d building, %d failed; %d islands, %d triangles, %.1f KiB.", s.ready, s.reading, s.building, s.failed, s.islands, s.triangles, double(s.memory_bytes) / 1024.0));
		}
	}
	_request_visible_islands(p_render_data);

	// The debug views take the view (they write the GI buffers). Indirect
	// light itself is not rendered yet (docs/ROADMAP.md, Phase 4).
	return data->settings.debug_view != 0 && capabilities.raytracing_pipeline;
}

void OSCGIRenderer::_request_visible_islands(const RenderDataRD *p_render_data) {
	// The camera's visible instances: the CPU render list and, when the GPU
	// instance path draws some, its list. A window of them per frame.
	const PagedArray<RenderGeometryInstance *> *lists[2] = { p_render_data->instances, p_render_data->gpu_instances };
	uint64_t total = 0;
	for (const PagedArray<RenderGeometryInstance *> *list : lists) {
		total += list ? list->size() : 0;
	}
	if (total == 0) {
		return;
	}
	const uint32_t count = uint32_t(MIN(total, uint64_t(INSTANCES_SCANNED_PER_FRAME)));
	RendererRD::MeshStorage *mesh_storage = RendererRD::MeshStorage::get_singleton();
	for (uint32_t n = 0; n < count; n++) {
		uint64_t index = (uint64_t(scan_cursor) + n) % total;
		const PagedArray<RenderGeometryInstance *> *list = lists[0];
		const uint64_t first_size = lists[0] ? lists[0]->size() : 0;
		if (index >= first_size) {
			index -= first_size;
			list = lists[1];
		}
		const RenderGeometryInstanceBase *instance = static_cast<const RenderGeometryInstanceBase *>((*list)[index]);
		if (instance == nullptr || instance->data == nullptr || instance->data->base_type != RSE::INSTANCE_MESH) {
			continue; // MultiMesh, particles and others: later phases.
		}
		const RID mesh = instance->data->base;
		// Skinned and blend-shape meshes deform: they get no entries of
		// their own (ARCHITECTURE.md, dynamic geometry).
		if (instance->data->skeleton.is_valid() || mesh_storage->mesh_get_blend_shape_count(mesh) > 0) {
			continue;
		}
		const int surface_count = mesh_storage->mesh_get_surface_count(mesh);
		for (int s = 0; s < surface_count; s++) {
			island_cache.request(mesh, uint32_t(s), frame);
		}
	}
	scan_cursor = uint32_t((uint64_t(scan_cursor) + count) % total);
}

bool OSCGIRenderer::_ensure_shaders() {
	if (shaders_ready) {
		return true;
	}
	if (visibility_shader == nullptr) {
		visibility_shader = memnew(OscGiVisibilityShaderRD);
		Vector<String> modes;
		modes.push_back("");
		visibility_shader->initialize(modes);
		visibility_shader_version = visibility_shader->version_create();
	}
	const RID shader = visibility_shader->version_get_shader(visibility_shader_version, 0);
	ERR_FAIL_COND_V_MSG(shader.is_null(), false, "OSC-GI: the visibility shader failed to compile.");
	visibility_pipeline = RD::get_singleton()->compute_pipeline_create(shader);
	shaders_ready = visibility_pipeline.is_valid();
	return shaders_ready;
}

void OSCGIRenderer::_ensure_gi_textures(RenderSceneBuffersRD *p_render_buffers) {
	// The GI buffers are shared with SDFGI, VoxelGI and DDGI (which are off
	// while a provider takes the view). Full internal resolution.
	const Size2i size = p_render_buffers->get_internal_size();
	if (p_render_buffers->has_texture(RB_SCOPE_GI, RB_TEX_AMBIENT)) {
		const RD::TextureFormat f = p_render_buffers->get_texture_format(RB_SCOPE_GI, RB_TEX_AMBIENT);
		if (f.width != uint32_t(size.x) || f.height != uint32_t(size.y)) {
			p_render_buffers->clear_context(RB_SCOPE_GI);
		}
	}
	if (!p_render_buffers->has_texture(RB_SCOPE_GI, RB_TEX_AMBIENT)) {
		const uint32_t usage = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT;
		p_render_buffers->create_texture(RB_SCOPE_GI, RB_TEX_AMBIENT, RD::DATA_FORMAT_R16G16B16A16_SFLOAT, usage, RD::TEXTURE_SAMPLES_1, size);
		p_render_buffers->create_texture(RB_SCOPE_GI, RB_TEX_REFLECTION, RD::DATA_FORMAT_R16G16B16A16_SFLOAT, usage, RD::TEXTURE_SAMPLES_1, size);
		if (p_render_buffers->has_custom_data(RB_SCOPE_GI)) {
			Ref<RendererRD::GI::RenderBuffersGI> rbgi = p_render_buffers->get_custom_data(RB_SCOPE_GI);
			rbgi->using_half_size_gi = false;
		}
	}
}

void OSCGIRenderer::_clear_gi_textures(RenderSceneBuffersRD *p_render_buffers, uint32_t p_view_count) {
	// No coverage: the material keeps the environment's ambient light.
	for (uint32_t v = 0; v < p_view_count; v++) {
		RD::get_singleton()->texture_clear(p_render_buffers->get_texture_slice(RB_SCOPE_GI, RB_TEX_AMBIENT, v, 0), Color(0, 0, 0, 0), 0, 1, 0, 1);
		RD::get_singleton()->texture_clear(p_render_buffers->get_texture_slice(RB_SCOPE_GI, RB_TEX_REFLECTION, v, 0), Color(0, 0, 0, 0), 0, 1, 0, 1);
	}
}

void OSCGIRenderer::process_view(RenderDataRD *p_render_data, const RID *p_normal_roughness_slices, const RenderGIRaytracingSceneRD *p_raytracing) {
	RenderSceneBuffersRD *rb = p_render_data->render_buffers.ptr();
	ERR_FAIL_NULL(rb);
	Ref<ViewData> data = rb->get_custom_data(VIEW_DATA_NAME);
	ERR_FAIL_COND(data.is_null());
	const uint32_t view_count = p_render_data->scene_data->view_count;

	_ensure_gi_textures(rb);
	if (p_raytracing == nullptr || !_ensure_shaders()) {
		_clear_gi_textures(rb, view_count);
		return;
	}

	gpu_scene.sync(island_cache);
	gpu_scene.update_geometry_map(*p_raytracing);
	if (!gpu_scene.is_valid()) {
		_clear_gi_textures(rb, view_count);
		return;
	}

	RD *rd = RD::get_singleton();
	rd->draw_command_begin_label("OSC-GI Visibility");
	const RID shader = visibility_shader->version_get_shader(visibility_shader_version, 0);
	const RID nearest_sampler = RendererRD::MaterialStorage::get_singleton()->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	const Size2i gi_size = rb->get_internal_size();
	Projection correction;
	correction.set_depth_correction(true);

	RD::ComputeListID list = rd->compute_list_begin();
	rd->compute_list_bind_compute_pipeline(list, visibility_pipeline);
	for (uint32_t v = 0; v < view_count; v++) {
		struct PushConstant {
			float inv_projection[16];
			float view_to_world[12];
			int32_t gi_size[2];
			uint32_t mode;
			float pad;
		} push = {};
		static_assert(sizeof(PushConstant) == 128, "OSC-GI visibility push constant must match the shader.");
		RendererRD::MaterialStorage::store_camera((correction * p_render_data->scene_data->view_projection[v]).inverse(), push.inv_projection);
		const Transform3D &cam = p_render_data->scene_data->cam_transform;
		for (int r = 0; r < 3; r++) {
			push.view_to_world[r * 4 + 0] = cam.basis.rows[r][0];
			push.view_to_world[r * 4 + 1] = cam.basis.rows[r][1];
			push.view_to_world[r * 4 + 2] = cam.basis.rows[r][2];
			push.view_to_world[r * 4 + 3] = cam.origin[r];
		}
		push.gi_size[0] = gi_size.x;
		push.gi_size[1] = gi_size.y;
		push.mode = data->settings.debug_view;

		RD::Uniform u_depth(RD::UNIFORM_TYPE_TEXTURE, 0, rb->get_depth_texture(v));
		RD::Uniform u_sampler(RD::UNIFORM_TYPE_SAMPLER, 1, nearest_sampler);
		RD::Uniform u_tlas(RD::UNIFORM_TYPE_ACCELERATION_STRUCTURE, 2, p_raytracing->tlas);
		RD::Uniform u_map(RD::UNIFORM_TYPE_STORAGE_BUFFER, 3, gpu_scene.get_geometry_map_buffer());
		RD::Uniform u_surfaces(RD::UNIFORM_TYPE_STORAGE_BUFFER, 4, gpu_scene.get_surfaces_buffer());
		RD::Uniform u_triangles(RD::UNIFORM_TYPE_STORAGE_BUFFER, 5, gpu_scene.get_triangles_buffer());
		RD::Uniform u_ambient(RD::UNIFORM_TYPE_IMAGE, 6, rb->get_texture_slice(RB_SCOPE_GI, RB_TEX_AMBIENT, v, 0));
		RD::Uniform u_reflection(RD::UNIFORM_TYPE_IMAGE, 7, rb->get_texture_slice(RB_SCOPE_GI, RB_TEX_REFLECTION, v, 0));
		rd->compute_list_bind_uniform_set(list, UniformSetCacheRD::get_singleton()->get_cache(shader, 0, u_depth, u_sampler, u_tlas, u_map, u_surfaces, u_triangles, u_ambient, u_reflection), 0);
		rd->compute_list_set_push_constant(list, &push, sizeof(push));
		rd->compute_list_dispatch_threads(list, gi_size.x, gi_size.y, 1);
	}
	rd->compute_list_end();
	rd->draw_command_end_label();
}

void OSCGIRenderer::free_resources() {
	gpu_scene.clear();
	island_cache.clear();
	if (visibility_shader != nullptr) {
		if (RD::get_singleton() != nullptr) {
			// The pipeline is freed with the shader version.
			visibility_shader->version_free(visibility_shader_version);
			memdelete(visibility_shader);
		}
		visibility_shader = nullptr;
	}
	visibility_shader_version = RID();
	visibility_pipeline = RID();
	shaders_ready = false;
}

OSCGIRenderer::~OSCGIRenderer() {
	free_resources();
}

#endif // RD_ENABLED
