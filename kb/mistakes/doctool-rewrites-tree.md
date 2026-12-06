---
type: Mistake
title: Ran --doctool on the working tree to check two hand-written XML files
description: "godot --doctool . --no-docbase" on this fork's tree deleted the builtin-type class files, reordered unrelated ones and rewrote module doc_classes; check hand-edited class reference with an XML parse and the binding names instead, or run doctool on a scratch copy.
tags: [mistake, docs, tooling]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What happened

To check the structure of new members in `Environment.xml` and
`RenderingServer.xml`, the editor was run with `--doctool . --no-docbase`
in the repository. It deleted the builtin-type files (`AABB.xml`,
`Array.xml` and others), reordered methods in unrelated files and changed
six module `doc_classes` files. A backup of `doc/classes` taken just
before allowed a full restore; the module files were clean and were
reverted with git; already-modified files were compared against the last
archived diff.

# Rule

Do not run doctool on the working tree of this fork. Before any tool that
writes many files, copy what it may touch. For hand-written class
reference: parse the XML, keep members alphabetical, and match setter,
getter and parameter names to the `ClassDB::bind_method` calls.
