---
type: Mistake
title: Warm shader A/B skewed by the NVIDIA driver's per-executable disk cache
description: Warm shader bench runs of a new build took 1.2 s against 0.59 s for the baseline, with 10x slower pipeline creation, and looked like a regression. With __GL_SHADER_DISK_CACHE=0 both took 0.58-0.60 s. The driver's disk cache is kept per executable and its state differed between the two binaries.
tags: [mistake, benchmark, shaders, pipelines, nvidia]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What happened

Warm A/B of the [deferred pipeline waits](/project/deferred-pipeline-waits.md):
the new build's `PIPELINE_STATS render_ms` was 26,000 ms against 2,400 ms
for the baseline, with the same Godot cache hits, on every alternating run.
Both builds with the NVIDIA disk cache off took the same time.

# Rule

- Turn the driver's disk cache off (`__GL_SHADER_DISK_CACHE=0`) for shader
  and pipeline A/B runs, warm ones too, so both sides use Godot's caches
  only. `devtools/test/shader_bench.sh` does this for every run.
- When pipeline creation time differs a lot with equal cache hits, suspect
  a cache outside the engine before the code.
