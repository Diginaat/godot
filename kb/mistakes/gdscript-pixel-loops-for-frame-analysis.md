---
type: Mistake
title: Analyzing whole frames with GDScript pixel loops
description: The contact shadow view first compared five 1024x768 frames with Image.get_pixel loops in GDScript; every run hit the 120 s timeout and a background batch was lost. Dump raw float frames and analyze them in numpy.
tags: [mistake, testing, gdscript, tooling]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-06T00:00:00Z }
---

# What happened

`_run_contact` looped over every pixel of five frames per light with
`get_pixel`. At about 4 million calls per light the runs never finished
inside the timeout, and five runs were wasted before the cause was
clear.

# Rule

The engine view captures; a script analyzes. Save frames as raw float32
(`_save_raw` in `main.gd`: width, height, RGBA rows) and compare them in
numpy (`tools/contact_check.py`). No EXR module is installed on the test
machine, so raw is the dependency-free format.
