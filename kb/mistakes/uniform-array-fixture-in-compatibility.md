---
type: Mistake
title: Test colors in a large uniform array; Compatibility suspected wrongly
description: The tonemap fixture first passed 256 colors as a vec3 uniform array; when Compatibility disagreed, the array was suspected. A float texture gave the same result, so the time went to the wrong layer. Check the fixture with the identity case on every renderer before reading the result.
tags: [mistake, testing, compatibility, tonemapping]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What happened

The `tonemap` view read 256 known colors through each tonemapper. On
Compatibility the ACES Reference output was far off. The fixture's
`uniform vec3 colors[256]` was blamed and replaced by a float texture with
`texelFetch` (kept: it is the more robust fixture). The numbers did not
change. The linear tonemapper already showed that Compatibility's readback
is not a passthrough (256 reads as 661), and all stock tonemappers there
differed from Forward+ in the same way.

# Why

The first comparison was between the new transform and a reference, not
between renderers on the identity case. Without that, a fixture problem, a
pipeline difference and a shader bug look the same.

# Rule

Before validating a transform on a renderer, run the identity case (linear
tonemapper, or the unchanged path) on that renderer and compare one stock
mode across renderers. Only a difference the stock modes do not show is
evidence against the new code.
