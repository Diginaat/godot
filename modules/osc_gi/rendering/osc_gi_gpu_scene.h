/**************************************************************************/
/*  osc_gi_gpu_scene.h                                                    */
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

#include "osc_gi_island_cache.h"

#include "servers/rendering/renderer_rd/render_gi_provider_rd.h"

// The islands on the GPU, and the map from ray tracing geometry to them.
//
// Layout (std430, mirrored in shaders/osc_gi_visibility.glsl):
// - surfaces: one SurfaceRecord per ready mesh surface;
// - triangles: one TriangleRecord per triangle of those surfaces, in index
//   buffer order, so a hit's primitive index finds its record directly;
// - geometry map: per RenderRaytracing geometry index (the TLAS instance
//   custom index), the surface record, or INVALID.
//
// The surface and triangle buffers are rebuilt when the island cache's set
// of ready surfaces changes (OSCGIIslandCache::get_version()), which happens
// while a level loads, not per frame. The geometry map is rewritten each
// frame from the view's TLAS order (a few KiB).
class OSCGIGPUScene {
public:
	struct SurfaceRecord {
		uint32_t first_triangle = 0;
		uint32_t triangle_count = 0;
		uint32_t first_island = 0; // Global index of the surface's first island.
		uint32_t island_count = 0;
	};
	static_assert(sizeof(SurfaceRecord) == 16, "SurfaceRecord must match std430 in the shaders.");

	struct TriangleRecord {
		uint32_t island = 0; // Local to the surface; OSCGI::INVALID_ISLAND when rejected.
		uint32_t pad = 0;
		float corner0[2] = {};
		float corner1[2] = {};
		float corner2[2] = {};
	};
	static_assert(sizeof(TriangleRecord) == 32, "TriangleRecord must match std430 in the shaders.");

	static constexpr uint32_t INVALID = 0xFFFFFFFFu;

private:
	struct SurfaceKey {
		RID mesh;
		uint32_t surface = 0;
		bool operator==(const SurfaceKey &p_other) const { return mesh == p_other.mesh && surface == p_other.surface; }
	};
	struct SurfaceKeyHasher {
		static uint32_t hash(const SurfaceKey &p_key) { return hash_murmur3_one_64(p_key.mesh.get_id(), hash_murmur3_one_32(p_key.surface)); }
	};

	RID surfaces_buffer;
	RID triangles_buffer;
	RID geometry_map_buffer;
	uint32_t geometry_map_capacity = 0;
	uint64_t uploaded_version = UINT64_MAX;
	HashMap<SurfaceKey, uint32_t, SurfaceKeyHasher> record_by_surface;
	LocalVector<uint32_t> geometry_map;

	uint32_t surface_count = 0;
	uint32_t triangle_count = 0;
	uint32_t island_count = 0;
	uint32_t mapped_geometry_count = 0;

	void _free_buffers();

public:
	// Uploads the ready islands when they changed since the last call.
	void sync(const OSCGIIslandCache &p_cache);

	// Writes this frame's geometry map from the view's ray tracing scene.
	void update_geometry_map(const RenderGIRaytracingSceneRD &p_scene);

	bool is_valid() const { return surfaces_buffer.is_valid() && triangles_buffer.is_valid() && geometry_map_buffer.is_valid(); }
	RID get_surfaces_buffer() const { return surfaces_buffer; }
	RID get_triangles_buffer() const { return triangles_buffer; }
	RID get_geometry_map_buffer() const { return geometry_map_buffer; }

	uint32_t get_surface_count() const { return surface_count; }
	uint32_t get_triangle_count() const { return triangle_count; }
	uint32_t get_mapped_geometry_count() const { return mapped_geometry_count; } // Geometries of this frame that have islands.
	uint64_t get_memory_bytes() const;

	void clear();
	~OSCGIGPUScene();
};

#endif // RD_ENABLED
