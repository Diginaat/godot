/**************************************************************************/
/*  gpu_instance_table.h                                                  */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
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
#include "servers/rendering/renderer_rd/forward_clustered/gpu_buffer_capacity.h"
#include "servers/rendering/renderer_rd/forward_clustered/gpu_instance_slots.h"
#include "servers/rendering/renderer_rd/shaders/forward_clustered/gpu_instance_scatter.glsl.gen.h"
#include "servers/rendering/rendering_device.h"

#include <atomic>

// Persistent per-instance GPU data for Forward+ (docs/renderer/roadmap.md,
// Phase 1, decision D026). One record per GPUInstanceSlots slot, kept in a
// CPU mirror and uploaded only where it changed. Holds what stays the same
// between views and passes; per-view values (fade, motion, GI indices) and
// per-surface values (compressed AABB, UV scale) stay out of it.
class GPUInstanceTable {
public:
	// The previous transform (motion vectors) is not in the record: an
	// instance whose previous transform differs from its transform (moved
	// last frame) has an entry in GPUInstancePrevTable, which gpu_flags
	// points to; for every other one the previous transform is the
	// transform (OD12 in docs/optimization/DECISIONS.md). No lightmap UV
	// scale either: the GPU path, the only reader, takes no lightmapped
	// instances (OD13).
	struct Record {
		float transform[12]; // Transposed 3x4, as in the per-frame instance data.
		uint32_t flags; // Instance base flags plus non-uniform scale.
		uint32_t instance_uniforms_ofs;
		uint32_t layer_mask;
		uint32_t generation; // Slot generation; odd while the slot is in use.
		// World bounds and per-instance bits for the GPU path (Phase 2).
		float aabb_position[3];
		uint32_t gpu_flags; // GPU_FLAG_*; from bit GPU_FLAG_PREV_SHIFT on, the GPUInstancePrevTable entry plus one (0: none).
		float aabb_size[3];
		float lod_scale; // Model scale times LOD bias, as the CPU LOD choice uses it.
	};
	static_assert(sizeof(Record) == 96, "GPUInstanceTable::Record must stay 96 bytes (std430 layout).");

	enum {
		GPU_FLAG_MOVED = 1, // Moved this frame: the instance data gets the dynamic flag.
		GPU_FLAG_CAN_SDFGI = 2, // Lit by SDFGI when the view uses it.
		GPU_FLAG_PREV_SHIFT = 8,
	};
	static constexpr uint32_t MAX_PREV_ENTRIES = (1u << (32 - GPU_FLAG_PREV_SHIFT)) - 1;

	static constexpr uint32_t MIN_CAPACITY = 1024;
	// Up to this many contiguous runs are written with one buffer_update
	// each; more go through one packed upload and a compute scatter.
	static constexpr uint32_t MAX_DIRECT_RANGES = 16;

private:
	LocalVector<Record> records; // CPU mirror, indexed by slot.
	LocalVector<uint8_t> dirty_flags;
	LocalVector<uint32_t> dirty_slots;
	// Concurrent marks: dirty_slots is grown by the most marks beforehand and
	// the threads take its entries with this counter.
	uint32_t concurrent_slot_count = 0;
	std::atomic<uint32_t> concurrent_dirty_count = { 0 };
	RID buffer;
	uint32_t buffer_capacity = 0; // Records the GPU buffer holds.

	// Packed upload for the scatter path.
	GpuInstanceScatterShaderRD scatter_shader;
	RID scatter_version;
	RID scatter_pipeline;
	RID upload_records;
	RID upload_slots;
	uint32_t upload_capacity = 0;
	LocalVector<Record> packed_records;
	bool _ensure_scatter(uint32_t p_count);
	void _scatter(const LocalVector<uint32_t> &p_slots);

	// Validation (rendering/geometry/gpu_instance_table/validate).
	bool validation_pending = false;
	LocalVector<Record> validation_snapshot;
	uint64_t validation_frame = 0;
	// Uploads since the last requested check, by path (reported with it).
	uint32_t direct_uploads = 0;
	uint32_t scattered_uploads = 0;
	uint32_t validation_direct = 0;
	uint32_t validation_scattered = 0;
	// The readback callback finds the table through this (cleared when the
	// table is destroyed, so a late callback does nothing).
	static GPUInstanceTable *validating_table;
	static void _validation_received(const Vector<uint8_t> &p_data);

public:
	struct UploadStats {
		uint32_t records = 0; // Dirty records written.
		uint32_t ranges = 0; // Contiguous runs of dirty records.
		bool scattered = false; // Packed upload and compute scatter used.
		bool grown = false;
	};

	void ensure_slot(uint32_t p_slot);
	// Drops the records from p_slot_count on (slots no longer in use).
	void truncate(uint32_t p_slot_count);
	void mark_dirty(uint32_t p_slot);
	// Marks from several threads at once: between begin_concurrent_marks()
	// and end_concurrent_marks(), mark_dirty_concurrent() may mark up to
	// p_max_marks slots below p_slot_count (it returns false for a slot out
	// of that range: mark it with mark_dirty() after the end). Nothing else
	// may use the table meanwhile.
	void begin_concurrent_marks(uint32_t p_slot_count, uint32_t p_max_marks);
	bool mark_dirty_concurrent(uint32_t p_slot);
	void end_concurrent_marks();
	bool has_dirty() const { return !dirty_slots.is_empty(); }
	bool is_dirty(uint32_t p_slot) const { return p_slot < dirty_flags.size() && dirty_flags[p_slot]; }
	const LocalVector<uint32_t> &get_dirty_slots() const { return dirty_slots; }
	void set_record(uint32_t p_slot, const Record &p_record);
	const Record &get_record(uint32_t p_slot) const { return records[p_slot]; }
	uint32_t get_slot_count() const { return records.size(); }

	// Writes every dirty record to the GPU buffer, growing it when needed.
	// p_skip_one drops one dirty record (validation self-test only).
	UploadStats upload(bool p_skip_one = false);
	// Reads the buffer back without stalling and compares it with the mirror
	// as uploaded this frame; prints the result. At most one check in flight.
	void request_validation(uint64_t p_frame);

	RID get_buffer() const { return buffer; }
	uint64_t get_gpu_bytes() const { return uint64_t(buffer_capacity) * sizeof(Record); }
	void free_buffer();

	~GPUInstanceTable();
};

// Previous transforms of the instances that moved last frame (see
// GPUInstanceTable::Record), one 48-byte entry each, lowest free entry
// first so the buffer stays as small as the moving instances. The dirty
// entries go up as one span: they are dense, and the shader reads only
// the entries that records point to.
class GPUInstancePrevTable {
public:
	struct Entry {
		float transform[12]; // Transposed 3x4, as the record's transform.
	};
	static constexpr uint32_t MIN_CAPACITY = 256;

private:
	GPUInstanceSlots slots;
	LocalVector<Entry> entries; // CPU mirror, indexed by entry.
	uint32_t dirty_begin = UINT32_MAX;
	uint32_t dirty_end = 0;
	RID buffer;
	uint32_t buffer_capacity = 0;

public:
	uint32_t allocate();
	void free(uint32_t p_entry);
	void set(uint32_t p_entry, const float *p_transform);
	// Null for an entry not in the mirror (a stale record, validation self-test).
	const Entry *get(uint32_t p_entry) const { return p_entry < entries.size() ? &entries[p_entry] : nullptr; }
	uint32_t get_live_count() const { return slots.get_live_count(); }
	uint32_t get_used_count() const { return slots.get_capacity(); } // One past the highest entry in use.
	// Creates or resizes the buffer to the entries in use and writes the dirty ones.
	void upload();
	RID get_buffer() const { return buffer; }
	uint64_t get_gpu_bytes() const { return uint64_t(buffer_capacity) * sizeof(Entry); }
	// Drops every entry and the buffer (the table was turned off).
	void clear();

	~GPUInstancePrevTable();
};
