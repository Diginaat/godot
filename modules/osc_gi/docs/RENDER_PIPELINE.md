# OSC-GI render pipeline

OSC-GI runs in Forward+'s GI slot after the depth prepass and before the
opaque pass (`RenderGIProviderRD`, where DDGI would run). Its outputs are
the GI ambient and reflection buffers the opaque pass already reads. One
compute shader (`shaders/osc_gi_cache.glsl`) in ten modes;
`OSCGICache::process()` records them.

| # | Group (timestamp) | Mode | Work |
| --- | --- | --- | --- |
| 1 | OSC-GI Evict (first view only) | EVICT | Per block: free it after `cache_lifetime_frames` unused frames, put it back in the hash table, cut the history of moved instances, schedule its update (new and moved blocks now, the rest one frame in four, only blocks used last frame) |
| | | CLAMP | Trim the update counts to the (adaptive) limits; indirect dispatch arguments |
| 2 | OSC-GI Visibility (per view) | VISIBILITY | Per pixel: a ray from the camera to the depth buffer's surface gives the triangle; its island position at the requested mip gives the four entries around the pixel and bilinear weights; entries are allocated within the GI distance. Surfaces without islands get a world grid cell |
| 3 | OSC-GI Secondary (first view) | SECONDARY | Per scheduled secondary entry: light sources with shadow rays, emissive meshes, `secondary_rays` cosine rays into the secondary cache (or grid, or sky); temporal blend into a scratch buffer; feeds its world grid cell |
| | | COMMIT | Scratch to the radiance buffer (rays of step 3 read last frame's values, never one written in the same dispatch) |
| 4 | OSC-GI World Grid (first view) | GRID | Grid cells used last frame that no secondary entry fed: light, emissive and 4 bounce samples |
| 5 | OSC-GI Primary (first view) | PRIMARY | Per scheduled primary entry: one ray per direction texel (64) into the secondary cache, change detection, temporal blend, L2 SH |
| 6 | OSC-GI Filter (first view) | FILTER | SH blurred over the entry's island neighbors (`spatial_filter_radius`) |
| 7 | OSC-GI Resolve (per view) | RESOLVE or REFLECT | Ambient light from the four entries' filtered SH; with reflections, the same pass adds glossy (SH lobe) and sharp (GGX ray) reflections |

Synchronization:

- Each group has its own compute list with a GPU timestamp before it,
  and `OSC-GI Done` after the last; inside a group, barriers between
  modes. The timestamps also serve as fences: the render graph cannot
  move later work into the group (the DDGI lesson,
  kb/ddgi/findings/render-graph-bounce-loss.md).
- Allocation, scheduling and update counts stay on the GPU (storage
  buffers and indirect dispatch arguments); the CPU reads the counters
  back only with `--verbose`, every 120 frames.
- Per-frame resets on the GPU timeline: the hash table and the update
  counts are cleared and rebuilt by EVICT each frame.
