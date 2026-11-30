# OSC-GI limitations

Measured against the path tracer where a number is given (BENCHMARKS.md).

Platform:

- Vulkan with ray queries and buffer device addresses only; the fork's
  D3D12 driver has no ray tracing (D7). No software tracing (D15).
- Forward+ only.

Light:

- The raster pass shades direct light with Godot's Burley diffuse, the
  path tracer with Lambert: about 8% brighter in the room view. OSC-GI's
  own bounce light is Lambert.
- Secondary entries hold diffuse light only: light that bounces off
  metals and mirrors before it reaches a surface is missing (the path
  tracer has it).
- Glossy reflections come from each entry's SH (D12): rougher than 0.6
  they fall back to the environment's specular light scaled by the
  pixel's indirect light. Sharp reflection rays below the roughness
  threshold need `sharp_reflections` (High and above).
- Transparent materials and volumes are not lit by OSC-GI.

Geometry:

- Seams at island borders, because filtering stops there (paper figure
  10). Islands split large flat surfaces every 256 entries.
- Surfaces without islands take the coarse world grid (D5): MultiMesh,
  particles, procedural geometry, triangle strips, cluster LOD streamed
  surfaces, skinned, blend-shape and vertex-animated meshes. The
  MultiMesh stress view is the weakest view (24.7 dB).
- Foliage owns entries by default: a forest of 2,400 leaf cards takes
  104 MiB of cache and 2.1 ms at 1080p. `foliage_world_grid` cuts that
  to 30 MiB and 1.15 ms at 4.7 dB less quality (D17).
- The island builder can produce folds on surfaces that curl back within
  the normal cone; they are counted (`overlapping_cell_count`) but not
  yet split.
- Welding by quantized position can leave two vertices a hair apart on
  either side of a cell boundary unwelded; that splits an island, it
  never merges surfaces.

Materials at ray hits (D16):

- StandardMaterial3D: albedo, ORM metallic and emission textures, alpha
  scissor and blend, as the path tracer's standard hit group. Normal
  maps and vertex colors are not used at hits (the path tracer's
  standard hit group uses no vertex colors either).
- ShaderMaterial: only what the path tracer extracts for it (albedo
  color, a `hint_albedo` texture for alpha); the path tracer runs the
  shader's code at its hits, OSC-GI does not.

Memory and streaming:

- When instances are freed and rebuilt (level streaming), their old
  entries stay until the cache lifetime evicts them: live blocks double
  for a moment after a large reload (BENCHMARKS.md, Streaming).
