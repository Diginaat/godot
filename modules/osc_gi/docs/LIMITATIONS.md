# OSC-GI limitations

Current:

- It does not render yet (foundation only).

By design or inherited (to be confirmed when it renders):

- Vulkan with ray queries and buffer device addresses only; the fork's
  D3D12 driver has no ray tracing.
- Seams at island borders, because filtering stops there (paper figure
  10). Islands split large flat surfaces every 256 entries.
- Fine geometry (foliage) allocates many entries (paper, Bistro);
  planned foliage policy and world-space fallback (D5).
- Skinned, blend-shape and vertex-animated meshes: planned to receive
  light from the fallback without owning entries.
- Transparent materials and volumes are not lit by OSC-GI.
- Only triangle lists get islands; triangle strips, 2D meshes, surfaces
  whose indices are streamed by cluster LOD, MultiMesh and particles are
  skipped for now. Skinned and blend-shape meshes are skipped by design
  (they deform).
- Two-sided single-plane geometry: an island has one face normal, so the
  back side needs its own entries (a side bit in the cache key, planned
  with the GPU key layout). Until then the back side would share the
  front's light, as Unity's documented single-plane wall leak.
- The island builder can produce folds on surfaces that curl back within
  the normal cone; they are counted (`overlapping_cell_count`) but not
  yet split.
- Welding by quantized position can leave two vertices a hair apart on
  either side of a cell boundary unwelded; that splits an island, it
  never merges surfaces.
