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
	for (RID *buffer : { &surfaces_buffer, &triangles_buffer, &islands_buffer }) {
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
	LocalVector<IslandRecord> island_records;
	record_by_surface.clear();
	island_count = 0;
	for (const OSCGIIslandCache::ReadySurface &r : ready) {
		const OSCGISurfaceIslands &islands = *r.islands;
		SurfaceRecord record;
		record.first_triangle = triangles.size();
		record.triangle_count = islands.triangle_island.size();
		record.first_island = island_count;
		record.texel_size = islands.texel_size;
		island_count += islands.islands.size();
		for (const OSCGISurfaceIslands::Island &island : islands.islands) {
			IslandRecord ir;
			ir.size_x = island.size_entries.x;
			ir.size_y = island.size_entries.y;
			ir.min_mip = island.min_mip;
			island_records.push_back(ir);
		}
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
	if (island_records.is_empty()) {
		island_records.push_back(IslandRecord());
	}
	_free_buffers();
	RenderingDevice *rd = RenderingDevice::get_singleton();
	surfaces_buffer = rd->storage_buffer_create(surfaces.size() * sizeof(SurfaceRecord), Span<uint8_t>(reinterpret_cast<const uint8_t *>(surfaces.ptr()), surfaces.size() * sizeof(SurfaceRecord)));
	triangles_buffer = rd->storage_buffer_create(triangles.size() * sizeof(TriangleRecord), Span<uint8_t>(reinterpret_cast<const uint8_t *>(triangles.ptr()), triangles.size() * sizeof(TriangleRecord)));
	islands_buffer = rd->storage_buffer_create(island_records.size() * sizeof(IslandRecord), Span<uint8_t>(reinterpret_cast<const uint8_t *>(island_records.ptr()), island_records.size() * sizeof(IslandRecord)));
}

uint32_t OSCGIGPUScene::_get_slot(const SlotKey &p_key, uint32_t p_frame) {
	if (const uint32_t *slot = slot_by_key.getptr(p_key)) {
		slot_last_seen[*slot] = p_frame;
		return *slot;
	}
	uint32_t slot;
	if (!free_slots.is_empty() && uint32_t(p_frame - slot_last_seen[free_slots[0]]) > SLOT_RELEASE_FRAMES) {
		// The oldest released slot (free_slots is in release order).
		slot = free_slots[0];
		free_slots.remove_at(0);
	} else if (key_by_slot.size() < MAX_SLOTS) {
		slot = key_by_slot.size();
		key_by_slot.push_back(SlotKey());
		slot_last_seen.push_back(0);
	} else {
		return INVALID;
	}
	key_by_slot[slot] = p_key;
	slot_last_seen[slot] = p_frame;
	slot_by_key.insert(p_key, slot);
	return slot;
}

void OSCGIGPUScene::_sweep_slots(uint32_t p_frame) {
	// A window of slots per frame: release those unseen for a while.
	const uint32_t count = MIN(key_by_slot.size(), 1024u);
	for (uint32_t n = 0; n < count; n++) {
		const uint32_t slot = (slot_sweep_cursor + n) % key_by_slot.size();
		const SlotKey &key = key_by_slot[slot];
		if (key.serial == 0 || uint32_t(p_frame - slot_last_seen[slot]) <= SLOT_RELEASE_FRAMES) {
			continue;
		}
		slot_by_key.erase(key);
		key_by_slot[slot] = SlotKey();
		slot_last_seen[slot] = p_frame; // Release frame.
		free_slots.push_back(slot);
	}
	if (!key_by_slot.is_empty()) {
		slot_sweep_cursor = (slot_sweep_cursor + count) % key_by_slot.size();
	}
}

void OSCGIGPUScene::update_geometry_map(const RenderGIRaytracingSceneRD &p_scene, uint32_t p_frame) {
	_sweep_slots(p_frame);
	const uint32_t count = MAX(p_scene.geometry_count, 1u);
	geometry_map.resize(count);
	mapped_geometry_count = 0;
	for (uint32_t i = 0; i < count; i++) {
		geometry_map[i] = GeometryMapEntry();
	}
	// Clear last frame's moved bits; upload when this frame's or last
	// frame's set is not empty.
	if (moved_slot_bits.is_empty()) {
		moved_slot_bits.resize(MAX_SLOTS / 32);
		memset(moved_slot_bits.ptr(), 0, moved_slot_bits.size() * sizeof(uint32_t));
	}
	moved_slots_dirty = !moved_slots.is_empty();
	for (uint32_t slot : moved_slots) {
		moved_slot_bits[slot >> 5] = 0;
	}
	moved_slots.clear();
	if (p_scene.geometry_sources != nullptr) {
		const LocalVector<RenderGIRaytracingSceneRD::GeometrySource> &sources = *p_scene.geometry_sources;
		for (uint32_t i = 0; i < sources.size() && i < count; i++) {
			if (sources[i].instance_serial == 0) {
				continue;
			}
			const uint32_t *record = record_by_surface.getptr(SurfaceKey{ sources[i].mesh, sources[i].surface });
			if (record == nullptr) {
				continue;
			}
			const uint32_t slot = _get_slot(SlotKey{ sources[i].instance_serial, sources[i].surface }, p_frame);
			if (slot == INVALID) {
				continue;
			}
			geometry_map[i].surface_record = *record;
			geometry_map[i].slot = slot;
			geometry_map[i].world_scale = sources[i].world_scale;
			if (sources[i].moved && (moved_slot_bits[slot >> 5] & (1u << (slot & 31u))) == 0) {
				moved_slot_bits[slot >> 5] |= 1u << (slot & 31u);
				moved_slots.push_back(slot);
			}
			mapped_geometry_count++;
		}
	}

	RenderingDevice *rd = RenderingDevice::get_singleton();
	if (geometry_map_buffer.is_null() || geometry_map_capacity < count) {
		if (geometry_map_buffer.is_valid()) {
			rd->free_rid(geometry_map_buffer);
		}
		// Grow by half again, so a growing scene does not reallocate every frame.
		geometry_map_capacity = MAX(count + count / 2, 64u);
		geometry_map_buffer = rd->storage_buffer_create(geometry_map_capacity * sizeof(GeometryMapEntry));
	}
	rd->buffer_update(geometry_map_buffer, 0, count * sizeof(GeometryMapEntry), geometry_map.ptr());

	moved_slot_count = moved_slots.size();
	if (moved_slots_buffer.is_null()) {
		moved_slots_buffer = rd->storage_buffer_create(moved_slot_bits.size() * sizeof(uint32_t), moved_slot_bits.to_byte_array());
	} else if (moved_slots_dirty || !moved_slots.is_empty()) {
		rd->buffer_update(moved_slots_buffer, 0, moved_slot_bits.size() * sizeof(uint32_t), moved_slot_bits.ptr());
	}
}

uint64_t OSCGIGPUScene::get_memory_bytes() const {
	return uint64_t(MAX(surface_count, 1u)) * sizeof(SurfaceRecord) + uint64_t(MAX(triangle_count, 1u)) * sizeof(TriangleRecord) + uint64_t(MAX(island_count, 1u)) * sizeof(IslandRecord) + uint64_t(geometry_map_capacity) * sizeof(GeometryMapEntry) + (moved_slots_buffer.is_valid() ? uint64_t(MAX_SLOTS / 8) : 0);
}

void OSCGIGPUScene::clear() {
	_free_buffers();
	if (geometry_map_buffer.is_valid()) {
		if (RenderingDevice::get_singleton()) {
			RenderingDevice::get_singleton()->free_rid(geometry_map_buffer);
		}
		geometry_map_buffer = RID();
	}
	if (moved_slots_buffer.is_valid()) {
		if (RenderingDevice::get_singleton()) {
			RenderingDevice::get_singleton()->free_rid(moved_slots_buffer);
		}
		moved_slots_buffer = RID();
	}
	moved_slot_bits.clear();
	moved_slots.clear();
	moved_slot_count = 0;
	geometry_map_capacity = 0;
	uploaded_version = UINT64_MAX;
	record_by_surface.clear();
	slot_by_key.clear();
	key_by_slot.clear();
	slot_last_seen.clear();
	free_slots.clear();
	slot_sweep_cursor = 0;
	surface_count = 0;
	triangle_count = 0;
	island_count = 0;
}

OSCGIGPUScene::~OSCGIGPUScene() {
	clear();
}

#endif // RD_ENABLED
