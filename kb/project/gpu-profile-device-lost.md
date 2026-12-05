---
type: Finding
title: Vulkan device lost in the instance bench with --gpu-profile on the GPU path
description: Known issue, not fixed and not caused by the render-list threading. With the GPU instance path and --gpu-profile, running unique_lod_2k, shared_20k and lights_20k in one process loses the Vulkan device (VkResult -4, last breadcrumb BLIT_PASS). The same cases run one per process work.
tags: [renderer, vulkan, bug, benchmark]
status: draft
sources:
  - id: run
    title: instance_bench.tscn --stages --gpu-instances --case=unique_lod_2k,shared_20k,lights_20k, Vulkan, --render-thread safe, --gpu-profile, RTX 3060, NVIDIA 620.70.06, 2026-12-05/06, branch dev-render-mt (also on the baseline build without the threading)
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What

With `--gpu-instances` and `--gpu-profile`, the case sequence
`unique_lod_2k`, `shared_20k`, `lights_20k` in one bench process ends in
`VK_ERROR_DEVICE_LOST` (-4); the last breadcrumb is `BLIT_PASS`. It
happens on the build from before the render-list threading too.

# Workaround

Run GPU-path cases one per process (the validation runs on 2026-12-06 did
this, all clean). Not investigated further; suspects are the profiler's
timestamp queries across a scene change on the GPU path.
