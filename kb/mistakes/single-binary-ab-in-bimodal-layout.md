---
type: Mistake
title: Called a layout mode a regression from one build per side
description: heavy2d looked 10% slower after a commit; it was a bimodal layout effect present in both builds, found only after timing several builds and runs.
tags: [mistake, measuring, benchmark, layout]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
---

# What happened

An agent compared one release build of the previous commit with one of
the new commit, saw heavy2d 100k at 43 against 47 ms, and recorded it as
an open regression of the commit (in the plan, the log and the scene
runtime memory). Profiling pointed at one function the commit didn't
change. Timing more builds and runs showed two modes (40.4 and 47.2 ms)
that the same binary picks per run: a
[layout effect](/project/heavy2d-bimodal-layout.md), not the commit.

# Why

One binary per side measures one layout per side. When a scenario is
dominated by one memory access per item, the layout alone can move it
10%.

# Rule

- Before calling a release-build difference a regression, time at least
  three runs on each of two or more builds per side (rebuild with an
  unrelated change if needed).
- If runs of one binary split into clusters, report the clusters and
  treat a difference between them as layout until shown otherwise.
- A hot spot in code the change didn't touch is a hint of layout, not
  proof of the change.
