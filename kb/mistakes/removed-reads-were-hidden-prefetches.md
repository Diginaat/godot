---
type: Mistake
title: Removed node reads that were warming the next callback's cache lines
description: The process table took can_process() off the node, and 100k script nodes got 25% slower until the script instance was prefetched.
tags: [mistake, performance, data-oriented, prefetch]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
---

# What happened

The D4b process table ([plan](/project/data-driven-core-plan.md)) moved
the process flags, priorities and resolved process mode into rows, so the
process loop no longer read three node fields per node. Timers got 25-35%
faster, but 100k script nodes went from 24-29 ms to 33-35 ms. The profile
moved the time into `Node::_notification`: the old per-node reads and
their prefetches had given the CPU time to bring in what the script call
reads next (the node's tree pointer and the script instance, a separate
allocation). Prefetching the tree pointer alone did not help; prefetching
the script instance 4 nodes ahead (read from the node prefetched 8 ahead)
brought it back to 26-27 ms.

# Rule

When a data-oriented change removes reads from a loop that calls into
objects, profile the callee side too: list every allocation the callback
touches (the object, its script instance, its extension instance) and
prefetch them on a staggered distance (row far ahead, object nearer,
what the object points to nearest).
