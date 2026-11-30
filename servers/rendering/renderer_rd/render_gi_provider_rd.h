/**************************************************************************/
/*  render_gi_provider_rd.h                                               */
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

#include "core/templates/rid.h"

class RenderDataRD;

// A global illumination method that lives outside the renderer (in a
// module) and plugs into Forward+'s GI slot: after the depth prepass, it
// fills the GI ambient and reflection buffers that the opaque pass mixes
// with each pixel's material, as SDFGI, VoxelGI and DDGI do.
//
// At most one provider is registered. Registration happens at module
// initialization, before the first frame; the renderer only reads the
// pointer on the render thread, so no lock is needed. A provider that
// does not take a view costs that view nothing beyond begin_view().
//
// Fork-specific (OSC-GI, modules/osc_gi). See CUSTOM_BUILD.md.
class RenderGIProviderRD {
	static RenderGIProviderRD *registered;

public:
	static void register_provider(RenderGIProviderRD *p_provider);
	static void unregister_provider(RenderGIProviderRD *p_provider);
	static RenderGIProviderRD *get_registered() { return registered; }

	virtual ~RenderGIProviderRD() {}

	// Called once per view on the render thread, before the depth prepass,
	// when the view has render buffers and is not drawn unshaded. Returns
	// true when the provider supplies this view's indirect light: SDFGI,
	// VoxelGI and DDGI are then skipped, the prepass writes normals and
	// roughness, and process_view() is called. A provider that returns
	// false must not keep per-view GPU resources for the view (free them
	// here when the provider was turned off).
	virtual bool begin_view(RenderDataRD *p_render_data) = 0;

	// After the depth prepass, only when begin_view() returned true. Must
	// write every pixel of the GI ambient buffer (alpha is coverage) and
	// reflection buffer of each view slice.
	virtual void process_view(RenderDataRD *p_render_data, const RID *p_normal_roughness_slices) = 0;

	// Before upscaling, only when begin_view() returned true.
	virtual void debug_draw_view(RenderDataRD *p_render_data) {}
};
