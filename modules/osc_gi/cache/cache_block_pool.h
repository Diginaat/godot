/**************************************************************************/
/*  cache_block_pool.h                                                    */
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

#include "../core/osc_gi_types.h"

#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"

// Reference model of the GPU cache allocator.
//
// The GPU version (Phase 3) keeps the same state in storage buffers and
// runs these operations in compute shaders: a free list popped with an
// atomic counter, a per-block last-used frame, and an eviction pass that
// pushes blocks unused for cache_lifetime_frames back. This class is the
// specification the shaders are tested against, and the bookkeeping the
// CPU uses for budgets and statistics. It is not used per frame on the
// render thread.
//
// Invariants:
// - A block index is either on the free list or live, never both.
// - A live block's handle carries the generation it was allocated with;
//   releasing a block bumps its generation, so every old handle fails
//   is_valid(). Generations are 8 bits: a handle kept through 256 reuses
//   of the same slot would validate again, so nothing may hold a handle
//   longer than one lifetime without touching it (the directory below
//   drops its keys on eviction).
// - Capacity is fixed at init(); nothing ever grows past it.
class OSCGIBlockPool {
	struct Block {
		uint32_t last_used_frame = 0;
		uint8_t generation = 0;
		bool live = false;
	};

	LocalVector<Block> blocks;
	LocalVector<uint32_t> free_list; // Stack of free indices; the top is reused first.
	uint32_t live_count = 0;

public:
	static uint32_t make_handle(uint32_t p_index, uint32_t p_generation) {
		return (p_index & OSCGI::HANDLE_INDEX_MASK) | ((p_generation & OSCGI::HANDLE_GENERATION_MASK) << OSCGI::HANDLE_GENERATION_SHIFT);
	}
	static uint32_t handle_index(uint32_t p_handle) { return p_handle & OSCGI::HANDLE_INDEX_MASK; }
	static uint32_t handle_generation(uint32_t p_handle) { return (p_handle >> OSCGI::HANDLE_GENERATION_SHIFT) & OSCGI::HANDLE_GENERATION_MASK; }

	// How many blocks fit a memory budget, for a block of p_block_bytes
	// (four cache entries). Capped at OSCGI::MAX_BLOCKS.
	static uint32_t blocks_for_budget(uint64_t p_budget_bytes, uint32_t p_block_bytes);

	void init(uint32_t p_capacity);

	// A free block, marked used in p_frame; INVALID_HANDLE when the pool
	// is full (the caller retries next frame after eviction).
	uint32_t allocate(uint32_t p_frame);
	void release(uint32_t p_handle);
	bool is_valid(uint32_t p_handle) const;
	void touch(uint32_t p_handle, uint32_t p_frame);

	// Releases every live block not used within the last p_lifetime frames
	// (frame counters wrap; the difference is taken modulo 2^32). Appends
	// the released handles (as they were before release) to r_evicted when
	// it is not null. Returns how many were released.
	uint32_t evict_inactive(uint32_t p_frame, uint32_t p_lifetime, LocalVector<uint32_t> *r_evicted = nullptr);

	uint32_t get_capacity() const { return blocks.size(); }
	uint32_t get_live_count() const { return live_count; }
	uint32_t get_free_count() const { return free_list.size(); }
};

// Identifies one block of cache entries: which surface of which instance,
// which island of its mesh, the mip level, and the block's position in
// the island at that level. This is what the GPU hash table is keyed by.
struct OSCGICacheKey {
	// Bits of each field in the 64-bit key.
	static constexpr uint32_t SURFACE_BITS = 24; // Per instance surface: lighting is never shared between instances.
	static constexpr uint32_t ISLAND_BITS = 20;
	static constexpr uint32_t MIP_BITS = 4;
	static constexpr uint32_t BLOCK_COORD_BITS = 8; // Islands are split to at most 2^8 blocks per side.

	uint32_t surface = 0;
	uint32_t island = 0;
	uint32_t mip = 0;
	uint32_t block_x = 0;
	uint32_t block_y = 0;

	bool is_representable() const {
		return surface < (1u << SURFACE_BITS) && island < (1u << ISLAND_BITS) && mip < (1u << MIP_BITS) && block_x < (1u << BLOCK_COORD_BITS) && block_y < (1u << BLOCK_COORD_BITS);
	}

	uint64_t pack() const;
	static OSCGICacheKey unpack(uint64_t p_packed);
};

// Reference model of the GPU hash table from cache keys to block handles.
class OSCGICacheDirectory {
	OSCGIBlockPool pool;
	HashMap<uint64_t, uint32_t> handle_by_key;
	LocalVector<uint64_t> key_by_index; // Reverse map, to drop keys of evicted blocks.

public:
	void init(uint32_t p_capacity);

	// The live handle for p_key, or INVALID_HANDLE.
	uint32_t find(const OSCGICacheKey &p_key) const;

	// Finds or allocates the block for p_key and marks it used in p_frame.
	// INVALID_HANDLE when the pool is full: the requester falls back
	// (coarser mip, world-space fallback) for this frame.
	uint32_t request(const OSCGICacheKey &p_key, uint32_t p_frame);

	uint32_t evict_inactive(uint32_t p_frame, uint32_t p_lifetime);

	const OSCGIBlockPool &get_pool() const { return pool; }
	uint32_t get_key_count() const { return handle_by_key.size(); }
};
