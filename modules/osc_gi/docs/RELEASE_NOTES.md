# OSC-GI release notes

## First version (2026-11-30, in development)

OSC-GI is an on-surface radiance cache global illumination for Forward+
on Vulkan with hardware ray tracing, after Tatzgern et al. 2024. It is
off by default: turn on Project Settings > Rendering > Global
Illumination > OSC GI > Enabled and the Environment's OSC GI > Enabled.

What it does:

- Multi-bounce diffuse indirect light from light stored on the surfaces
  of meshes: no probe grid, no light leaks through walls, no screen-space
  reprojection.
- Glossy reflections from the cached light, and sharp reflection rays on
  smooth surfaces at High and Ultra.
- Emissive surfaces light their surroundings, as in the path tracer.
- Ray hits read the material's textures and alpha test cutout materials.
- Moving objects keep their cached light on their surfaces and update
  quickly; streamed levels free their memory.
- A coarse world-space cache covers what has no surface cache:
  MultiMesh, particles, deforming meshes, far geometry.
- Memory stays within `cache_memory_budget_mib`; an optional GPU time
  budget lowers the update rates when needed.

Quality and cost (RTX 5070, BENCHMARKS.md): against the path tracer,
31 to 41 dB in the test scenes with brightness within 1 to 8%; 0.9 to
1.5 ms at 1080p at Low and Medium.

Known limits (LIMITATIONS.md): Vulkan only; no light bounced by metals
in the cache; MultiMesh and other surfaces without islands get coarser
light; dense foliage takes much cache memory unless
`foliage_world_grid` is on.

Decisions taken with measurements (DESIGN_DECISIONS.md): no software
tracing (D15), textures and alpha at ray hits (D16), foliage with its
own entries by default (D17).
