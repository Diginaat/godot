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

	// OSC-GI provides this view's indirect light (or a debug view of it).
	return capabilities.raytracing_pipeline;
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
	// No scene to trace (no ray tracing, a mirror pass, or a view whose
	// ray tracing state has no geometry yet): no indirect light this frame.
	if (p_raytracing == nullptr || p_raytracing->tlas.is_null() || p_raytracing->geometry_buffer.is_null() || p_raytracing->material_buffer.is_null()) {
		_clear_gi_textures(rb, view_count);
		return;
	}

	// The pool is sized by the memory budget; a budget change recreates it
	// (the caches restart, which is acceptable for a settings change).
	const uint32_t budget_mib = data->settings.cache_memory_budget_mib;
	if (!cache.is_initialized() || budget_mib != cache_budget_mib) {
		cache_budget_mib = budget_mib;
		if (!cache.initialize(uint64_t(budget_mib) * 1024 * 1024)) {
			_clear_gi_textures(rb, view_count);
			return;
		}
	}

	gpu_scene.sync(island_cache);
	gpu_scene.update_geometry_map(*p_raytracing, frame);
	if (frame % STATISTICS_LOG_INTERVAL_FRAMES == 0) {
		print_verbose(vformat("OSC-GI scene: %d of %d geometries cached, %d instance surfaces moved, %d slots.", gpu_scene.get_mapped_geometry_count(), p_raytracing->geometry_count, gpu_scene.get_moved_slot_count(), gpu_scene.get_slot_count()));
	}
	if (!gpu_scene.is_valid()) {
		_clear_gi_textures(rb, view_count);
		return;
	}
	cache.process(p_render_data, rb, p_normal_roughness_slices, *p_raytracing, gpu_scene, data->settings, frame);
}

void OSCGIRenderer::free_resources() {
	cache.free();
	cache_budget_mib = 0;
	gpu_scene.clear();
	island_cache.clear();
}

OSCGIRenderer::~OSCGIRenderer() {
	free_resources();
}

#endif // RD_ENABLED
