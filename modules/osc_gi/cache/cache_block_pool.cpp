/**************************************************************************/
/*  cache_block_pool.cpp                                                  */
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

#include "cache_block_pool.h"

#include "core/error/error_macros.h"

uint32_t OSCGIBlockPool::blocks_for_budget(uint64_t p_budget_bytes, uint32_t p_block_bytes) {
	ERR_FAIL_COND_V(p_block_bytes == 0, 0);
	const uint64_t blocks = p_budget_bytes / p_block_bytes;
	return uint32_t(MIN(blocks, uint64_t(OSCGI::MAX_BLOCKS)));
}

void OSCGIBlockPool::init(uint32_t p_capacity) {
	ERR_FAIL_COND_MSG(p_capacity > OSCGI::MAX_BLOCKS, "OSC-GI block pool capacity exceeds the handle index range.");
	blocks.clear();
	blocks.resize(p_capacity);
	free_list.clear();
	free_list.resize(p_capacity);
	// Lowest indices on top, so a lightly used pool stays compact at the
	// start of the GPU buffers.
	for (uint32_t i = 0; i < p_capacity; i++) {
		free_list[i] = p_capacity - 1 - i;
	}
	live_count = 0;
}

uint32_t OSCGIBlockPool::allocate(uint32_t p_frame) {
	if (free_list.is_empty()) {
		return OSCGI::INVALID_HANDLE;
	}
	const uint32_t index = free_list[free_list.size() - 1];
	free_list.resize(free_list.size() - 1);
	Block &block = blocks[index];
	DEV_ASSERT(!block.live);
	block.live = true;
	block.last_used_frame = p_frame;
	live_count++;
	return make_handle(index, block.generation);
}

bool OSCGIBlockPool::is_valid(uint32_t p_handle) const {
	if (p_handle == OSCGI::INVALID_HANDLE) {
		return false;
	}
	const uint32_t index = handle_index(p_handle);
	if (index >= blocks.size()) {
		return false;
	}
	const Block &block = blocks[index];
	return block.live && block.generation == handle_generation(p_handle);
}

void OSCGIBlockPool::release(uint32_t p_handle) {
	ERR_FAIL_COND(!is_valid(p_handle));
	const uint32_t index = handle_index(p_handle);
	Block &block = blocks[index];
	block.live = false;
	block.generation = uint8_t(block.generation + 1);
	free_list.push_back(index);
	live_count--;
}

void OSCGIBlockPool::touch(uint32_t p_handle, uint32_t p_frame) {
	ERR_FAIL_COND(!is_valid(p_handle));
	blocks[handle_index(p_handle)].last_used_frame = p_frame;
}

uint32_t OSCGIBlockPool::evict_inactive(uint32_t p_frame, uint32_t p_lifetime, LocalVector<uint32_t> *r_evicted) {
	uint32_t evicted = 0;
	for (uint32_t i = 0; i < blocks.size(); i++) {
		const Block &block = blocks[i];
		if (!block.live || uint32_t(p_frame - block.last_used_frame) <= p_lifetime) {
			continue;
		}
		const uint32_t handle = make_handle(i, block.generation);
		if (r_evicted) {
			r_evicted->push_back(handle);
		}
		release(handle);
		evicted++;
	}
	return evicted;
}

uint64_t OSCGICacheKey::pack() const {
	DEV_ASSERT(is_representable());
	uint64_t packed = surface;
	packed = (packed << ISLAND_BITS) | island;
	packed = (packed << MIP_BITS) | mip;
	packed = (packed << BLOCK_COORD_BITS) | block_x;
	packed = (packed << BLOCK_COORD_BITS) | block_y;
	return packed;
}

OSCGICacheKey OSCGICacheKey::unpack(uint64_t p_packed) {
	OSCGICacheKey key;
	key.block_y = uint32_t(p_packed & ((1u << BLOCK_COORD_BITS) - 1));
	p_packed >>= BLOCK_COORD_BITS;
	key.block_x = uint32_t(p_packed & ((1u << BLOCK_COORD_BITS) - 1));
	p_packed >>= BLOCK_COORD_BITS;
	key.mip = uint32_t(p_packed & ((1u << MIP_BITS) - 1));
	p_packed >>= MIP_BITS;
	key.island = uint32_t(p_packed & ((1u << ISLAND_BITS) - 1));
	p_packed >>= ISLAND_BITS;
	key.surface = uint32_t(p_packed & ((1u << SURFACE_BITS) - 1));
	return key;
}

static_assert(OSCGICacheKey::SURFACE_BITS + OSCGICacheKey::ISLAND_BITS + OSCGICacheKey::MIP_BITS + 2 * OSCGICacheKey::BLOCK_COORD_BITS == 64, "OSC-GI cache keys must fill 64 bits exactly.");
static_assert((1u << OSCGICacheKey::MIP_BITS) >= OSCGI::MAX_MIP_LEVELS, "Mip field too small for MAX_MIP_LEVELS.");

void OSCGICacheDirectory::init(uint32_t p_capacity) {
	pool.init(p_capacity);
	handle_by_key.clear();
	key_by_index.clear();
	key_by_index.resize(p_capacity);
}

uint32_t OSCGICacheDirectory::find(const OSCGICacheKey &p_key) const {
	ERR_FAIL_COND_V(!p_key.is_representable(), OSCGI::INVALID_HANDLE);
	const uint32_t *handle = handle_by_key.getptr(p_key.pack());
	if (handle == nullptr || !pool.is_valid(*handle)) {
		return OSCGI::INVALID_HANDLE;
	}
	return *handle;
}

uint32_t OSCGICacheDirectory::request(const OSCGICacheKey &p_key, uint32_t p_frame) {
	ERR_FAIL_COND_V(!p_key.is_representable(), OSCGI::INVALID_HANDLE);
	const uint64_t packed = p_key.pack();
	uint32_t *existing = handle_by_key.getptr(packed);
	if (existing != nullptr && pool.is_valid(*existing)) {
		pool.touch(*existing, p_frame);
		return *existing;
	}
	const uint32_t handle = pool.allocate(p_frame);
	if (handle == OSCGI::INVALID_HANDLE) {
		return handle;
	}
	handle_by_key[packed] = handle;
	key_by_index[OSCGIBlockPool::handle_index(handle)] = packed;
	return handle;
}

uint32_t OSCGICacheDirectory::evict_inactive(uint32_t p_frame, uint32_t p_lifetime) {
	LocalVector<uint32_t> evicted;
	const uint32_t count = pool.evict_inactive(p_frame, p_lifetime, &evicted);
	for (uint32_t handle : evicted) {
		handle_by_key.erase(key_by_index[OSCGIBlockPool::handle_index(handle)]);
	}
	return count;
}
