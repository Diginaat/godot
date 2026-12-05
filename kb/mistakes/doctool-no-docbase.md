---
type: Mistake
title: "--doctool --no-docbase deleted the core class docs"
description: Generating a new module's doc skeletons with --no-docbase erased doc/classes; regenerate with plain --doctool and restore every file outside the module.
tags: [mistake, docs, tooling]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
---

# What happened

To create the XML skeletons for the new `modules/ecs` classes, an agent
ran `godot --headless --doctool . --no-docbase`. The tool printed "Erasing
old docs at: ./doc/classes" and left the core classes deleted or stripped
(46 files changed), plus changes in three other modules' docs. Nothing was
lost because none of it was committed; the paths were restored with
`git checkout --` on the doc directories only.

# Why

`--no-docbase` skips the core classes when writing, but the tool still
clears `doc/classes` first. Plain `--doctool .` also rewrites docs of other
modules that have drifted from their bindings in this fork.

# Rule

Generate a module's docs with plain `--doctool .`, then restore every
changed file outside the module's `doc_classes` (`git status` lists them).
Never pass `--no-docbase` in this tree.
