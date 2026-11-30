/**************************************************************************/
/*  osc_gi_island_cache.cpp                                               */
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

#include "osc_gi_island_cache.h"

#include "../geometry/mesh_surface_data.h"

#include "core/object/callable_mp.h"
#include "servers/rendering/renderer_rd/storage_rd/mesh_storage.h"
#include "servers/rendering/rendering_device.h"

OSCGIIslandCache *OSCGIIslandCache::singleton = nullptr;

OSCGIIslandCache::OSCGIIslandCache() {
	ERR_FAIL_COND_MSG(singleton != nullptr, "Only one OSC-GI island cache may exist.");
	singleton = this;
}

void OSCGIIslandCache::clear() {
	LocalVector<SurfaceKey> keys;
	for (const KeyValue<SurfaceKey, Entry *> &E : entries) {
		keys.push_back(E.key);
	}
	for (const SurfaceKey &key : keys) {
		_drop(key);
	}
	statistics = Statistics();
}

OSCGIIslandCache::~OSCGIIslandCache() {
	clear();
	if (singleton == this) {
		singleton = nullptr;
	}
}

void OSCGIIslandCache::_build_task(void *p_job) {
	BuildJob *job = static_cast<BuildJob *>(p_job);
	job->error = OSCGISurfaceIslandBuilder::build(job->positions, job->indices, job->params, job->result);
	// The inputs are not needed once built; free them on the worker.
	job->positions.clear();
	job->indices.clear();
}

void OSCGIIslandCache::_vertex_data_received(const Vector<uint8_t> &p_data, uint64_t p_id) {
	if (singleton == nullptr) {
		return;
	}
	Entry **found = singleton->entries_by_id.getptr(p_id);
	if (found == nullptr) {
		return; // Dropped while the copy was in flight.
	}
	if ((*found)->state != STATE_READING) {
		return; // Failed meanwhile; keep no bytes.
	}
	(*found)->vertex_bytes = p_data;
	(*found)->vertex_received = true;
}

void OSCGIIslandCache::_index_data_received(const Vector<uint8_t> &p_data, uint64_t p_id) {
	if (singleton == nullptr) {
		return;
	}
	Entry **found = singleton->entries_by_id.getptr(p_id);
	if (found == nullptr) {
		return;
	}
	(*found)->index_bytes = p_data;
	(*found)->index_received = true;
}

void OSCGIIslandCache::_fail(Entry *p_entry, const String &p_reason) {
	p_entry->state = STATE_FAILED;
	p_entry->failure = p_reason;
	p_entry->vertex_bytes.clear();
	p_entry->index_bytes.clear();
	print_verbose("OSC-GI: no islands for a mesh surface: " + p_reason);
}

bool OSCGIIslandCache::_start_reading(Entry *p_entry, void *p_surface) {
	RendererRD::MeshStorage *mesh_storage = RendererRD::MeshStorage::get_singleton();
	if (mesh_storage->mesh_surface_get_primitive(p_surface) != RSE::PRIMITIVE_TRIANGLES) {
		_fail(p_entry, "not a triangle list");
		return false;
	}
	p_entry->format = mesh_storage->mesh_surface_get_format(p_surface);
	if (p_entry->format & RSE::ARRAY_FLAG_USE_2D_VERTICES) {
		_fail(p_entry, "2D vertices");
		return false;
	}
	p_entry->aabb = mesh_storage->mesh_surface_get_aabb(p_surface);
	p_entry->vertex_count = mesh_storage->mesh_surface_get_vertex_count(p_surface);
	p_entry->index_count = mesh_storage->mesh_surface_get_index_count(p_surface);
	const RID vertex_buffer = mesh_storage->mesh_surface_get_vertex_buffer(p_surface);
	const RID index_buffer = mesh_storage->mesh_surface_get_index_buffer(p_surface);
	if (vertex_buffer.is_null() || p_entry->vertex_count == 0) {
		_fail(p_entry, "no vertex buffer");
		return false;
	}
	if (p_entry->index_count > 0 && index_buffer.is_null()) {
		_fail(p_entry, "indices are streamed (cluster LOD)");
		return false;
	}

	RenderingDevice *rd = RenderingDevice::get_singleton();
	const uint32_t position_bytes = p_entry->vertex_count * mesh_storage->mesh_surface_get_position_stride(p_surface);
	Error err = rd->buffer_get_data_async(vertex_buffer, callable_mp_static(&OSCGIIslandCache::_vertex_data_received).bind(p_entry->id), 0, position_bytes);
	if (err != OK) {
		_fail(p_entry, "vertex readback refused");
		return false;
	}
	if (p_entry->index_count > 0) {
		err = rd->buffer_get_data_async(index_buffer, callable_mp_static(&OSCGIIslandCache::_index_data_received).bind(p_entry->id));
		if (err != OK) {
			_fail(p_entry, "index readback refused");
			return false;
		}
	} else {
		p_entry->index_received = true; // Not indexed.
	}
	p_entry->state = STATE_READING;
	return true;
}

void OSCGIIslandCache::_start_build(Entry *p_entry) {
	BuildJob *job = memnew(BuildJob);
	Error err = OSCGIMeshSurfaceData::decode_positions(p_entry->vertex_bytes, p_entry->vertex_count, p_entry->format, p_entry->aabb, job->positions);
	if (err == OK) {
		err = OSCGIMeshSurfaceData::decode_indices(p_entry->index_bytes, p_entry->index_count, job->indices);
	}
	p_entry->vertex_bytes.clear();
	p_entry->index_bytes.clear();
	if (err != OK) {
		memdelete(job);
		_fail(p_entry, "buffer contents not understood");
		return;
	}
	p_entry->job = job;
	p_entry->task = WorkerThreadPool::get_singleton()->add_native_task(&OSCGIIslandCache::_build_task, job, false, "OSC-GI surface islands");
	p_entry->state = STATE_BUILDING;
	builds_running++;
}

void OSCGIIslandCache::_finish_build(Entry *p_entry) {
	WorkerThreadPool::get_singleton()->wait_for_task_completion(p_entry->task);
	p_entry->task = WorkerThreadPool::INVALID_TASK_ID;
	builds_running--;
	BuildJob *job = p_entry->job;
	p_entry->job = nullptr;
	if (job->error != OK) {
		_fail(p_entry, "island builder refused the geometry");
	} else {
		p_entry->islands = job->result;
		p_entry->state = STATE_READY;
		statistics.builds_finished++;
		version++;
	}
	memdelete(job);
}

void OSCGIIslandCache::_drop(const SurfaceKey &p_key) {
	Entry **found = entries.getptr(p_key);
	if (found == nullptr) {
		return;
	}
	Entry *entry = *found;
	if (entry->task != WorkerThreadPool::INVALID_TASK_ID) {
		// The worker owns the job until it finishes.
		WorkerThreadPool::get_singleton()->wait_for_task_completion(entry->task);
		builds_running--;
	}
	if (entry->job != nullptr) {
		memdelete(entry->job);
	}
	if (entry->state == STATE_READY) {
		version++;
	}
	entries_by_id.erase(entry->id);
	entries.erase(p_key);
	memdelete(entry);
	statistics.entries_dropped++;
}

const OSCGISurfaceIslands *OSCGIIslandCache::request(RID p_mesh, uint32_t p_surface, uint32_t p_frame) {
	RendererRD::MeshStorage *mesh_storage = RendererRD::MeshStorage::get_singleton();
	if (mesh_storage == nullptr || !mesh_storage->owns_mesh(p_mesh) || int(p_surface) >= mesh_storage->mesh_get_surface_count(p_mesh)) {
		return nullptr;
	}
	void *surface = mesh_storage->mesh_get_surface(p_mesh, p_surface);
	const uint32_t counter = mesh_storage->mesh_surface_get_rt_invalidation_counter(surface);

	const SurfaceKey key = { p_mesh, p_surface };
	Entry **found = entries.getptr(key);
	if (found != nullptr) {
		Entry *entry = *found;
		if (entry->invalidation_counter == counter) {
			entry->last_used_frame = p_frame;
			return entry->state == STATE_READY ? &entry->islands : nullptr;
		}
		_drop(key); // The geometry changed: rebuild.
	}

	if (readbacks_this_frame >= MAX_READBACKS_PER_FRAME) {
		return nullptr; // Asked again next frame.
	}
	readbacks_this_frame++;
	Entry *entry = memnew(Entry);
	entry->id = next_id++;
	entry->mesh = p_mesh;
	entry->surface = p_surface;
	entry->invalidation_counter = counter;
	entry->last_used_frame = p_frame;
	entries.insert(key, entry);
	entries_by_id.insert(entry->id, entry);
	_start_reading(entry, surface);
	return nullptr;
}

void OSCGIIslandCache::get_ready_surfaces(LocalVector<ReadySurface> &r_surfaces) const {
	r_surfaces.clear();
	for (const KeyValue<SurfaceKey, Entry *> &E : entries) {
		if (E.value->state == STATE_READY) {
			ReadySurface ready;
			ready.mesh = E.key.mesh;
			ready.surface = E.key.surface;
			ready.islands = &E.value->islands;
			r_surfaces.push_back(ready);
		}
	}
}

void OSCGIIslandCache::update(uint32_t p_frame) {
	readbacks_this_frame = 0;
	RendererRD::MeshStorage *mesh_storage = RendererRD::MeshStorage::get_singleton();

	statistics.reading = 0;
	statistics.building = 0;
	statistics.ready = 0;
	statistics.failed = 0;
	statistics.islands = 0;
	statistics.triangles = 0;
	statistics.memory_bytes = 0;

	LocalVector<SurfaceKey> to_drop;
	for (const KeyValue<SurfaceKey, Entry *> &E : entries) {
		Entry *entry = E.value;
		if (mesh_storage == nullptr || !mesh_storage->owns_mesh(entry->mesh) || uint32_t(p_frame - entry->last_used_frame) > UNUSED_LIFETIME_FRAMES) {
			to_drop.push_back(E.key);
			continue;
		}
		if (entry->state == STATE_READING && entry->vertex_received && entry->index_received && builds_running < MAX_CONCURRENT_BUILDS) {
			_start_build(entry);
		} else if (entry->state == STATE_BUILDING && WorkerThreadPool::get_singleton()->is_task_completed(entry->task)) {
			_finish_build(entry);
		}

		switch (entry->state) {
			case STATE_READING:
				statistics.reading++;
				break;
			case STATE_BUILDING:
				statistics.building++;
				break;
			case STATE_READY:
				statistics.ready++;
				statistics.islands += entry->islands.islands.size();
				statistics.triangles += entry->islands.triangle_island.size();
				statistics.memory_bytes += entry->islands.get_memory_bytes();
				break;
			case STATE_FAILED:
				statistics.failed++;
				break;
		}
	}
	for (const SurfaceKey &key : to_drop) {
		_drop(key);
	}
}

#endif // RD_ENABLED
