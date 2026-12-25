# Successes

* [Linux .NET editor with CUDA PhysX, Blast, and Flow](/successes/linux-cuda-mono-editor.md) - source build and C# smoke check on an RTX 3060

* [One light per color channel](/successes/one-light-per-color-channel.md) - red, green and blue lights give three single-light images in one frame and catch per-light index mix-ups
* [Independent numpy integration as the atmosphere oracle](/successes/independent-numeric-atmosphere-reference.md) - per-direction and per-distance comparison found a horizon bug, a froxel blend error and an undersized table; degrade the reference to the engine resolution to locate a cause

* [Analytic step response at two frame rates](/successes/analytic-step-response-check.md) - step the input, compare per-frame output with the closed form at 30 and 120 fps; shows rate errors and frame lag

* [Two independent references for a GPU color transform](/successes/independent-oracle-for-gpu-transform.md) - spec-written float64 reference checked against OpenColorIO, GLSL emulated in float64, then GPU readback; each stage isolates one kind of bug

* [Specialization constant for a rarely used light path](/successes/spec-constant-for-rare-shader-path.md) - gate code most frames never run (sized lights) per frame, like cluster_has_area_light; point lights back to baseline

* [Parallel phase with a serial follow-up](/successes/parallel-phase-serial-followup.md) - worker threads for what each item owns, the main thread for shared state; scene cull 100k 41.1 to 22.8 ms
* [Control build for code-layout effects](/successes/control-build-for-layout-effects.md) - build the same source with the change switched off; compare against that, not only the old build
* [Actual-container A/B without checkout switches](/successes/actual-container-ab-bench.md) - isolated HEAD snapshots, correctness and allocation checks, alternating samples; caught numeric-container regressions before publication

Approaches that worked in this project and are worth reusing: what was
done, why it worked, and when to use it again. Add one whenever something
works clearly better than what came before. Mistakes are in
[mistakes](/mistakes/).

* [Locate a crash in a production build without symbols](/successes/map-file-crash-location.md) - relink with /MAP, resolve offsets, dumpbin the faulting instruction, absolute-path checkpoint logs
* [Inspect indirect commands before drawing](/successes/inspect-indirect-before-draw.md) - reproduce invalid GPU counts safely, then prove material pixels on real backends

* [Reflection atlas layers on demand](/successes/reflection-atlas-on-demand.md) - 512 MB to 47 MB for one probe, growth copies layers
* [Sample-driven probe scheduling](/successes/sample-driven-scheduling.md) - DDGI follows light changes about 8% faster at no measurable cost
* [Least-squares baking](/successes/least-squares-bake.md) - baked GI error against a finer bake roughly halved, from a talk's idea in two builds
* [Measuring the response to a change](/successes/step-response-instead-of-startup.md) - converge, step one input, trace: repeats within a few frames
* [One editor copy per variant](/successes/editor-copy-per-variant.md) - A/B tests without rebuilding
* [Side work in its own small pass](/successes/separate-small-pass.md) - 0.03 ms instead of 0.05 ms in the hot shader
* [Render graph switches to narrow a GPU problem](/successes/env-switch-bisect.md) - ordering vs data in two runs
* [Sync points at labels to place a render graph hazard](/successes/sync-point-at-labels.md) - one build, one run per label
* [A real game level in the test suite](/successes/game-level-test.md) - finds visual problems the synthetic scenes miss
* [Near-field rays fixed the lagging bounce-light blob](/successes/near-field-rays.md) - short rays with the probe-ray shading, small filter, probes as far field
* [Interleaved in-process A/B for shader cost](/successes/interleaved-gpu-time-ab.md) - rotated states in one process, median of block medians, A/A pair as noise floor
