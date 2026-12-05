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
#include "scene/main/paged_row_table.h"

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
// A node takes its row in Node3D's constructor and gives it back in the
// destructor, so every subclass is in the table without registering:
// engine, editor, plugin, script and GDExtension classes alike. Tree entry
// and exit only link and unlink it under the parent's row. (An earlier
// layout kept a copy of the row inside every node for when it was outside a
// tree: nodes 144 bytes larger made scripts that touch every node 7-8%
// slower in release builds.) Storage and its threading rules:
// paged_row_table.h.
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
		// The owner is a visual instance whose transform changes only move
		// its render instance (VisualInstance3D::_update_transform_render_link()):
		// it is queued by row (no node access) and the flush sends its
		// transform without a notification while it has no script, extension
		// instance or gizmo (SceneTree::_flush_render_links()).
		bool render_link : 1;
		// The row's index in SceneTree::xform_render_rows while it is queued
		// there, UINT32_MAX otherwise. In the padding before the pointers.
		uint32_t render_slot = UINT32_MAX;

		// The parent Node3D's row (whether or not top_level), null when the
		// parent isn't a Node3D or outside a tree.
		Row *parent = nullptr;
		Node3D *owner = nullptr;
		// The rows of the Node3D children inside the tree, at the same
		// indices as Node3D::Data::node3d_children (both unordered).
		LocalVector<Row *> children;

		Transform3D global;
		Transform3D local;

		// Puts a row taken from the table (which keeps old contents) back to
		// the defaults: nothing dirty, not top-level, no links, identity
		// transforms. The children vector keeps its capacity. The row has
		// atomics, so it can't be assigned.
		void reset(Node3D *p_owner) {
			dirty.st = 0;
			propagated_epoch = 0;
			top_level = false;
			disable_scale = false;
			wants_notify = false;
			render_link = false;
			render_slot = UINT32_MAX;
			parent = nullptr;
			owner = p_owner;
			children.clear();
			global = Transform3D();
			local = Transform3D();
		}

		Row() {
			top_level = false;
			disable_scale = false;
			wants_notify = false;
			render_link = false;
		}
	};

private:
	// 256 rows of 144 bytes: 36 KB pages, about two Unity DOTS chunks.
	PagedRowTable<Row, 256> rows;

public:
	Row *allocate() { return rows.allocate(); }
	void free(Row *p_row) { rows.free(p_row); }
	uint32_t get_live_rows() const { return rows.get_live_rows(); }

	// The one table, shared by every SceneTree and every node.
	static Node3DTransformTable &get_singleton();
};
