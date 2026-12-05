/**************************************************************************/
/*  node_3d_transform_table.h                                             */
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

#include "core/math/transform_3d.h"
#include "core/templates/local_vector.h"
#include "core/templates/safe_refcount.h"

class Node3D;

// The first backend ECS table (kb/project/data-driven-core-plan.md, D4):
// the transform state of every Node3D inside a tree, as rows in pages of
// contiguous memory instead of fields spread through 1.4 KB node objects.
// A node is the handle to its row (Node3D::Data::xform); the Node3D API
// reads and writes the row, so scripts and scenes see no difference.
//
// A row holds everything the two transform hot paths read, so they walk
// rows and touch a node only to queue its notification:
// - propagation (Node3D::_propagate_transform_rows()) goes down the child
//   rows, marking them dirty;
// - the global evaluation (Node3D::_evaluate_global_row()) goes up the
//   parent rows to the first clean one.
//
// - A node takes a row when it enters the tree and gives it back (its
//   values copied into the node) when it exits. Outside the tree the
//   handle points at storage inside the node, so the accessors never
//   branch.
// - Rows are handed out in the order nodes enter, so a scene instanced
//   in one go lies contiguous, parents next to their children.
// - Pages never move or shrink while rows are live: threaded process
//   groups keep writing their nodes' rows while the main thread adds or
//   removes others. Only the main thread allocates and frees rows (tree
//   entry and exit already require it).
class Node3DTransformTable {
public:
	struct Row {
		// Node3D::TransformDirty bits. Atomic (mt) while thread groups
		// process, plain (st) otherwise, as Node3D::_set_dirty_bits() picks.
		union Dirty {
			SafeNumeric<uint32_t> mt;
			uint32_t st;
			Dirty() :
					mt{} {}
		} dirty;
		// SceneTree::xform_change_epoch when a propagation last walked this
		// subtree (Node3D::_propagate_transform_changed()).
		uint32_t propagated_epoch = 0;
		// Right after the dirty bits and the epoch: the propagation tests the
		// three of them per child, in the first bytes of the row (one cache
		// line at any row offset).
		bool top_level : 1;
		bool disable_scale : 1;
		// The owner wants NOTIFICATION_TRANSFORM_CHANGED (notify_transform or
		// gizmos, and not ignore_notification): kept by
		// Node3D::_update_transform_notify_flag().
		bool wants_notify : 1;

		// The parent Node3D's row (whether or not top_level), null when the
		// parent isn't a Node3D or outside a tree.
		Row *parent = nullptr;
		Node3D *owner = nullptr;
		// The rows of the Node3D children inside the tree, at the same
		// indices as Node3D::Data::node3d_children (both unordered).
		LocalVector<Row *> children;

		Transform3D global;
		Transform3D local;

		Row() {
			top_level = false;
			disable_scale = false;
			wants_notify = false;
		}

		// Copies the node's state (not the tree links: parent, children,
		// owner) between the node's own row and a table row.
		void copy_state_from(const Row &p_from) {
			dirty.st = p_from.dirty.st;
			propagated_epoch = p_from.propagated_epoch;
			top_level = p_from.top_level;
			disable_scale = p_from.disable_scale;
			wants_notify = p_from.wants_notify;
			global = p_from.global;
			local = p_from.local;
		}
	};

private:
	// 256 rows of 144 bytes: 36 KB pages, about two Unity DOTS chunks.
	static constexpr uint32_t PAGE_ROWS = 256;
	struct Page {
		Row rows[PAGE_ROWS];
	};

	LocalVector<Page *> pages;
	// Rows ready to hand out, last freed first (still in cache). A new page
	// pushes its rows in reverse so they are handed out in address order.
	LocalVector<Row *> free_rows;
	uint32_t live_rows = 0;

	void _add_page();
	void _release_pages();

public:
	Row *allocate();
	void free(Row *p_row);

	uint32_t get_live_rows() const { return live_rows; }
	uint32_t get_page_count() const { return pages.size(); }

	// The one table, shared by every SceneTree (all are on the main thread).
	static Node3DTransformTable &get_singleton();

	~Node3DTransformTable();
};
