# OSC-GI performance

Measurements are in [BENCHMARKS.md](BENCHMARKS.md). Rules:

- Off or unsupported: no buffers allocated, no dispatches recorded; the
  island cache is freed after a while with no OSC-GI view.
- Memory bounded by `cache_memory_budget_mib` (pool capacity fixed at
  creation, eviction after `cache_lifetime_frames` unused frames). The
  world grid takes at most 1/16 of the budget.
- Per-frame cost: two passes scale with the pixels (visibility and
  resolve with glossy reflections, about 0.7 ms together at 1080p on an
  RTX 5070), the rest with the live entries (capped per frame).
- With `gpu_time_budget_ms` and `adaptive_quality`, OSC-GI reads its own
  timestamps and scales the entry update rates between 25% and 100%
  (10% down while 5% over, 5% up while 15% under). It cannot go below
  the per-pixel passes: with a 0.8 ms budget the interior settles at
  1.06 ms and 25% (BENCHMARKS.md).
- Rays are traced opaque when the scene has no alpha-tested instance.

1080p, RTX 5070, OSC-GI total: 0.85 to 1.15 ms at Low (before D18),
1.27 to 1.64 ms at Medium with the denoising (D18; about 0.1 ms of it
for guided rays); forest of 2,400 leaf cards 2.1 ms (1.15 ms with
`foliage_world_grid`). The paper reports 1.45 to 2.64 ms on an RTX 3090
Ti in Falcor.

Measuring: `--gpu-profile --bench=300` in the DDGI test project prints
`osc_<pass>` times; `--verbose` prints the cache's live blocks, the
update rate and OSC-GI's GPU time every 120 frames. Read
kb/mistakes before measuring.
