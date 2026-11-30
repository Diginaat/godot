/**************************************************************************/
/*  surface_islands.cpp                                                   */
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

#include "surface_islands.h"

#include "../cache/cache_block_pool.h"
#include "../core/radiance_hemisphere.h"

#include "core/math/aabb.h"
#include "core/math/vector3i.h"
#include "core/templates/hash_map.h"
#include "core/templates/hashfuncs.h"
#include "core/templates/sort_array.h"
#include "core/variant/variant.h"

namespace {

struct TriangleAreaGreater {
	const float *areas = nullptr;
	// Larger triangles seed first; ties by index keep the result
	// deterministic across runs and platforms.
	bool operator()(uint32_t p_a, uint32_t p_b) const {
		if (areas[p_a] != areas[p_b]) {
			return areas[p_a] > areas[p_b];
		}
		return p_a < p_b;
	}
};

uint64_t edge_key(uint32_t p_a, uint32_t p_b) {
	const uint32_t lo = MIN(p_a, p_b);
	const uint32_t hi = MAX(p_a, p_b);
	return (uint64_t(hi) << 32) | lo;
}

} // namespace

uint64_t OSCGISurfaceIslandBuilder::hash_geometry(const Vector<Vector3> &p_positions, const Vector<int> &p_indices) {
	const uint32_t h_positions = hash_murmur3_buffer(p_positions.ptr(), p_positions.size() * int(sizeof(Vector3)), 0x6f736367);
	const uint32_t h_indices = hash_murmur3_buffer(p_indices.ptr(), p_indices.size() * int(sizeof(int)), h_positions);
	return (uint64_t(h_positions) << 32) | h_indices;
}

Error OSCGISurfaceIslandBuilder::build(const Vector<Vector3> &p_positions, const Vector<int> &p_indices, const OSCGIIslandBuildParams &p_params, OSCGISurfaceIslands &r_islands) {
	r_islands = OSCGISurfaceIslands();
	ERR_FAIL_COND_V_MSG(!(p_params.texel_size > 0.0f), ERR_INVALID_PARAMETER, "OSC-GI island texel size must be positive.");
	// Two entries per block side: at most 2^BLOCK_COORD_BITS blocks per side.
	const uint32_t entry_limit = OSCGI::BLOCK_ENTRIES_PER_SIDE << OSCGICacheKey::BLOCK_COORD_BITS;
	ERR_FAIL_COND_V_MSG(p_params.max_island_entries < 1 || p_params.max_island_entries > entry_limit, ERR_INVALID_PARAMETER, vformat("OSC-GI max_island_entries must be within 1 and %d.", entry_limit));

	const int vertex_count = p_positions.size();
	const bool indexed = !p_indices.is_empty();
	const int corner_count = indexed ? p_indices.size() : vertex_count;
	ERR_FAIL_COND_V_MSG(corner_count % 3 != 0, ERR_INVALID_DATA, "OSC-GI islands need a triangle list.");
	const uint32_t triangle_count = uint32_t(corner_count / 3);
	if (indexed) {
		for (int i = 0; i < corner_count; i++) {
			ERR_FAIL_INDEX_V_MSG(p_indices[i], vertex_count, ERR_INVALID_DATA, "OSC-GI island input has an index out of range.");
		}
	}

	r_islands.texel_size = p_params.texel_size;
	r_islands.source_hash = hash_geometry(p_positions, p_indices);
	r_islands.triangle_island.resize(triangle_count);
	r_islands.triangle_coords.resize(triangle_count * 3);
	for (uint32_t t = 0; t < triangle_count; t++) {
		r_islands.triangle_island[t] = OSCGI::INVALID_ISLAND;
	}
	if (triangle_count == 0) {
		return OK;
	}

	const Vector3 *positions = p_positions.ptr();
	const int *indices = p_indices.ptr();
	auto corner_vertex = [&](uint32_t p_triangle, uint32_t p_corner) -> uint32_t {
		const uint32_t corner = p_triangle * 3 + p_corner;
		return indexed ? uint32_t(indices[corner]) : corner;
	};

	AABB bounds(positions[0], Vector3());
	for (int i = 1; i < vertex_count; i++) {
		bounds.expand_to(positions[i]);
	}
	const float diagonal = bounds.size.length();
	const float weld_epsilon = MAX(diagonal * p_params.weld_tolerance, 1e-12f);

	// Weld by quantized position, so triangles split at material or normal
	// seams still count as neighbors. Points on either side of a
	// quantization boundary stay apart; that only splits an island, it
	// never merges unrelated surfaces.
	LocalVector<uint32_t> welded;
	welded.resize(vertex_count);
	{
		HashMap<Vector3i, uint32_t> id_by_cell;
		for (int i = 0; i < vertex_count; i++) {
			const Vector3 q = (positions[i] - bounds.position) / weld_epsilon;
			const Vector3i cell(int32_t(Math::floor(q.x)), int32_t(Math::floor(q.y)), int32_t(Math::floor(q.z)));
			HashMap<Vector3i, uint32_t>::Iterator it = id_by_cell.find(cell);
			if (it) {
				welded[i] = it->value;
			} else {
				const uint32_t id = id_by_cell.size();
				id_by_cell.insert(cell, id);
				welded[i] = id;
			}
		}
	}

	// Face normals and areas. A triangle with no measurable area has no
	// normal to project along: it is rejected and never gets cache space.
	LocalVector<Vector3> normals;
	LocalVector<float> areas;
	LocalVector<bool> valid;
	normals.resize(triangle_count);
	areas.resize(triangle_count);
	valid.resize(triangle_count);
	const float min_double_area = diagonal * diagonal * 1e-12f;
	for (uint32_t t = 0; t < triangle_count; t++) {
		const Vector3 a = positions[corner_vertex(t, 0)];
		const Vector3 b = positions[corner_vertex(t, 1)];
		const Vector3 c = positions[corner_vertex(t, 2)];
		const Vector3 n = (b - a).cross(c - a);
		const float double_area = n.length();
		const bool ok = Math::is_finite(double_area) && double_area > min_double_area;
		valid[t] = ok;
		areas[t] = ok ? double_area * 0.5f : 0.0f;
		normals[t] = ok ? n / double_area : Vector3(0, 0, 1);
		if (!ok) {
			r_islands.rejected_triangle_count++;
		}
	}

	// Neighbors across shared (welded) edges; non-manifold edges connect
	// every triangle on them.
	LocalVector<LocalVector<uint32_t>> neighbors;
	neighbors.resize(triangle_count);
	{
		HashMap<uint64_t, LocalVector<uint32_t>> triangles_by_edge;
		for (uint32_t t = 0; t < triangle_count; t++) {
			if (!valid[t]) {
				continue;
			}
			for (uint32_t e = 0; e < 3; e++) {
				const uint32_t va = welded[corner_vertex(t, e)];
				const uint32_t vb = welded[corner_vertex(t, (e + 1) % 3)];
				if (va == vb) {
					continue;
				}
				LocalVector<uint32_t> &on_edge = triangles_by_edge[edge_key(va, vb)];
				for (uint32_t other : on_edge) {
					neighbors[t].push_back(other);
					neighbors[other].push_back(t);
				}
				on_edge.push_back(t);
			}
		}
	}

	LocalVector<uint32_t> seed_order;
	for (uint32_t t = 0; t < triangle_count; t++) {
		if (valid[t]) {
			seed_order.push_back(t);
		}
	}
	{
		SortArray<uint32_t, TriangleAreaGreater> sorter;
		sorter.compare.areas = areas.ptr();
		sorter.sort(seed_order.ptr(), seed_order.size());
	}

	const float cos_limit = Math::cos(Math::deg_to_rad(CLAMP(p_params.max_normal_angle_degrees, 0.0f, 89.0f)));
	// The extent limit leaves room for the half-entry margin on each side.
	const float max_extent = float(p_params.max_island_entries - 1) * p_params.texel_size;

	for (uint32_t seed : seed_order) {
		if (r_islands.triangle_island[seed] != OSCGI::INVALID_ISLAND) {
			continue;
		}
		const uint32_t island_index = r_islands.islands.size();
		OSCGISurfaceIslands::Island island;
		island.axis_normal = normals[seed];
		OSCGI::tangent_frame(island.axis_normal, island.axis_u, island.axis_v);
		island.first_triangle = r_islands.island_triangles.size();

		Vector2 extent_min = Vector2(1, 1) * float(Math::INF);
		Vector2 extent_max = Vector2(-1, -1) * float(Math::INF);
		auto project = [&](uint32_t p_vertex) -> Vector2 {
			const Vector3 p = positions[p_vertex];
			return Vector2(p.dot(island.axis_u), p.dot(island.axis_v));
		};
		auto fits = [&](uint32_t p_triangle, Vector2 &r_min, Vector2 &r_max) -> bool {
			r_min = extent_min;
			r_max = extent_max;
			for (uint32_t k = 0; k < 3; k++) {
				const Vector2 q = project(corner_vertex(p_triangle, k));
				r_min = r_min.min(q);
				r_max = r_max.max(q);
			}
			const Vector2 extent = r_max - r_min;
			return extent.x <= max_extent && extent.y <= max_extent;
		};

		// Breadth-first growth over the island's own triangle list.
		Vector2 seed_min;
		Vector2 seed_max;
		fits(seed, seed_min, seed_max); // A single triangle larger than the limit still forms its own island.
		extent_min = seed_min;
		extent_max = seed_max;
		r_islands.triangle_island[seed] = island_index;
		r_islands.island_triangles.push_back(seed);
		for (uint32_t cursor = island.first_triangle; cursor < r_islands.island_triangles.size(); cursor++) {
			const uint32_t t = r_islands.island_triangles[cursor];
			for (uint32_t n : neighbors[t]) {
				if (r_islands.triangle_island[n] != OSCGI::INVALID_ISLAND || !valid[n]) {
					continue;
				}
				if (r_islands.island_triangles.size() - island.first_triangle >= p_params.max_island_triangles) {
					break;
				}
				if (normals[n].dot(island.axis_normal) < cos_limit) {
					continue;
				}
				Vector2 new_min;
				Vector2 new_max;
				if (!fits(n, new_min, new_max)) {
					continue;
				}
				extent_min = new_min;
				extent_max = new_max;
				r_islands.triangle_island[n] = island_index;
				r_islands.island_triangles.push_back(n);
			}
		}
		island.triangle_count = r_islands.island_triangles.size() - island.first_triangle;

		// Island coordinates: half an entry of margin on each side, so
		// bilinear lookups near the border stay inside the island.
		const Vector2 origin_2d = extent_min - Vector2(0.5f, 0.5f) * p_params.texel_size;
		const Vector2 extent_entries = (extent_max - extent_min) / p_params.texel_size;
		// The small tolerance keeps float error from adding an entry (1 m at
		// 0.1 m per entry is 10 entries, not 10.0000005).
		island.size_entries = Vector2i(MAX(1, int(Math::ceil(extent_entries.x - 1e-3f)) + 1), MAX(1, int(Math::ceil(extent_entries.y - 1e-3f)) + 1));
		while (island.min_mip + 1 < OSCGI::MAX_MIP_LEVELS) {
			const Vector2i at_mip = island.get_size_entries_at_mip(island.min_mip);
			if (uint32_t(MAX(at_mip.x, at_mip.y)) <= p_params.max_island_entries) {
				break;
			}
			island.min_mip++;
		}
		island.origin = island.axis_u * origin_2d.x + island.axis_v * origin_2d.y;
		for (uint32_t i = 0; i < island.triangle_count; i++) {
			const uint32_t t = r_islands.island_triangles[island.first_triangle + i];
			for (uint32_t k = 0; k < 3; k++) {
				r_islands.triangle_coords[t * 3 + k] = (project(corner_vertex(t, k)) - origin_2d) / p_params.texel_size;
			}
		}

		_build_cell_lists(r_islands, island);
		r_islands.islands.push_back(island);
	}

	return OK;
}

void OSCGISurfaceIslandBuilder::_build_cell_lists(OSCGISurfaceIslands &r_islands, OSCGISurfaceIslands::Island &r_island) {
	// Cell size. The lists make the lookup exact at any cell size; the size
	// only trades lookup cost against memory. Aim at about two triangles per
	// cell: cell area near the island's mean triangle area, never finer than
	// the paper's triangle ID resolution (mip bias -2: 4 cells per entry
	// side) and never coarser than 64 entries. A dense grid at a fixed
	// resolution would grow with surface area instead (a 100 m terrain at
	// 5 cm entries: 64M cells).
	double triangle_area = 0.0; // In entries squared.
	for (uint32_t i = 0; i < r_island.triangle_count; i++) {
		const Vector2 *c = r_islands.triangle_coords.ptr() + r_islands.island_triangles[r_island.first_triangle + i] * 3;
		triangle_area += 0.5 * Math::abs(double((c[1] - c[0]).cross(c[2] - c[0])));
	}
	const double mean_area = triangle_area / MAX(r_island.triangle_count, 1u);
	const float finest = float(OSCGI::TRIANGLE_CELLS_PER_ENTRY_SIDE);
	r_island.cells_per_entry = CLAMP(float(1.0 / Math::sqrt(MAX(mean_area, 1e-12))), 1.0f / 64.0f, finest);
	r_island.cell_grid_size = Vector2i(MAX(1, int(Math::ceil(r_island.size_entries.x * r_island.cells_per_entry))), MAX(1, int(Math::ceil(r_island.size_entries.y * r_island.cells_per_entry))));
	const uint32_t cell_count = uint32_t(r_island.cell_grid_size.x * r_island.cell_grid_size.y);

	auto cell_range = [&](uint32_t p_triangle, Vector2i &r_lo, Vector2i &r_hi) {
		const Vector2 *c = r_islands.triangle_coords.ptr() + p_triangle * 3;
		const Vector2 lo = c[0].min(c[1]).min(c[2]) * r_island.cells_per_entry;
		const Vector2 hi = c[0].max(c[1]).max(c[2]) * r_island.cells_per_entry;
		r_lo = Vector2i(CLAMP(int(Math::floor(lo.x)), 0, r_island.cell_grid_size.x - 1), CLAMP(int(Math::floor(lo.y)), 0, r_island.cell_grid_size.y - 1));
		r_hi = Vector2i(CLAMP(int(Math::floor(hi.x)), 0, r_island.cell_grid_size.x - 1), CLAMP(int(Math::floor(hi.y)), 0, r_island.cell_grid_size.y - 1));
	};

	// Two passes over the triangles' bounding boxes (conservative: a list
	// may hold a triangle that misses the cell, never miss one that
	// touches it): count per cell, prefix sum, fill.
	r_island.first_cell = r_islands.cell_offsets.size();
	r_islands.cell_offsets.resize(r_island.first_cell + cell_count + 1);
	uint32_t *offsets = r_islands.cell_offsets.ptr() + r_island.first_cell;
	for (uint32_t c = 0; c <= cell_count; c++) {
		offsets[c] = 0;
	}
	for (uint32_t i = 0; i < r_island.triangle_count; i++) {
		Vector2i lo;
		Vector2i hi;
		cell_range(r_islands.island_triangles[r_island.first_triangle + i], lo, hi);
		for (int y = lo.y; y <= hi.y; y++) {
			for (int x = lo.x; x <= hi.x; x++) {
				offsets[y * r_island.cell_grid_size.x + x + 1]++;
			}
		}
	}
	const uint32_t list_start = r_islands.cell_triangles.size();
	offsets[0] = list_start;
	for (uint32_t c = 0; c < cell_count; c++) {
		offsets[c + 1] += offsets[c];
	}
	r_islands.cell_triangles.resize(offsets[cell_count]);
	LocalVector<uint32_t> fill;
	fill.resize(cell_count);
	for (uint32_t c = 0; c < cell_count; c++) {
		fill[c] = offsets[c];
	}
	for (uint32_t i = 0; i < r_island.triangle_count; i++) {
		const uint32_t t = r_islands.island_triangles[r_island.first_triangle + i];
		Vector2i lo;
		Vector2i hi;
		cell_range(t, lo, hi);
		for (int y = lo.y; y <= hi.y; y++) {
			for (int x = lo.x; x <= hi.x; x++) {
				r_islands.cell_triangles[fill[y * r_island.cell_grid_size.x + x]++] = t;
			}
		}
	}

	// Folds: a cell center strictly inside two triangles of one island (the
	// normal cone did not prevent it). Centers on a shared edge do not count.
	const float interior = 1e-3f;
	for (int y = 0; y < r_island.cell_grid_size.y; y++) {
		for (int x = 0; x < r_island.cell_grid_size.x; x++) {
			const uint32_t c = uint32_t(y * r_island.cell_grid_size.x + x);
			const Vector2 center = Vector2(x + 0.5f, y + 0.5f) / r_island.cells_per_entry;
			uint32_t inside = 0;
			for (uint32_t k = offsets[c]; k < offsets[c + 1]; k++) {
				const Vector2 *tc = r_islands.triangle_coords.ptr() + r_islands.cell_triangles[k] * 3;
				Vector3 w;
				if (OSCGISurfaceMapping::barycentric_2d(center, tc[0], tc[1], tc[2], w) && w.x > interior && w.y > interior && w.z > interior) {
					inside++;
				}
			}
			if (inside > 1) {
				r_islands.overlapping_cell_count++;
			}
		}
	}
}

uint64_t OSCGISurfaceIslands::get_memory_bytes() const {
	return uint64_t(islands.size()) * sizeof(Island) + uint64_t(triangle_island.size()) * sizeof(uint32_t) + uint64_t(triangle_coords.size()) * sizeof(Vector2) + uint64_t(island_triangles.size()) * sizeof(uint32_t) + uint64_t(cell_offsets.size()) * sizeof(uint32_t) + uint64_t(cell_triangles.size()) * sizeof(uint32_t);
}

bool OSCGISurfaceMapping::barycentric_2d(const Vector2 &p_point, const Vector2 &p_a, const Vector2 &p_b, const Vector2 &p_c, Vector3 &r_barycentric) {
	const Vector2 v0 = p_b - p_a;
	const Vector2 v1 = p_c - p_a;
	const Vector2 v2 = p_point - p_a;
	const float denominator = v0.x * v1.y - v1.x * v0.y;
	if (Math::abs(denominator) < 1e-20f) {
		return false;
	}
	const float inv = 1.0f / denominator;
	const float wb = (v2.x * v1.y - v1.x * v2.y) * inv;
	const float wc = (v0.x * v2.y - v2.x * v0.y) * inv;
	r_barycentric = Vector3(1.0f - wb - wc, wb, wc);
	return true;
}

bool OSCGISurfaceMapping::triangle_to_island(const OSCGISurfaceIslands &p_islands, uint32_t p_triangle, const Vector3 &p_barycentric, uint32_t &r_island, Vector2 &r_coord) {
	ERR_FAIL_UNSIGNED_INDEX_V(p_triangle, p_islands.triangle_island.size(), false);
	const uint32_t island = p_islands.triangle_island[p_triangle];
	if (island == OSCGI::INVALID_ISLAND) {
		return false;
	}
	const Vector2 *coords = p_islands.triangle_coords.ptr() + p_triangle * 3;
	r_island = island;
	r_coord = coords[0] * p_barycentric.x + coords[1] * p_barycentric.y + coords[2] * p_barycentric.z;
	return true;
}

bool OSCGISurfaceMapping::island_to_triangle(const OSCGISurfaceIslands &p_islands, uint32_t p_island, const Vector2 &p_coord, uint32_t &r_triangle, Vector3 &r_barycentric) {
	ERR_FAIL_UNSIGNED_INDEX_V(p_island, p_islands.islands.size(), false);
	const OSCGISurfaceIslands::Island &island = p_islands.islands[p_island];
	const uint32_t *offsets = p_islands.cell_offsets.ptr() + island.first_cell;
	const Vector2 cell_coord = p_coord * island.cells_per_entry;
	const int cx = CLAMP(int(Math::floor(cell_coord.x)), 0, island.cell_grid_size.x - 1);
	const int cy = CLAMP(int(Math::floor(cell_coord.y)), 0, island.cell_grid_size.y - 1);

	// The triangle containing the point, from this cell's list. Outside all
	// of them (a gap, or the island margin): the nearest one over this cell
	// and its neighbors, measured by how far the weights fall below zero.
	uint32_t best_triangle = OSCGI::INVALID_TRIANGLE;
	Vector3 best_weights;
	float best_violation = float(Math::INF);
	for (int ring = 0; ring <= 1 && best_violation > 0.0f; ring++) {
		for (int y = cy - ring; y <= cy + ring; y++) {
			for (int x = cx - ring; x <= cx + ring; x++) {
				if (x < 0 || y < 0 || x >= island.cell_grid_size.x || y >= island.cell_grid_size.y) {
					continue;
				}
				if (ring > 0 && x != cx - ring && x != cx + ring && y != cy - ring && y != cy + ring) {
					continue; // Inner cells were searched in the previous ring.
				}
				const uint32_t c = uint32_t(y * island.cell_grid_size.x + x);
				for (uint32_t k = offsets[c]; k < offsets[c + 1]; k++) {
					const uint32_t t = p_islands.cell_triangles[k];
					const Vector2 *tc = p_islands.triangle_coords.ptr() + t * 3;
					Vector3 w;
					if (!barycentric_2d(p_coord, tc[0], tc[1], tc[2], w)) {
						continue;
					}
					const float violation = MAX(0.0f, -w.x) + MAX(0.0f, -w.y) + MAX(0.0f, -w.z);
					if (violation < best_violation) {
						best_violation = violation;
						best_triangle = t;
						best_weights = w;
						if (violation == 0.0f) {
							break;
						}
					}
				}
			}
		}
	}
	if (best_triangle == OSCGI::INVALID_TRIANGLE) {
		return false;
	}
	// Clamp into the triangle: the point the caller gets is always on it.
	Vector3 w = Vector3(MAX(best_weights.x, 0.0f), MAX(best_weights.y, 0.0f), MAX(best_weights.z, 0.0f));
	const float sum = w.x + w.y + w.z;
	if (!(sum > 1e-12f)) {
		return false;
	}
	r_triangle = best_triangle;
	r_barycentric = w / sum;
	return true;
}
