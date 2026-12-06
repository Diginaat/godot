---
type: Mistake
title: A per-pixel cache in globals made every light slower
description: Caching the LTC LUT fetch per pixel in shader globals to save work for sized lights raised point-light time 2.17 to 2.27 ms from register pressure; reverted.
tags: [mistake, shaders, performance, registers]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What happened

The LTC sphere fetches the same LUT texel for every sized light on a pixel.
Caching it in globals, filled lazily on the first sized light, looked like
free savings. Point lights, which never used the cache, went from 2.17 to
2.27 ms on 64 lights (RTX 3060, 1080p), because the live cache raised
register use for the whole light loop.

# Rule

- Measure the paths that do not use an optimization too; an uber-shader
  pays for live state everywhere.
- Prefer recomputing a cheap fetch per light over carrying state across the
  clustered light loop.
