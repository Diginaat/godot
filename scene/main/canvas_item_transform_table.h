/**************************************************************************/
/*  canvas_item_transform_table.h                                         */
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

#include "core/math/transform_2d.h"
#include "core/templates/local_vector.h"
#include "core/templates/safe_refcount.h"
#include "scene/main/paged_row_table.h"

class CanvasItem;

// The backend ECS table for 2D and UI (kb/project/data-driven-core-plan.md,
// D4): the transform state of every CanvasItem (Node2D, Control and the
// rest) inside a tree, as rows in pages instead of fields in the node.
// Every CanvasItem subclass gets a row on tree entry from the base class
// (engine, editor, plugin, script and extension classes alike). The node
// is the handle (CanvasItem::xform); outside a tree it points at a row
// inside the node, so the accessors never branch.
//
// A row holds what the two transform hot paths read, so they walk rows:
// - propagation (CanvasItem::_propagate_transform_rows()) goes down the
//   child rows, invalidating them and queueing their owners' notifications;
// - the global evaluation (CanvasItem::_evaluate_global_row()) goes up the
//   parent rows. A Node2D keeps its local transform in the row; other
//   classes (Control computes it) are asked through the owner.
class CanvasItemTransformTable {
public:
	struct Row {
		// The global transform is stale. Atomic (mt) while thread groups
		// process, plain (st) otherwise, as CanvasItem::_set_global_invalid()
		// picks.
		union Invalid {
			SafeFlag mt;
			bool st;
			Invalid() :
					mt{} {}
		} invalid;
		// Next to the flag the propagation tests first, in the first bytes.
		bool top_level : 1;
		// The owner wants NOTIFICATION_TRANSFORM_CHANGED (notify_transform
		// and not block_transform_notify): kept by
		// CanvasItem::_update_transform_notify_flag().
		bool wants_notify : 1;
		// local holds the owner's get_transform() (Node2D keeps it there).
		bool local_in_row : 1;

		// The parent CanvasItem's row (whether or not top_level), null when
		// the parent isn't a CanvasItem or outside a tree.
		Row *parent = nullptr;
		CanvasItem *owner = nullptr;
		// The rows of the CanvasItem children inside the tree, at the same
		// indices as CanvasItem::Data::canvas_item_children (both unordered).
		LocalVector<Row *> children;

		Transform2D global;
		Transform2D local;

		Row() {
			top_level = false;
			wants_notify = false;
			local_in_row = false;
		}

		// Copies the node's state (not the tree links: parent, children,
		// owner) between the node's own row and a table row.
		void copy_state_from(const Row &p_from) {
			invalid.st = p_from.invalid.st;
			top_level = p_from.top_level;
			wants_notify = p_from.wants_notify;
			local_in_row = p_from.local_in_row;
			global = p_from.global;
			local = p_from.local;
		}
	};

private:
	// 256 rows of 80 bytes: 20 KB pages.
	PagedRowTable<Row, 256> rows;

public:
	Row *allocate() { return rows.allocate(); }
	void free(Row *p_row) { rows.free(p_row); }
	uint32_t get_live_rows() const { return rows.get_live_rows(); }

	// The one table, shared by every SceneTree (all are on the main thread).
	static CanvasItemTransformTable &get_singleton();
};
