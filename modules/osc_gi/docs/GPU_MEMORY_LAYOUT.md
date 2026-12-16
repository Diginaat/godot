# OSC-GI GPU memory layout

Built layout (2026-12-17), rendering/osc_gi_cache.cpp: per entry 864
bytes (surface 32, radiance 64 x 8, SH and filtered SH 2 x 9 x 16,
material 32), per block 4 entries + meta 16 + free list 4 + 2 table
slots 8; scratch for 16384 secondary updates (8 MiB); world grid 68
bytes per cell (key 4, total irradiance, point, normal and indirect irradiance
4 x 16), at most 1/16 of the budget. Medium (192 MiB): 52,820 blocks and
131,072 grid cells (8.5 MiB). Material textures for ray hits are the path tracer's
(no copy; one uniform set, D16).
GPU key: hi = slot (19 bits) << 13 | back side << 12 | secondary << 11 |
mip << 7 | island bits 16..22; lo = island bits 0..15 << 16 | block y << 8
| block x.

The planning notes below were written before it was built.

The CPU supplies `OSC_GRID_STRIDE` from `OSCGI::GRID_DATA_STRIDE`; buffer
allocation and budgeting derive from it. Per-pixel metadata is RGBA32F:
bilinear coordinates, world cell + 1 (zero means absent), surface coverage.
Float32 exactly represents all cell indices at the current maximum capacity.

**Planned** (Phase 3). Sizes are per cache entry unless noted; a block is
4 entries.

## Paper reference [paper]

Primary 1134 B, secondary 1076 B per entry: two 8 x 8 half4 arrays (one
for filtering), position and normal in fp32, SH (54 B, primary), four
64-bit neighbor addresses (primary), reservoir (28 B, secondary).

## Proposed layout (structure of arrays)

Hot metadata apart from the large payloads, so allocation, scheduling
and lookups touch little memory.

| Buffer | Per | Format | Bytes | Notes |
| --- | --- | --- | --- | --- |
| Hash table | slot | 2 x u32 key, u32 handle, u32 pad | 16 | Open addressing, load <= 0.5, so 2 slots per block. |
| Block meta | block | u32 key lo/hi, last used frame, flags | 16 | Flags: new, invalidated, primary/secondary. |
| Free list | block | u32 | 4 | Stack + atomic counter. |
| Entry surface | entry | fp32 position (object space), oct16 normal, u32 triangle | 24 | Written on first access per frame (paper). |
| Entry state | entry | u16 sample count, u16 age, fp16 variance, u32 neighbor handles x 4 | 24 | 32-bit handles instead of 64-bit pointers (D4). |
| Radiance | entry | 64 x RGBA16F (rgb radiance, a hit distance) | 512 | Persistent. |
| SH | primary entry | 9 x RGB16F | 54 -> 64 | Diffuse resolve. |
| Reservoir | secondary entry | light id, weight sum, W, M | 32 | ReSTIR DI (Phase 6). |
| Filter scratch | updated entry | 64 x RGBA16F | 512 | Transient, sized by the update budget, not by live entries. |

Persistent per entry: about 640 B primary, 600 B secondary, against the
paper's 1134 and 1076 B, because the filter copy only exists for entries
updated this frame [hypothesis: the separable filter needs neighbors'
unfiltered values; if a full second copy is needed it comes back].

At 192 MiB (Medium): about 300k primary-sized entries. The paper used
32 to 224 MB primary and 55 to 456 MB secondary at 1080p, so the
Medium budget will force coarser mips than the paper in large scenes.
Measure before fixing the presets.

## Further reductions to measure

- RGB9E5 or R11G11B10F radiance (4 B instead of 8 per texel) with hit
  distance in a separate 8-bit log buffer: 512 -> 320 B. Risk: banding
  in dark interiors; compare FLIP against RGBA16F.
- Secondary entries at 4 x 4 directions far from the camera.

## Alignment

All structs std430, 16-byte aligned; CPU mirrors get `static_assert`
sizes (as `RT_GeometryData` in `render_raytracing.h`).
