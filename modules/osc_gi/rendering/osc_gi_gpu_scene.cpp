/**************************************************************************/
/*  osc_gi_gpu_scene.cpp                                                  */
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

#include "osc_gi_gpu_scene.h"

#include "servers/rendering/rendering_device.h"

void OSCGIGPUScene::_free_buffers() {
	RenderingDevice *rd = RenderingDevice::get_singleton();
	for (RID *buffer : { &surfaces_buffer, &triangles_buffer }) {
		if (buffer->is_valid()) {
			if (rd) {
				rd->free_rid(*buffer);
			}
			*buffer = RID();
		}
	}
}

void OSCGIGPUScene::sync(const OSCGIIslandCache &p_cache) {
	if (p_cache.get_version() == uploaded_version && is_valid()) {
		return;
	}
	uploaded_version = p_cache.get_version();

	LocalVector<OSCGIIslandCache::ReadySurface> ready;
	p_cache.get_ready_surfaces(ready);

	LocalVector<SurfaceRecord> surfaces;
	LocalVector<TriangleRecord> triangles;
	record_by_surface.clear();
	island_count = 0;
	for (const OSCGIIslandCache::ReadySurface &r : ready) {
		const OSCGISurfaceIslands &islands = *r.islands;
		SurfaceRecord record;
		record.first_triangle = triangles.size();
		record.triangle_count = islands.triangle_island.size();
		record.first_island = island_count;
		record.island_count = islands.islands.size();
		island_count += record.island_count;
		for (uint32_t t = 0; t < record.triangle_count; t++) {
			TriangleRecord tr;
			tr.island = islands.triangle_island[t];
			const Vector2 *c = islands.triangle_coords.ptr() + t * 3;
			tr.corner0[0] = c[0].x;
			tr.corner0[1] = c[0].y;
			tr.corner1[0] = c[1].x;
			tr.corner1[1] = c[1].y;
			tr.corner2[0] = c[2].x;
			tr.corner2[1] = c[2].y;
			triangles.push_back(tr);
		}
		record_by_surface.insert(SurfaceKey{ r.mesh, r.surface }, surfaces.size());
		surfaces.push_back(record);
	}
	surface_count = surfaces.size();
	triangle_count = triangles.size();

	// Storage buffers cannot be empty.
	if (surfaces.is_empty()) {
		surfaces.push_back(SurfaceRecord());
	}
	if (triangles.is_empty()) {
		triangles.push_back(TriangleRecord());
	}
	_free_buffers();
	RenderingDevice *rd = RenderingDevice::get_singleton();
	surfaces_buffer = rd->storage_buffer_create(surfaces.size() * sizeof(SurfaceRecord), Span<uint8_t>(reinterpret_cast<const uint8_t *>(surfaces.ptr()), surfaces.size() * sizeof(SurfaceRecord)));
	triangles_buffer = rd->storage_buffer_create(triangles.size() * sizeof(TriangleRecord), Span<uint8_t>(reinterpret_cast<const uint8_t *>(triangles.ptr()), triangles.size() * sizeof(TriangleRecord)));
}

void OSCGIGPUScene::update_geometry_map(const RenderGIRaytracingSceneRD &p_scene) {
	const uint32_t count = MAX(p_scene.geometry_count, 1u);
	geometry_map.resize(count);
	mapped_geometry_count = 0;
	for (uint32_t i = 0; i < count; i++) {
		geometry_map[i] = INVALID;
	}
	if (p_scene.geometry_sources != nullptr) {
		const LocalVector<RenderGIRaytracingSceneRD::GeometrySource> &sources = *p_scene.geometry_sources;
		for (uint32_t i = 0; i < sources.size() && i < count; i++) {
			if (sources[i].instance_serial == 0) {
				continue;
			}
			const uint32_t *record = record_by_surface.getptr(SurfaceKey{ sources[i].mesh, sources[i].surface });
			if (record != nullptr) {
				geometry_map[i] = *record;
				mapped_geometry_count++;
			}
		}
	}

	RenderingDevice *rd = RenderingDevice::get_singleton();
	if (geometry_map_buffer.is_null() || geometry_map_capacity < count) {
		if (geometry_map_buffer.is_valid()) {
			rd->free_rid(geometry_map_buffer);
		}
		// Grow by half again, so a growing scene does not reallocate every frame.
		geometry_map_capacity = MAX(count + count / 2, 64u);
		geometry_map_buffer = rd->storage_buffer_create(geometry_map_capacity * sizeof(uint32_t));
	}
	rd->buffer_update(geometry_map_buffer, 0, count * sizeof(uint32_t), geometry_map.ptr());
}

uint64_t OSCGIGPUScene::get_memory_bytes() const {
	return uint64_t(MAX(surface_count, 1u)) * sizeof(SurfaceRecord) + uint64_t(MAX(triangle_count, 1u)) * sizeof(TriangleRecord) + uint64_t(geometry_map_capacity) * sizeof(uint32_t);
}

void OSCGIGPUScene::clear() {
	_free_buffers();
	if (geometry_map_buffer.is_valid()) {
		if (RenderingDevice::get_singleton()) {
			RenderingDevice::get_singleton()->free_rid(geometry_map_buffer);
		}
		geometry_map_buffer = RID();
	}
	geometry_map_capacity = 0;
	uploaded_version = UINT64_MAX;
	record_by_surface.clear();
	surface_count = 0;
	triangle_count = 0;
	island_count = 0;
}

OSCGIGPUScene::~OSCGIGPUScene() {
	clear();
}

#endif // RD_ENABLED
