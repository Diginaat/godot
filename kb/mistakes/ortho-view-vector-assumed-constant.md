---
type: Mistake
title: Assumed a constant view vector for an orthogonal camera
description: The specocc test placed quads at nominal N.V values for an orthogonal camera; Godot's scene shader computes view = -normalize(vertex) even then, so each quad's real N.V differed and the check reported a 0.08 mean error that was the fixture's. Compute the quantity the shader actually sees.
tags: [mistake, testing, fixture, shading]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What happened

The first `specocc` run compared the GPU with the exact integral at the
nominal N.V of each quad and found a 0.083 mean error, with a pattern
like a shifted N.V. The Forward+ scene shader forms the view vector from
the fragment position toward the camera position for every projection,
so quads 3 units off-axis from a camera 10 units away saw N.V shifted by
up to 17 degrees. Reporting each quad's real N.V brought the error to
0.0016.

# Rule

In a fixture, derive every input from what the shader computes, not from
what the scene setup intends. When a GPU result disagrees with a
reference in a smooth, structured way, check the fixture's inputs before
the code under test.
