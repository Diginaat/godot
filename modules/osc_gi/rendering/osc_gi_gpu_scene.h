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
// - islands: per island of those surfaces, its mip 0 size and min mip;
// - geometry map: per RenderRaytracing geometry index (the TLAS instance
//   custom index), the surface record (or INVALID), the instance surface
//   slot (part of the cache key: lighting is per instance) and the world
//   scale.
//
// Instance surface slots: one per (instance serial, surface) seen in the
// TLAS, at most MAX_SLOTS. A slot unseen for SLOT_RELEASE_FRAMES is freed;
// it is reused only after that, longer than the cache lifetime, so no block
// keyed by the old instance survives to be found by the new one.
//
// The surface and triangle buffers are rebuilt when the island cache's set
// of ready surfaces changes (OSCGIIslandCache::get_version()), which happens
// while a level loads, not per frame. The geometry map is rewritten each
// frame from the view's TLAS order (a few KiB).
//
// Moved slots: one bit per instance surface slot, set for the instances
// whose transform changed this frame. The cache keeps an entry's place on
// its island when the instance moves (islands are in mesh space), but its
// light and, for secondary entries, its world sample point are stale; the
// eviction pass shortens their history and drops the sample point.
class OSCGIGPUScene {
public:
	struct SurfaceRecord {
		uint32_t first_triangle = 0;
		uint32_t triangle_count = 0;
		uint32_t first_island = 0; // Global index of the surface's first island.
		float texel_size = 0.0; // Mip 0 entry size in mesh units.
	};

	struct IslandRecord {
		uint32_t size_x = 0;
		uint32_t size_y = 0;
		uint32_t min_mip = 0;
		uint32_t pad = 0;
	};
	static_assert(sizeof(IslandRecord) == 16, "IslandRecord must match std430 in the shaders.");

	struct GeometryMapEntry {
		uint32_t surface_record = 0xFFFFFFFFu;
		uint32_t slot = 0;
		float world_scale = 1.0;
		uint32_t pad = 0;
	};
	static_assert(sizeof(GeometryMapEntry) == 16, "GeometryMapEntry must match std430 in the shaders.");

	static constexpr uint32_t MAX_SLOTS = 1u << 19; // Slot bits of the GPU cache key.
	static constexpr uint32_t SLOT_RELEASE_FRAMES = 256;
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

	struct SlotKey {
		uint64_t serial = 0;
		uint32_t surface = 0;
		bool operator==(const SlotKey &p_other) const { return serial == p_other.serial && surface == p_other.surface; }
	};
	struct SlotKeyHasher {
		static uint32_t hash(const SlotKey &p_key) { return hash_murmur3_one_64(p_key.serial, hash_murmur3_one_32(p_key.surface)); }
	};

	RID surfaces_buffer;
	RID triangles_buffer;
	RID islands_buffer;
	RID geometry_map_buffer;
	uint32_t geometry_map_capacity = 0;
	RID moved_slots_buffer;
	LocalVector<uint32_t> moved_slot_bits; // MAX_SLOTS / 32 words.
	LocalVector<uint32_t> moved_slots; // Slots set in moved_slot_bits.
	bool moved_slots_dirty = false;
	uint32_t moved_slot_count = 0;
	uint64_t uploaded_version = UINT64_MAX;
	HashMap<SurfaceKey, uint32_t, SurfaceKeyHasher> record_by_surface;
	LocalVector<GeometryMapEntry> geometry_map;

	HashMap<SlotKey, uint32_t, SlotKeyHasher> slot_by_key;
	LocalVector<SlotKey> key_by_slot;
	LocalVector<uint32_t> slot_last_seen;
	LocalVector<uint32_t> free_slots; // Released, with release frame in slot_last_seen.
	uint32_t slot_sweep_cursor = 0;

	uint32_t _get_slot(const SlotKey &p_key, uint32_t p_frame);
	void _sweep_slots(uint32_t p_frame);

	uint32_t surface_count = 0;
	uint32_t triangle_count = 0;
	uint32_t island_count = 0;
	uint32_t mapped_geometry_count = 0;

	void _free_buffers();

public:
	// Uploads the ready islands when they changed since the last call.
	void sync(const OSCGIIslandCache &p_cache);

	// Writes this frame's geometry map from the view's ray tracing scene.
	void update_geometry_map(const RenderGIRaytracingSceneRD &p_scene, uint32_t p_frame);

	bool is_valid() const { return surfaces_buffer.is_valid() && triangles_buffer.is_valid() && islands_buffer.is_valid() && geometry_map_buffer.is_valid(); }
	RID get_surfaces_buffer() const { return surfaces_buffer; }
	RID get_triangles_buffer() const { return triangles_buffer; }
	RID get_islands_buffer() const { return islands_buffer; }
	uint32_t get_slot_count() const { return slot_by_key.size(); }
	RID get_geometry_map_buffer() const { return geometry_map_buffer; }
	RID get_moved_slots_buffer() const { return moved_slots_buffer; }
	uint32_t get_moved_slot_count() const { return moved_slot_count; } // Instance surfaces moved this frame.

	uint32_t get_surface_count() const { return surface_count; }
	uint32_t get_triangle_count() const { return triangle_count; }
	uint32_t get_mapped_geometry_count() const { return mapped_geometry_count; } // Geometries of this frame that have islands.
	uint64_t get_memory_bytes() const;

	void clear();
	~OSCGIGPUScene();
};

#endif // RD_ENABLED
