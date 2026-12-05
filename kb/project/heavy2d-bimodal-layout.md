---
type: Finding
title: heavy2d runs in two speed modes; the "+10% regression" was one of them
description: The heavy2d 100k op time is 40.4 or 47.2 ms, picked per binary and per run by memory/code layout; the slow mode is one cache miss per node on the canvas Item write. Not caused by the lifetime-rows commit.
tags: [finding, measuring, node2d, renderer, layout]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-05T00:00:00Z }
sources:
  - id: mytkowicz09
    title: "Producing Wrong Data Without Doing Anything Obviously Wrong!"
    venue: ASPLOS 2009 (Mytkowicz, Diwan, Hauswirth, Sweeney)
    url: https://doi.org/10.1145/1508244.1508275
  - id: stabilizer13
    title: "Stabilizer: Statistically Sound Performance Evaluation"
    venue: ASPLOS 2013 (Curtsinger, Berger)
    url: https://people.cs.umass.edu/~emery/pubs/stabilizer-asplos13.pdf
  - id: hocko10
    title: "Reducing Performance Non-determinism via Cache-aware Page Allocation Strategies"
    venue: ICPE 2010 (Hocko, Kalibera)
    url: https://www.cs.kent.ac.uk/pubs/2010/3127/
---

# What we saw

After the lifetime-rows commit (b3b82408fa) the release `heavy2d` 100k op
time looked 10% slower (about 47 against 43 ms). The time showed up as
self time in `RendererCanvasCull::canvas_item_set_transform()`.

# What it is

Release build, headless, Ryzen 5 3600 (Zen 2), scene benchmark
`--scenario=heavy2d --count=100000`, several runs per binary:

| Binary | op ms p50 |
| --- | --- |
| D3 (9680a384fa) | 43.2 |
| lifetime rows (b3b82408fa) | 41.5 |
| merge (964fdd2864) | 40.4 or 47.2, random per run |
| pre-commit tree | ~47 almost every run |
| same tree plus an unrelated env knob | ~40.6 |
| same tree without validated calls | ~41.2 |

The same binary lands in one of two modes, 40.4 or 47.2 ms, and some
binaries land in the slow one almost always. Between modes only
`canvas_item_set_transform()` changes (2.2% to 17.1% self time, the rest
scales): one extra miss of about 67 ns per node on the canvas `Item` write
(`xform_curr`, 648-byte stride in the RID chunk). The Item and chunk
layout is the same in both modes. Ruled out by test: transparent huge
pages, ASLR, CPU/CCX placement, heap padding and alignment, other threads
(only the main thread works), validated calls.

# Why

This is the layout measurement bias described by Mytkowicz et al.[^mytkowicz09]:
code and data placement (link order, environment size, physical pages)
moves a program by ±8-15%, unpredictably, so a change can look better or
worse from layout alone. Physical page placement adds run-to-run variance
on its own[^hocko10]. The exact Zen 2 mechanism (prefetcher training per
load address, page placement) is not documented by AMD and was not pinned
down here.

# What to do

- No code fix: the miss is in a single-item RenderingServer call made
  straight from script, so there is no next item to prefetch, and no
  measured layout change removed the slow mode.
- Measure heavy2d (and any scenario dominated by one RID write per node)
  with several builds and several runs each; report both modes, not one
  binary's number. Stabilizer[^stabilizer13] randomizes layout for the
  same reason.
- The "+10%" note in the [data-driven core plan](/project/data-driven-core-plan.md)
  is withdrawn; see the [mistake](/mistakes/single-binary-ab-in-bimodal-layout.md).
