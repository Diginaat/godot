---
type: Success
title: One light per color channel to test per-light data in one frame
description: Lighting a white scene with a red omni, a green spot and a blue directional light gives three independent single-light images in one render; a light reading another light's contact shadow layer would show up as shadows pointing the wrong way in its channel.
tags: [success, testing, lights, validation]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What worked

The contact shadow `multi` case lights white, lambertian surfaces with
three lights of pure red, green and blue. Each channel is then exactly the
image that light alone produces, with the other lights still in the
frame, their layers allocated and their indices in the light buffer. Per
channel precision matched the single-light runs (94.8-95.8 % vs
95.0-96.8 %), which proves the layer indices are per light.

# Use it for

Any per-light index or buffer slot (shadow atlas rects, projector
textures, light layers): a single-light test cannot catch an off-by-one
between lights.

Also: look at the reference images before blaming the change. The area
light's bad precision came from a missing shadow-map reference, which
the pictures showed at once ([finding](/project/area-light-paraboloid-shadows.md)).
