# Agent rules for modules/osc_gi

OSC-GI is an on-surface radiance cache GI (Tatzgern et al. 2024). Start
with [docs/README.md](docs/README.md) and
[docs/IMPLEMENTATION_STATUS.md](docs/IMPLEMENTATION_STATUS.md); the
repository-wide rules in the root AGENTS.md and CUSTOM_BUILD.md apply.

## Architecture rules

- Keep the two-level design: primary entries store incoming radiance,
  secondary entries store outgoing radiance. Never store shaded color in
  the primary cache.
- Reuse the renderer's ray tracing state (`RenderRaytracing`: TLAS,
  geometry, materials, lights, emitters). No second instance database,
  BVH or material system.
- Layout constants live in `core/osc_gi_types.h`; user settings in
  `core/osc_gi_settings.*`. No magic numbers elsewhere.
- CPU and GPU must agree: `core/radiance_hemisphere.h` and
  `cache/cache_block_pool.*` are the specifications of the shaders. Change
  both together and keep the unit tests passing.
- Off or unsupported means no buffers and no dispatches.
- Never mark something done in the docs before it is built and tested.

## Code

- Godot style (tabs, `p_`/`r_` prefixes, license header), comments that
  explain why, not what.
- New files go in `core/`, `cache/`, `geometry/`, `rendering/`,
  `shaders/`, and must be added to `SCsub` when it is a new folder.

## Build and test

```
python -m SCons platform=windows target=editor production=yes
python -m SCons platform=windows target=editor production=yes tests=yes object_prefix=t_ extra_suffix=tests
bin\godot.windows.editor.x86_64.tests.console.exe --test --test-case="*OSCGI*"
```

Run from PowerShell (CUSTOM_BUILD.md). The tests build uses its own
objects, so it does not slow the normal build.

## Records

After each step: update docs/IMPLEMENTATION_STATUS.md, docs/CHANGELOG.md,
docs/DESIGN_DECISIONS.md (for choices) and the knowledge base
(kb/osc-gi/, kb/log.md) in the same commit.
