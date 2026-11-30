# OSC-GI roadmap

Each phase ends with a build that passes the smoke tests
(`devtools\test\smoke.ps1`), the module's unit tests, and updated docs.

| Phase | Content | Done when |
| --- | --- | --- |
| 0 | Research, audit, architecture | RESEARCH.md, ARCHITECTURE.md, DESIGN_DECISIONS.md (done 2026-11-30) |
| 1a | Module, settings, capabilities, CPU core and tests | Unit tests pass (2026-11-30, see TESTING.md) |
| 1b | GI provider hook in Forward+, Environment toggle, disabled-mode check | Smoke tests pass with OSC-GI off; no allocations or dispatches when off (built 2026-11-30) |
| 2 | Island cache per mesh on worker threads; serialization; island and triangle ID debug views | Islands of the DDGI test project visible in a debug view |
| 3 | GPU hash table, free list, eviction, budgets; cache coverage debug view | GPU allocator matches the CPU model on recorded request streams |
| 4 | Visibility rays; secondary direct light (NEE baseline); primary update; SH; diffuse resolve | Single-bounce diffuse in the test project, compared with the path tracer |
| 5 | Secondary multi-bounce, temporal and spatial filters, parallax correction, mip transitions | Converges to the path tracer within a measured FLIP; no energy gain over bounces |
| 6 | ReSTIR DI, emissive meshes, light changes | Many-light interior steady; light-off response measured |
| 7 | Glossy (importance sampled) and sharp (rays) reflections, SSR and probe priority | Roughness gradient scene against the path tracer |
| 8 | Rigid motion invalidation, distance residency, streaming, foliage policy, world-space fallback (D5) | City block and forest under the memory budget |
| 9 | Profiling and optimization per pass | BENCHMARKS.md with GPU pass timings |
| 10 | Software tracing feasibility | Decision with measurements |
| 11 | Editor polish, presets final, docs complete | Release notes |
