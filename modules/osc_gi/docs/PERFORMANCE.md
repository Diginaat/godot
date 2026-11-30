# OSC-GI performance

No measurements yet (nothing renders). Targets and rules:

- Off or unsupported: no buffers allocated, no dispatches recorded.
- Per-frame cost bounded by the ray budget, the update budget and,
  optionally, the GPU time budget (`gpu_time_budget_ms`), with
  hysteresis so quality does not oscillate.
- Memory bounded by `cache_memory_budget_mib` (pool capacity fixed at
  creation, LRU eviction).
- Paper reference only (RTX 3090 Ti, 1080p, Falcor): 1.45 to 2.64 ms in
  total. Not a promise for this renderer.

Measurement method when it renders: `--gpu-profile --bench` as in the
DDGI tests, per pass timestamps, VRAM from the RenderingDevice memory
report, at least two runs per variant (kb/mistakes before measuring).
