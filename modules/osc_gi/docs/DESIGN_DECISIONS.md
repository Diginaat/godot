# OSC-GI design decisions

Each decision: what, why, alternatives, and what would change it.

## D1. Equal-area concentric hemisphere mapping (2026-11-30)

What: entries store 8 x 8 directions on the hemisphere around the entry
normal, mapped with Shirley-Chiu concentric square-to-disk plus Lambert's
equal-area lift (Clarberg 2008).

Why: every texel covers exactly 2 pi / 64 sr, so integrals are plain sums
and texel sampling pdfs are p / (2 pi / 64). Verified: 640k uniform
directions land within 5% of the mean count in every texel.

Alternatives: octahedral hemisphere (texel solid angles vary about 2x,
needs weights everywhere); SH only (cannot hold sharp light, the paper
uses SH only for diffuse resolve).

Sums use per-texel integrals (mean direction, mean SH basis), not texel
centers: centers overestimate irradiance by 3% at 8 x 8, which would add
light at every bounce (found by the unit test, 2026-11-30).

Revisit if: the GPU cost of the inverse mapping (atan2, sqrt) shows up in
profiles; a lookup table of 64 directions is the fallback.

## D2. Own island builder instead of xatlas (2026-11-30)

What: `OSCGISurfaceIslandBuilder`: region growing in a normal cone, plane
projection, per-island cache spaces, no packing.

Why: `modules/xatlas_unwrap` builds only for the editor, and games need
islands for procedural and streamed meshes. OSC-GI islands also need no
packing: keys name islands directly.

Alternatives: xatlas at import time (better charts, editor only, still
possible as an optional import step); one island per triangle (seams
everywhere, paper figure 10).

Revisit if: seams at island borders are visible in the test scenes; then
add xatlas charts at import, or adjacency-aware filtering across islands.

## D3. Island-local cache spaces (2026-11-30)

What: each island has its own rectangle per mip; keys include the island.

Why: no atlas packing, no wasted space between charts, and the spatial
filter cannot cross an island border by construction.

Cost: 20 bits of the 64-bit key; islands limited to 256 entries per side
(512 blocks would not fit 8 bits); large flat surfaces split into several
islands (a seam every 12.8 m at 5 cm entries).

## D4. 32-bit handles with generations (2026-11-30)

What: block handles of 24-bit slot + 8-bit generation instead of the
paper's 64-bit addresses (its neighbor pointers).

Why: half the size of neighbor links, and a stale handle is detected
instead of reading recycled memory. 16M blocks is far above any budget.

Risk: an 8-bit generation repeats after 256 reuses of a slot; the
directory drops keys on eviction so no live structure keeps an old
handle that long.

## D5. World-space fallback next to the on-surface caches (2026-11-30, proposed)

What: a spatial hash grid (position + normal octant, distance-scaled
cells) of outgoing radiance, written by secondary updates, read only where
no valid secondary entry exists; DDGI as far field where present.

Why: covers the frame-delay gap of new secondary entries, the far field
beyond the GI distance, foliage policy and future software tracing
(RESEARCH.md section 4). Unity's Distance Fallback, Lumen's world radiance
cache and GI-1.0's hash grid play the same role.

Rule: never blended over a valid on-surface entry, so it cannot add leaks
where the on-surface cache works.

Revisit after Phase 5: measure the dark frames after disocclusion with
and without it.

## D6. Visibility from ray queries first (2026-11-30, proposed)

What: identify the surface under each pixel by a ray query from the
camera to the depth buffer's point, instead of a new prepass attachment.

Why: no change to the Forward+ prepass shaders, whose variants are
grouped and skipped per material (docs/shader-permutations); one ray per
pixel is cheap on RT hardware.

Risk: raster and BLAS can disagree (LOD, alpha test, vertex animation);
the ray must accept hits within a depth tolerance. If mismatches are
common, add a primitive ID attachment to the prepass instead.

## D7. Vulkan only at first (2026-11-30)

The fork's D3D12 driver has no ray tracing (CUSTOM_BUILD.md, Known
limitations). OSC-GI follows the path tracer and DDGI: Vulkan, ray query
and buffer device address required (`OSCGICapabilities`).
