/**************************************************************************/
/*  surface_islands.h                                                     */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the       */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

#include "../core/osc_gi_types.h"

#include "core/error/error_list.h"
#include "core/math/vector2.h"
#include "core/math/vector2i.h"
#include "core/math/vector3.h"
#include "core/templates/local_vector.h"
#include "core/templates/vector.h"

// Surface islands: the cache space of one mesh surface.
//
// An island is a connected set of triangles whose face normals stay within
// a cone around the island's axis, projected onto the plane across that
// axis. Each island has its own cache space, a rectangle of entries at mip
// 0 (finest) and half the size per side at each further mip level. Cache
// keys name the island directly (OSCGICacheKey::island), so islands never
// need packing into a shared atlas, and the spatial filter never crosses
// an island border (paper section 3.4).
//
// Why not xatlas: Godot's xatlas module is editor only, and games must
// prepare meshes at run time (procedural and streamed meshes). The paper's
// islands are also simpler than lightmap charts: connected, normal
// constrained, size limited, no packing. This builder does exactly that
// and nothing more. Material UVs and lightmap UVs are never touched; the
// result lives beside the mesh.
//
// Units: positions are in the mesh's object space. Island coordinates are
// in mip 0 entries: an entry is texel_size object-space units wide, and
// coordinate (x, y) lies in entry (floor(x), floor(y)).
//
// Thread safety: build() is a pure function of its inputs and may run on
// any WorkerThreadPool thread. The result is read only afterwards.
struct OSCGISurfaceIslands {
	// Bump when the layout or the algorithm changes, so serialized islands
	// built by an older version are rebuilt instead of misread.
	static constexpr uint32_t FORMAT_VERSION = 2; // 2: per-cell triangle lists.

	struct Island {
		// Projection frame in object space: island coordinate (x, y) is the
		// point origin + (axis_u * x + axis_v * y) * texel_size, projected
		// back onto the island's triangles along axis_normal.
		Vector3 origin;
		Vector3 axis_u;
		Vector3 axis_v;
		Vector3 axis_normal;

		Vector2i size_entries; // Mip 0 extent, at least 1 x 1.
		// Finest mip level cache entries may use on this island. Above 0 only
		// for islands wider than max_island_entries, which happens when one
		// triangle alone is that large: the island then starts at the level
		// where it fits the cache key's block coordinates.
		uint32_t min_mip = 0;
		uint32_t first_triangle = 0; // Into island_triangles.
		uint32_t triangle_count = 0;

		// Triangle lookup grid: each cell lists the triangles whose bounds
		// touch it, so cache space maps back to the exact triangle at any cell
		// size (the paper's decoupled triangle IDs at mip bias -2 approximate
		// this with one ID per cell). The cell size follows the triangle size,
		// between 4 cells per entry side (the paper's resolution) and one cell
		// per 64 entries, so memory grows with triangles, not with area.
		float cells_per_entry = 4.0;
		Vector2i cell_grid_size;
		uint32_t first_cell = 0; // Into cell_offsets (cell_count + 1 entries per island).

		Vector2i get_size_entries_at_mip(uint32_t p_mip) const {
			return Vector2i(MAX(1, (size_entries.x + (1 << p_mip) - 1) >> p_mip), MAX(1, (size_entries.y + (1 << p_mip) - 1) >> p_mip));
		}
	};

	float texel_size = 0.0;
	LocalVector<Island> islands;
	LocalVector<uint32_t> triangle_island; // Per source triangle; OSCGI::INVALID_ISLAND when rejected.
	LocalVector<Vector2> triangle_coords; // Three per source triangle, in island coordinates.
	LocalVector<uint32_t> island_triangles; // Source triangle indices, grouped by island.
	LocalVector<uint32_t> cell_offsets; // Per island: start of each cell's list in cell_triangles, plus the end.
	LocalVector<uint32_t> cell_triangles; // Source triangle indices per cell.

	uint32_t rejected_triangle_count = 0; // Degenerate (no area) triangles.
	uint32_t overlapping_cell_count = 0; // Cell centers inside two triangles of one island (folds; should be 0).
	uint64_t source_hash = 0; // Of the positions and indices it was built from.

	bool is_empty() const { return islands.is_empty(); }
	uint64_t get_memory_bytes() const;
};

struct OSCGIIslandBuildParams {
	// Object-space size of a mip 0 entry. The finest primary cache level
	// the renderer will use on this mesh; coarser levels come from mips.
	float texel_size = 0.05;

	// Largest angle between a triangle's face normal and its island's axis.
	// Larger values give fewer, more distorted islands (fewer filter seams,
	// paper figure 10); 90 or more would allow folds that overlap.
	float max_normal_angle_degrees = 50.0;

	// Island limits: triangles, and entries per side at mip 0. The entry
	// limit keeps block coordinates within OSCGICacheKey::BLOCK_COORD_BITS.
	uint32_t max_island_triangles = 8192;
	uint32_t max_island_entries = 256;

	// Vertices closer than this fraction of the mesh's bounding box
	// diagonal count as one, so triangles split at UV or normal seams stay
	// connected.
	float weld_tolerance = 1e-5;
};

class OSCGISurfaceIslandBuilder {
	static void _build_cell_lists(OSCGISurfaceIslands &r_islands, OSCGISurfaceIslands::Island &r_island);

public:
	// Builds the islands of one surface given as a triangle list.
	// p_indices may be empty for non-indexed geometry. Fails with
	// ERR_INVALID_DATA on out-of-range indices or a count not divisible by 3.
	static Error build(const Vector<Vector3> &p_positions, const Vector<int> &p_indices, const OSCGIIslandBuildParams &p_params, OSCGISurfaceIslands &r_islands);

	// Hash of the geometry, to tell whether stored islands are still valid.
	static uint64_t hash_geometry(const Vector<Vector3> &p_positions, const Vector<int> &p_indices);
};

// Both directions of the mapping between geometry and cache space.
namespace OSCGISurfaceMapping {

// Geometry to cache: where a point of a triangle (barycentric weights for
// its three corners) lies in its island. False for rejected triangles.
bool triangle_to_island(const OSCGISurfaceIslands &p_islands, uint32_t p_triangle, const Vector3 &p_barycentric, uint32_t &r_island, Vector2 &r_coord);

// Cache to geometry: the triangle containing an island coordinate, with
// barycentric weights, from the lookup grid. A point in no triangle (gaps,
// the island margin) takes the nearest triangle of its cell and the cells
// around it, with the weights clamped into it, so the point is always on
// the surface (never a ray origin inside geometry). False when no triangle
// is near.
bool island_to_triangle(const OSCGISurfaceIslands &p_islands, uint32_t p_island, const Vector2 &p_coord, uint32_t &r_triangle, Vector3 &r_barycentric);

// Barycentric weights of a 2D point in a 2D triangle, unclamped. False for
// a degenerate triangle.
bool barycentric_2d(const Vector2 &p_point, const Vector2 &p_a, const Vector2 &p_b, const Vector2 &p_c, Vector3 &r_barycentric);

} // namespace OSCGISurfaceMapping
