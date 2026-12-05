/**************************************************************************/
/*  node_process_table.h                                                  */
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

#include "core/os/spin_lock.h"
#include "core/templates/local_vector.h"
#include "scene/main/paged_row_table.h"

#include <cstdint>

class Node;

// The backend ECS table for processing (kb/project/data-driven-core-plan.md,
// D4b): what the process loop needs to know about a node, as a row in pages
// instead of fields spread through the node object. SceneTree's process
// lists hold row pointers, so sorting a list and deciding whether a node may
// process this frame read rows only; the node is touched to send it its
// notification and for nothing else.
//
// - Every node has a row for its whole life: Node's constructor takes it and
//   the destructor gives it back, so every class (engine, editor, plugin,
//   script, GDExtension) is in the table without registering. Rows are
//   handed out in creation order, so an instanced scene's rows lie together.
// - The row is the only copy of the process flags and priorities; Node's
//   getters and setters read and write it.
// - Nodes are created on loader threads too: the page storage locks its
//   allocation (paged_row_table.h); this table's own spin lock guards the
//   pass state and the rows waiting to be freed. (A recursive mutex here cost
//   scene instancing 5%.) Pages never move, so rows are read and written
//   without a lock.
// - A process pass iterates a copy of a list. A row freed during a pass (a
//   callback freed its node) is given back only when the pass ends, so the
//   copy never sees it handed to another node (begin_pass(), end_pass()).
class NodeProcessTable {
public:
	struct Row {
		Node *owner = nullptr;
		// Sort keys of the idle and physics process lists.
		int32_t priority = 0;
		int32_t physics_priority = 0;
		// The process mode that applies (Node::ProcessMode, never INHERIT once
		// in a tree): the node's own, or its process owner's when it inherits.
		// Kept by Node::_update_process_row_mode() wherever the owner or the
		// mode changes.
		uint8_t mode = 0;
		bool process : 1;
		bool physics_process : 1;
		bool process_internal : 1;
		bool physics_process_internal : 1;

		Row() {
			process = false;
			physics_process = false;
			process_internal = false;
			physics_process_internal = false;
		}

		bool is_any_processing() const { return process || process_internal || physics_process || physics_process_internal; }
	};

private:
	// 256 rows of 24 bytes: 6 KB pages.
	PagedRowTable<Row, 256> rows;
	// Rows freed while a pass runs, given back by the last end_pass().
	LocalVector<Row *> pending_free;
	uint32_t pass_depth = 0;
	SpinLock lock;

public:
	Row *allocate(Node *p_owner);
	void free(Row *p_row);

	// Process passes nest (a callback can run call_group()); main thread.
	void begin_pass();
	void end_pass();

	uint32_t get_live_rows() const { return rows.get_live_rows(); }

	// The one table, shared by every SceneTree.
	static NodeProcessTable &get_singleton();
};
