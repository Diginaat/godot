/**************************************************************************/
/*  node_process_table.cpp                                                */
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

#include "node_process_table.h"

NodeProcessTable::Row *NodeProcessTable::allocate(Node *p_owner) {
	Row *row = rows.allocate(); // The page storage has its own lock.
	// A reused row keeps its last owner's values: start from defaults. The row
	// is this caller's alone now, so no lock is needed to write it.
	*row = Row();
	row->owner = p_owner;
	return row;
}

void NodeProcessTable::free(Row *p_row) {
	lock.lock();
	if (pass_depth > 0) {
		// A list copy of the running pass may still point at this row; the
		// owner's removal is already recorded (SceneTree::node_removed()), so
		// the pass skips it, but it must not see the row reused.
		pending_free.push_back(p_row);
	} else {
		rows.free(p_row);
	}
	lock.unlock();
}

void NodeProcessTable::begin_pass() {
	lock.lock();
	pass_depth++;
	lock.unlock();
}

void NodeProcessTable::end_pass() {
	lock.lock();
	if (pass_depth > 0) {
		pass_depth--;
		if (pass_depth == 0) {
			for (Row *row : pending_free) {
				rows.free(row);
			}
			pending_free.clear();
		}
	}
	lock.unlock();
}

NodeProcessTable &NodeProcessTable::get_singleton() {
	static NodeProcessTable table;
	return table;
}
