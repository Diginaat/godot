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

#include "core/templates/local_vector.h"
#include "core/templates/rid.h"

class RenderDataRD;

// The ray tracing scene of a view, as the renderer built it for this frame
// (RenderRaytracing::build_tlas()). Valid only during process_view().
struct RenderGIRaytracingSceneRD {
	// Where a TLAS instance came from. The TLAS instance custom index (the
	// hit's gl_InstanceCustomIndexEXT) indexes geometry_sources and the
	// geometry buffer alike.
	struct GeometrySource {
		uint64_t instance_serial = 0; // RenderGeometryInstanceBase::serial; 0 for procedural and MultiMesh geometry.
		RID mesh;
		uint32_t surface = 0;
		float world_scale = 1.0; // Largest axis scale of the instance transform (mesh units to world units).
		bool moved = false; // The instance transform changed this frame or the one before.
	};

	RID tlas;
	RID geometry_buffer; // RT_GeometryData per TLAS instance (render_raytracing.h).
	RID material_buffer; // RT_MaterialData per TLAS instance.
	RID light_buffer; // RT_LightData.
	uint32_t geometry_count = 0;
	const LocalVector<GeometrySource> *geometry_sources = nullptr;

	// The scene's lights in RenderRaytracing's RT_LightData layout (80 bytes
	// each), gathered for this view.
	const void *lights = nullptr;
	uint32_t light_count = 0;
	uint32_t light_stride = 0;

	// The environment sky's radiance as a 2D octahedral map (null without a
	// sky background), and its border (uv = oct * (1 - 2 border) + border).
	RID sky_radiance;
	float sky_border = 0.0;

	// Emissive surfaces sampled as lights (RenderRaytracing's
	// RT_EmissiveMeshData, 96 bytes each), as the path tracer samples them.
	RID emissive_mesh_buffer;
	uint32_t emissive_mesh_count = 0;

	// The material textures RT_MaterialData's *_texture_idx index (the
	// path tracer's bindless set 1), and a number that changes whenever an
	// index gets a different texture. Null when there are none.
	const LocalVector<RID> *material_textures = nullptr;
	uint64_t material_textures_version = 0;
	// TLAS instances without the force-opaque flag (alpha-tested materials).
	// With none, rays can be traced opaque, which is faster.
	uint32_t non_opaque_instance_count = 0;
};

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
	// reflection buffer of each view slice. p_raytracing is the view's ray
	// tracing scene, or null when the renderer could not build one (no ray
	// tracing support, or a mirror pass).
	virtual void process_view(RenderDataRD *p_render_data, const RID *p_normal_roughness_slices, const RenderGIRaytracingSceneRD *p_raytracing) = 0;

	// Before upscaling, only when begin_view() returned true.
	virtual void debug_draw_view(RenderDataRD *p_render_data) {}

	// The renderer is shutting down: free every RenderingDevice resource
	// now, while the device still exists. The provider may be asked for
	// views again only after a new renderer starts.
	virtual void free_resources() {}
};
