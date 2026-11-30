# OSC-GI roadmap

Each phase ends with a build that passes the smoke tests
(`devtools\test\smoke.ps1`), the module's unit tests, and updated docs.

| Phase | Content | Done when |
| --- | --- | --- |
| 0 | Research, audit, architecture | RESEARCH.md, ARCHITECTURE.md, DESIGN_DECISIONS.md (done 2026-11-30) |
| 1a | Module, settings, capabilities, CPU core and tests | Unit tests pass (2026-11-30, see TESTING.md) |
| 1b | GI provider hook in Forward+, Environment toggle, disabled-mode check | Smoke tests pass with OSC-GI off; no allocations or dispatches when off (built 2026-11-30) |
| 2 | Island cache per mesh on worker threads (built 2026-11-30); serialization later | Islands of the DDGI test project built in the background (done); debug views moved to Phase 3 |
| 3 | Island data on the GPU, visibility pass, GPU hash table, free list, eviction, budgets; island and cache coverage debug views | Islands and allocated entries visible in debug views; allocator matches the CPU model |
| 4 | Visibility rays; secondary direct light (NEE baseline); primary update; SH; diffuse resolve | Single-bounce diffuse in the test project, compared with the path tracer |
| 5 | Secondary multi-bounce, temporal and spatial filters, parallax correction, mip transitions | Converges to the path tracer within a measured FLIP; no energy gain over bounces |
| 6 | ReSTIR DI, emissive meshes, light changes | Many-light interior steady; light-off response measured (built 2026-11-30: 40.4 dB, 90% in 108 frames) |
| 7 | Glossy (importance sampled) and sharp (rays) reflections, SSR and probe priority | Roughness gradient scene against the path tracer (built 2026-11-30: room 30.3 dB, glossy better than off) |
| 8 | Rigid motion invalidation, distance residency, streaming, foliage policy, world-space fallback (D5) | City block and forest under the memory budget (done 2026-11-30: motion, distance, world grid, streaming churn bounded, foliage policy D17; forest 104 MiB own entries or 30 MiB grid) |
| 9 | Profiling and optimization per pass | BENCHMARKS.md with GPU pass timings (done 2026-11-30: 0.5 to 1.45 ms at 1080p) |
| 10 | Software tracing feasibility | Decision with measurements (done 2026-11-30: D15, not built; grid hits lose up to 6.4 dB) |
| 11 | Editor polish, presets final, docs complete | Release notes (done 2026-11-30: RELEASE_NOTES.md; all settings wired, presets measured) |
