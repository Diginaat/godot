---
type: Mistake
title: Guessed a shader regression's cause before compiling code out
description: Moved diffuse_response out of the light loop on a guess (no effect), and an earlier single run had wrongly cleared the LTC code; the compile-out bisect found the cause in three builds.
tags: [mistake, performance, shaders, lighting]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What happened

Point lights were 5% slower after the sized-light work. An earlier
measurement with the LTC call removed was read as "LTC is not the cause",
and the per-pixel `diffuse_response` was blamed. Moving it out of the light
loop changed nothing. Then three builds with code compiled out (all sized
code, only the LTC branch, only spot and sun sizes), measured in one
session against the baseline, showed the sized code in the loop was the
whole cost.

# Rule

This repeats [assumed cost scales with work](/mistakes/assumed-cost-scales-with-work.md).
For a shader regression, bisect first with compiled-out variants, each
measured interleaved with the baseline in the same session
([interleaved A/B](/successes/interleaved-gpu-time-ab.md)). Do not clear a
suspect from one run; repeat it beside the baseline.
