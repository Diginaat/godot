---
type: Mistake
title: pkill -f with a pattern that matched its own shell
description: pkill -f "lighting_test_project" also matched the shell running it (exit 144); use pgrep and kill the listed PIDs.
tags: [mistake, tooling, shell]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What happened

`pkill -f "<pattern>"` matched the agent's own shell command line, because
the pattern was part of it, and killed it.

# Rule

List with `pgrep -af <pattern>`, check the PIDs, then `kill` those PIDs.
Never kill processes you did not start.
