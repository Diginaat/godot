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
#include "servers/rendering/renderer_rd/renderer_scene_render_rd.h"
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
		return false;
	}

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

	// Not taking the view's indirect light yet: nothing writes the GI
	// buffers before Phase 4 (docs/ROADMAP.md).
	return false;
}

void OSCGIRenderer::process_view(RenderDataRD *p_render_data, const RID *p_normal_roughness_slices) {
	// Unreachable while begin_view() returns false.
	ERR_FAIL_MSG("OSC-GI does not render indirect light yet.");
}

#endif // RD_ENABLED
