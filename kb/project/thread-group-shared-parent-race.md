---
type: Finding
title: Thread groups read wrong global transforms under a shared dirty parent
description: Upstream Godot's atomic dirty bits don't stop two threads writing a parent's local basis while a third reads it; one writer per row fixes it.
tags: [finding, threading, node3d, upstream]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
---

# What happens

`Node3D::get_global_transform()` on a thread-group thread brings dirty
parents up to date with atomic dirty bits. When several threads read
nodes under the same dirty parent (its rotation set through Euler
angles), more than one of them sees the parent dirty and rebuilds its
local basis in place (`_update_local_transform()`), while another thread
that already saw the bit cleared reads the basis half written.

# Test

`tg_stress.gd` (scratch test, described here): a chain of 5 Node3D rotated
through `rotation` every frame, 8 `PROCESS_THREAD_GROUP_SUB_THREAD` groups
of 400 nodes under it reading `global_transform` in `_process`, compared
with the value computed on the main thread. Failed checks over 196
frames:

| Build | Failed |
| --- | --- |
| Upstream base (release) | 153,600 |
| Transform table builds before the fix | 151,600-276,000 |
| One writer per row | 0 (3 runs) |

# Fix

`Node3D::_evaluate_global_row_concurrent()` (used whenever the thread is
group processing): the first thread to see a row dirty claims it with
`DIRTY_EVALUATING_GLOBAL`, updates local and global and clears the bits;
the others wait for that and read the result. Claims go from a row up to
its ancestors only, so no cycle of waits. Worth reporting upstream.
