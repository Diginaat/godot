/**************************************************************************/
/*  osc_gi_island_cache.h                                                 */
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

#include "../geometry/surface_islands.h"

#include "core/math/aabb.h"
#include "core/object/worker_thread_pool.h"
#include "core/templates/hash_map.h"
#include "core/templates/hashfuncs.h"
#include "core/templates/rid.h"

// Surface islands of the meshes OSC-GI sees, built in the background.
//
// A surface goes through: reading (its vertex and index buffers are copied
// back from the GPU with RenderingDevice::buffer_get_data_async(), no
// stall), building (OSCGISurfaceIslandBuilder on a WorkerThreadPool
// thread), then ready or failed. Islands depend only on the mesh, so every
// instance of a mesh shares one entry.
//
// Invalidation: an entry is rebuilt when the surface's
// rt_invalidation_counter changes (geometry edited), dropped when its mesh
// is freed, and dropped when unused for UNUSED_LIFETIME_FRAMES.
//
// Threading: every method runs on the render thread, and the readback
// callbacks also arrive there. Worker tasks only touch their own job; the
// result is moved into the entry on the render thread after the task has
// completed. Starts are budgeted per frame so loading a level does not
// spike one frame.
class OSCGIIslandCache {
public:
	enum State {
		STATE_READING,
		STATE_BUILDING,
		STATE_READY,
		STATE_FAILED,
	};

	struct Statistics {
		uint32_t reading = 0;
		uint32_t building = 0;
		uint32_t ready = 0;
		uint32_t failed = 0;
		uint64_t islands = 0;
		uint64_t triangles = 0;
		uint64_t memory_bytes = 0; // CPU memory of the ready islands.
		uint64_t builds_finished = 0;
		uint64_t entries_dropped = 0;
	};

	static constexpr uint32_t UNUSED_LIFETIME_FRAMES = 600;
	static constexpr uint32_t MAX_READBACKS_PER_FRAME = 8;
	static constexpr uint32_t MAX_CONCURRENT_BUILDS = 4;

private:
	struct BuildJob {
		Vector<Vector3> positions;
		Vector<int> indices;
		OSCGIIslandBuildParams params;
		OSCGISurfaceIslands result;
		Error error = OK;
	};

	struct Entry {
		uint64_t id = 0; // Unique per request, so a late readback for a dropped entry is ignored.
		RID mesh;
		uint32_t surface = 0;
		State state = STATE_READING;
		uint32_t invalidation_counter = 0;
		uint32_t last_used_frame = 0;

		// What the readback needs to decode the buffers.
		uint64_t format = 0;
		AABB aabb;
		uint32_t vertex_count = 0;
		uint32_t index_count = 0;
		Vector<uint8_t> vertex_bytes;
		Vector<uint8_t> index_bytes;
		bool vertex_received = false;
		bool index_received = false;

		BuildJob *job = nullptr;
		WorkerThreadPool::TaskID task = WorkerThreadPool::INVALID_TASK_ID;
		OSCGISurfaceIslands islands;
		String failure;
	};

	struct SurfaceKey {
		RID mesh;
		uint32_t surface = 0;
		bool operator==(const SurfaceKey &p_other) const { return mesh == p_other.mesh && surface == p_other.surface; }
	};
	struct SurfaceKeyHasher {
		static uint32_t hash(const SurfaceKey &p_key) { return hash_murmur3_one_64(p_key.mesh.get_id(), hash_murmur3_one_32(p_key.surface)); }
	};

	static OSCGIIslandCache *singleton; // For the readback callbacks.

	HashMap<SurfaceKey, Entry *, SurfaceKeyHasher> entries;
	HashMap<uint64_t, Entry *> entries_by_id;
	uint64_t next_id = 1;
	uint32_t readbacks_this_frame = 0;
	uint32_t builds_running = 0;
	uint64_t version = 0;
	Statistics statistics;

	static void _build_task(void *p_job);
	static void _vertex_data_received(const Vector<uint8_t> &p_data, uint64_t p_id);
	static void _index_data_received(const Vector<uint8_t> &p_data, uint64_t p_id);

	bool _start_reading(Entry *p_entry, void *p_surface);
	void _start_build(Entry *p_entry);
	void _finish_build(Entry *p_entry);
	void _drop(const SurfaceKey &p_key);
	void _fail(Entry *p_entry, const String &p_reason);

public:
	// The islands of a mesh surface, or null while they are not ready
	// (reading, building, failed, or not started because of the per-frame
	// budget; it will be asked again). Marks the entry used.
	const OSCGISurfaceIslands *request(RID p_mesh, uint32_t p_surface, uint32_t p_frame);

	// Once per frame before the requests: collects finished builds, drops
	// entries of freed meshes and long unused ones, resets the budgets.
	void update(uint32_t p_frame);

	const Statistics &get_statistics() const { return statistics; }

	// Changes whenever the set of ready surfaces changes (a build finished,
	// a ready entry was dropped), so GPU copies know when to refresh.
	uint64_t get_version() const { return version; }

	struct ReadySurface {
		RID mesh;
		uint32_t surface = 0;
		const OSCGISurfaceIslands *islands = nullptr;
	};
	// The ready surfaces, valid until the next update() or request().
	void get_ready_surfaces(LocalVector<ReadySurface> &r_surfaces) const;

	// Drops everything (OSC-GI was turned off in every view).
	void clear();
	bool is_empty() const { return entries.is_empty(); }

	OSCGIIslandCache();
	~OSCGIIslandCache();
};

#endif // RD_ENABLED
