---
type: Mistake
title: Validated GPU upload data by reading the mapped buffer back
description: A debug check that compared threaded and inline instance data read the mapped upload buffer, which is write-combined. Fill Instance Data went from 4 to 490 ms and the bench timed out. Compare in CPU arrays and copy the result to the mapped memory once.
tags: [mistake, renderer, threading, gpu-memory, validation]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What happened

The first validation mode for the [parallel render lists](/project/parallel-render-lists.md)
ran the instance-data pass threaded, saved the records, ran it inline and
compared, all through `scene_state.curr_gpu_ptr`. That pointer is the
mapped upload buffer. It is write-combined: writes are fast, but each read
is uncached and very slow. The pass took 490 ms instead of 4 ms and the
bench run was killed after 600 s.

# Rule

- Never read back mapped upload memory (`curr_gpu_ptr`, staging buffers),
  not even in a debug check. Point the writer at a CPU array, compare
  there, then copy the accepted result to the mapped memory in one pass.
- A validation mode that compares by "OR"ing or accumulating must restore
  the state before the rerun, or it can't detect a missing write.
