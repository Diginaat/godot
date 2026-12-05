/**************************************************************************/
/*  paged_row_table.h                                                     */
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

#include "core/error/error_macros.h"
#include "core/os/memory.h"
#include "core/os/spin_lock.h"
#include "core/templates/local_vector.h"

// Storage of a backend ECS table (kb/project/data-driven-core-plan.md):
// rows of T in fixed pages, handed out by pointer. The node that owns a
// row keeps the pointer as its handle, from its constructor to its
// destructor.
//
// - Rows are handed out in the order they are asked for, so a scene
//   instanced in one go lies contiguous, parents next to their children.
//   A freed row is reused first (still in cache).
// - Pages never move or shrink while rows are live: threads keep reading
//   and writing their rows while others are allocated or freed.
// - Allocation and freeing take a spin lock: nodes are created and deleted
//   on loader and worker threads too. It is held for a few instructions
//   and is almost never contended.
// - Rows are constructed once with their page and destroyed with it; a
//   reused row keeps its old contents, so the owner must reset what it
//   relies on when it takes one.
template <typename T, uint32_t PAGE_ROWS = 256>
class PagedRowTable {
	struct Page {
		T rows[PAGE_ROWS];
	};

	LocalVector<Page *> pages;
	// Rows ready to hand out, last freed first. A new page pushes its rows
	// in reverse so they are handed out in address order.
	LocalVector<T *> free_rows;
	uint32_t live_rows = 0;
	SpinLock lock;

	void _add_page() {
		Page *page = memnew(Page);
		pages.push_back(page);
		for (uint32_t i = PAGE_ROWS; i > 0; i--) {
			free_rows.push_back(&page->rows[i - 1]);
		}
	}

	void _release_pages() {
		for (Page *page : pages) {
			memdelete(page);
		}
		pages.reset();
		free_rows.reset();
	}

public:
	T *allocate() {
		lock.lock();
		if (free_rows.is_empty()) {
			_add_page();
		}
		T *row = free_rows[free_rows.size() - 1];
		free_rows.resize(free_rows.size() - 1);
		live_rows++;
		lock.unlock();
		return row;
	}

	void free(T *p_row) {
		ERR_FAIL_NULL(p_row);
		lock.lock();
		if (unlikely(live_rows == 0)) {
			lock.unlock();
			ERR_FAIL_MSG("Row freed twice or not from this table.");
		}
		free_rows.push_back(p_row);
		live_rows--;
		if (live_rows == 0) {
			// The last owner is gone (the editor or game closes): give the
			// memory back, so nothing is left for the leak report at exit.
			_release_pages();
		}
		lock.unlock();
	}

	uint32_t get_live_rows() const { return live_rows; }
	uint32_t get_page_count() const { return pages.size(); }

	~PagedRowTable() {
		_release_pages();
	}
};
