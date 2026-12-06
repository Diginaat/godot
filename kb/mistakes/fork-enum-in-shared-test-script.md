---
type: Mistake
title: Fork-only enum constant in the shared test script hung the baseline binary
description: misc/lighting_test_project/main.gd named Environment.TONE_MAPPER_ACES_REFERENCE; the stock baseline binary failed to parse the script, never quit, and the A/B timed out with no output. Name fork-only constants by value, or reach new properties with set().
tags: [mistake, testing, ab-testing, gdscript]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What happened

The exposure A/B ran the fork and the baseline binary on the same test
project. The baseline printed nothing and was killed by `timeout`. The
script's `TONEMAPPERS` constant named `Environment.TONE_MAPPER_ACES_REFERENCE`,
which the baseline does not have; a parse error in the main script leaves
the project running with nothing to call `quit()`. The ACES step had
worked around this with a private copy of the project instead of fixing
the script.

# Rule

The lighting test project must parse on the baseline binary. Write
fork-only enum values as literals with a comment, and set fork-only
properties with `set("name", value)`, which the baseline ignores. Grep the
captured output for `METRIC` or `SCRIPT ERROR` and use a short timeout on
the first baseline run.
