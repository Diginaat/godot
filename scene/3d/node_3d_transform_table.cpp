/**************************************************************************/
/*  node_3d_transform_table.cpp                                           */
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

#include "node_3d_transform_table.h"

#include "core/error/error_macros.h"
#include "core/os/memory.h"

void Node3DTransformTable::_add_page() {
	Page *page = memnew(Page);
	pages.push_back(page);
	for (uint32_t i = PAGE_ROWS; i > 0; i--) {
		free_rows.push_back(&page->rows[i - 1]);
	}
}

void Node3DTransformTable::_release_pages() {
	for (Page *page : pages) {
		memdelete(page);
	}
	pages.reset();
	free_rows.reset();
}

Node3DTransformTable::Row *Node3DTransformTable::allocate() {
	if (free_rows.is_empty()) {
		_add_page();
	}
	Row *row = free_rows[free_rows.size() - 1];
	free_rows.resize(free_rows.size() - 1);
	live_rows++;
	return row;
}

void Node3DTransformTable::free(Row *p_row) {
	ERR_FAIL_NULL(p_row);
	ERR_FAIL_COND(live_rows == 0);
	free_rows.push_back(p_row);
	live_rows--;
	if (live_rows == 0) {
		// The last tree emptied (the editor or game closes): give the memory
		// back, so nothing is left for the leak report at exit.
		_release_pages();
	}
}

Node3DTransformTable &Node3DTransformTable::get_singleton() {
	static Node3DTransformTable table;
	return table;
}

Node3DTransformTable::~Node3DTransformTable() {
	_release_pages();
}
