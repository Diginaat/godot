/**************************************************************************/
/*  osc_gi_renderer.h                                                     */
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

#include "../core/osc_gi_capabilities.h"
#include "../core/osc_gi_settings.h"
#include "osc_gi_island_cache.h"

#include "servers/rendering/renderer_rd/render_gi_provider_rd.h"
#include "servers/rendering/renderer_rd/storage_rd/render_buffer_custom_data_rd.h"

// OSC-GI's entry point in the renderer: the registered GI provider.
//
// Phase 1b: decides per view whether OSC-GI is on (project setting,
// Environment.osc_gi_enabled, device support), keeps per-view state for
// the views where it is on and frees it where it is off. It does not take
// the view's indirect light yet (begin_view() returns false), so the
// other GI methods keep working; Phase 4 makes it return true once it
// writes the GI buffers.
//
// Threading: every method runs on the render thread. The statistics are
// written there and only read for logs and tests.
class OSCGIRenderer : public RenderGIProviderRD {
public:
	// Per-view state, kept in the view's RenderSceneBuffersRD so it is
	// freed with the view. GPU resources of a view will live here.
	class ViewData : public RenderBufferCustomDataRD {
		GDCLASS(ViewData, RenderBufferCustomDataRD)

	public:
		OSCGISettings::Values settings;
		uint64_t frames_prepared = 0;

		virtual void configure(RenderSceneBuffersRD *p_render_buffers) override {}
		virtual void free_data() override {}
	};

	struct Statistics {
		uint64_t views_created = 0;
		uint64_t views_freed = 0;
		uint64_t frames_prepared = 0;
	};

	static constexpr const char *VIEW_DATA_NAME = "osc_gi";

	// Visible instances looked at per frame to request their islands. A
	// rotating window, so a scene of 100k instances costs the same per frame
	// as one of 4k; a new mesh is found within a few frames.
	static constexpr uint32_t INSTANCES_SCANNED_PER_FRAME = 4096;
	static constexpr uint32_t STATISTICS_LOG_INTERVAL_FRAMES = 120;
	// Frames without any OSC-GI view before the island cache is cleared.
	static constexpr uint32_t RELEASE_AFTER_FRAMES = 60;

private:
	OSCGICapabilities capabilities;
	bool capabilities_known = false;
	Statistics statistics;

	OSCGIIslandCache island_cache;
	uint32_t frame = 0;
	uint32_t last_cache_update_frame = UINT32_MAX;
	uint32_t scan_cursor = 0;
	uint32_t last_logged_ready = UINT32_MAX;
	uint32_t last_enabled_frame = 0;

	bool _is_enabled_for(const RenderDataRD *p_render_data);
	void _free_view(RenderSceneBuffersRD *p_render_buffers);
	void _request_visible_islands(const RenderDataRD *p_render_data);

public:
	virtual bool begin_view(RenderDataRD *p_render_data) override;
	virtual void process_view(RenderDataRD *p_render_data, const RID *p_normal_roughness_slices) override;

	const Statistics &get_statistics() const { return statistics; }
	const OSCGIIslandCache &get_island_cache() const { return island_cache; }
};

#endif // RD_ENABLED
