---
type: Mistake
title: The unit suite was not run after moving CanvasItem transforms into rows
description: D4 linked CanvasItem transform rows to their parent only inside the tree, so a node outside it returned its local transform as global; two upstream unit tests caught it, but the suite was not run until weeks later.
tags: [mistake, testing, scene-runtime]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T18:30:00+01:00 }
---

# What happened

The CanvasItem transform table (D4) links a node's row under its parent's
row on tree entry and unlinks it on exit. `get_global_transform()` walked
the rows only, so a Node2D or Control outside the tree (built in code
before `add_child()` to the tree, or removed from it) reported its local
transform as global. Upstream has tests for exactly this (GH-79453,
GH-86841 in `tests/scene/test_node_2d.cpp` and `test_control.cpp`); they
failed from D4 on. The scene runtime work was checked with benchmarks,
pixel comparisons and smoke tests, which all run inside the tree.

The full suite was also hard to run here: `[TCPServer]` waits forever in
the sandbox, so a plain `--test` run never finishes.

# Fix

Outside the tree, `CanvasItem::get_global_transform()` composes the
transform from the parent items, as upstream does, uncached.

# Rule

After changing how engine state is stored (rows, tables, caches), build
with `tests=yes` and run the whole suite, not only the tests of the
changed class:

    bin/godot.linuxbsd.editor.x86_64 --headless --test \
      --test-case-exclude="*TCPServer*,*UDPServer*,*PacketPeer*,*HTTP*,*StreamPeerTCP*,*WebSocket*"

The exclusion skips the network tests, which hang without network access.
