/**************************************************************************/
/*  test_osc_gi.h                                                         */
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

#include "../cache/cache_block_pool.h"
#include "../core/osc_gi_settings.h"
#include "../core/radiance_hemisphere.h"
#include "../geometry/mesh_surface_data.h"
#include "../geometry/surface_islands.h"

#include "core/math/random_pcg.h"
#include "scene/resources/3d/primitive_meshes.h"
#include "tests/test_macros.h"

namespace TestOSCGI {

// --- Directional layout --------------------------------------------------

TEST_CASE("[OSCGI] Hemisphere mapping round trips and stays on the hemisphere") {
	for (int y = 0; y <= 32; y++) {
		for (int x = 0; x <= 32; x++) {
			const Vector2 s(x / 32.0f, y / 32.0f);
			const Vector3 d = OSCGI::hemisphere_from_square(s);
			CHECK(d.length() == doctest::Approx(1.0f).epsilon(1e-4));
			CHECK(d.z >= -1e-6f);
			const Vector2 back = OSCGI::square_from_hemisphere(d);
			// The square's corners all map to the horizon; the rest round trips.
			if (d.z > 1e-3f) {
				CHECK(back.distance_to(s) < 1e-3f);
			}
		}
	}
}

TEST_CASE("[OSCGI] Every texel maps to its own direction") {
	for (uint32_t texel = 0; texel < OSCGI::HEMISPHERE_TEXELS; texel++) {
		CHECK(OSCGI::texel_from_direction(OSCGI::texel_direction(texel)) == texel);
	}
}

TEST_CASE("[OSCGI] Texels cover equal solid angles") {
	// Directions uniform in solid angle: z uniform in [0, 1], phi uniform.
	RandomPCG rng(1234);
	const uint32_t samples = 640000;
	uint32_t counts[OSCGI::HEMISPHERE_TEXELS] = {};
	for (uint32_t i = 0; i < samples; i++) {
		const float z = rng.randf();
		const float phi = float(Math::TAU) * rng.randf();
		const float r = Math::sqrt(MAX(0.0f, 1.0f - z * z));
		counts[OSCGI::texel_from_direction(Vector3(r * Math::cos(phi), r * Math::sin(phi), z))]++;
	}
	const float expected = float(samples) / float(OSCGI::HEMISPHERE_TEXELS);
	for (uint32_t texel = 0; texel < OSCGI::HEMISPHERE_TEXELS; texel++) {
		CHECK(Math::abs(float(counts[texel]) - expected) < expected * 0.05f);
	}
}

TEST_CASE("[OSCGI] Tangent frames are orthonormal") {
	RandomPCG rng(99);
	Vector<Vector3> normals = { Vector3(0, 0, 1), Vector3(0, 0, -1), Vector3(1, 0, 0), Vector3(0, -1, 0) };
	for (int i = 0; i < 200; i++) {
		normals.push_back(Vector3(rng.randf() * 2 - 1, rng.randf() * 2 - 1, rng.randf() * 2 - 1).normalized());
	}
	for (const Vector3 &n : normals) {
		Vector3 t;
		Vector3 b;
		OSCGI::tangent_frame(n, t, b);
		CHECK(t.length() == doctest::Approx(1.0f).epsilon(1e-4));
		CHECK(b.length() == doctest::Approx(1.0f).epsilon(1e-4));
		CHECK(Math::abs(t.dot(b)) < 1e-4f);
		CHECK(Math::abs(t.dot(n)) < 1e-4f);
		CHECK(t.cross(b).dot(n) > 0.999f); // Right handed.
		const Vector3 w(0.3f, -0.5f, 0.81f);
		CHECK(OSCGI::local_to_world(OSCGI::world_to_local(w, n), n).distance_to(w) < 1e-4f);
	}
}

TEST_CASE("[OSCGI] Irradiance of uniform radiance is pi") {
	Vector3 radiance[OSCGI::HEMISPHERE_TEXELS];
	for (Vector3 &l : radiance) {
		l = Vector3(1, 2, 0.5f);
	}
	// Texel integrals make this exact (texel centers gave 3.24, 3% too much
	// light per bounce).
	const Vector3 reference = OSCGI::hemisphere_irradiance(radiance, Vector3(0, 0, 1));
	CHECK(reference.x == doctest::Approx(Math::PI).epsilon(0.002));
	CHECK(reference.y == doctest::Approx(2.0 * Math::PI).epsilon(0.002));

	Vector3 sh[OSCGI::SH_COEFFICIENTS];
	OSCGI::sh_project_hemisphere(radiance, sh);
	const Vector3 e = OSCGI::sh_irradiance(sh, Vector3(0, 0, 1));
	CHECK(e.x == doctest::Approx(Math::PI).epsilon(0.002));
	CHECK(e.z == doctest::Approx(0.5 * Math::PI).epsilon(0.002));
	// Never negative, even facing away from the lit hemisphere.
	const Vector3 below = OSCGI::sh_irradiance(sh, Vector3(0, 0, -1));
	CHECK(below.x >= 0.0f);
}

TEST_CASE("[OSCGI] SH irradiance follows a directional light") {
	// Light from one texel: irradiance is largest for the normal facing it.
	Vector3 radiance[OSCGI::HEMISPHERE_TEXELS] = {};
	const uint32_t lit = 27;
	radiance[lit] = Vector3(1, 1, 1) * 10.0f;
	Vector3 sh[OSCGI::SH_COEFFICIENTS];
	OSCGI::sh_project_hemisphere(radiance, sh);
	const Vector3 toward = OSCGI::texel_direction(lit);
	const float facing = OSCGI::sh_irradiance(sh, toward).x;
	const float away = OSCGI::sh_irradiance(sh, Vector3(-toward.x, -toward.y, toward.z).normalized()).x;
	CHECK(facing > away);
	CHECK(facing == doctest::Approx(OSCGI::hemisphere_irradiance(radiance, toward).x).epsilon(0.35));
}

// --- Block pool and directory --------------------------------------------

TEST_CASE("[OSCGI] Block pool hands out each block once and validates generations") {
	OSCGIBlockPool pool;
	pool.init(4);
	uint32_t handles[4];
	for (uint32_t &h : handles) {
		h = pool.allocate(0);
		CHECK(pool.is_valid(h));
	}
	CHECK(pool.allocate(0) == OSCGI::INVALID_HANDLE); // Full: never grows.
	CHECK(pool.get_live_count() == 4);
	for (int i = 0; i < 4; i++) {
		for (int j = i + 1; j < 4; j++) {
			CHECK(OSCGIBlockPool::handle_index(handles[i]) != OSCGIBlockPool::handle_index(handles[j]));
		}
	}

	pool.release(handles[2]);
	CHECK_FALSE(pool.is_valid(handles[2]));
	const uint32_t reused = pool.allocate(1);
	CHECK(OSCGIBlockPool::handle_index(reused) == OSCGIBlockPool::handle_index(handles[2]));
	CHECK(reused != handles[2]); // New generation.
	CHECK_FALSE(pool.is_valid(handles[2])); // The stale handle stays invalid.
	CHECK(pool.is_valid(reused));
	CHECK_FALSE(pool.is_valid(OSCGI::INVALID_HANDLE));
}

TEST_CASE("[OSCGI] Block pool evicts blocks unused for the lifetime, across frame wrap") {
	OSCGIBlockPool pool;
	pool.init(8);
	const uint32_t old_block = pool.allocate(0);
	const uint32_t recent = pool.allocate(0);
	pool.touch(recent, 60);
	CHECK(pool.evict_inactive(100, 64) == 1);
	CHECK_FALSE(pool.is_valid(old_block));
	CHECK(pool.is_valid(recent));

	const uint32_t wrapped = pool.allocate(0xFFFFFFF0u);
	CHECK(pool.evict_inactive(0x10u, 64) == 1); // Only `recent` (last used at 60); `wrapped` is 32 frames old, not 4 billion.
	CHECK(pool.is_valid(wrapped));
}

TEST_CASE("[OSCGI] Budget sets the pool capacity") {
	CHECK(OSCGIBlockPool::blocks_for_budget(1024 * 1024, 4096) == 256);
	CHECK(OSCGIBlockPool::blocks_for_budget(uint64_t(1) << 50, 16) == OSCGI::MAX_BLOCKS);
}

TEST_CASE("[OSCGI] Cache keys pack losslessly") {
	OSCGICacheKey key;
	key.surface = (1u << OSCGICacheKey::SURFACE_BITS) - 1;
	key.island = 12345;
	key.mip = 7;
	key.block_x = 255;
	key.block_y = 3;
	CHECK(key.is_representable());
	const OSCGICacheKey back = OSCGICacheKey::unpack(key.pack());
	CHECK(back.surface == key.surface);
	CHECK(back.island == key.island);
	CHECK(back.mip == key.mip);
	CHECK(back.block_x == key.block_x);
	CHECK(back.block_y == key.block_y);
	key.block_x = 256;
	CHECK_FALSE(key.is_representable());
}

TEST_CASE("[OSCGI] Directory finds, refuses when full, and forgets evicted keys") {
	OSCGICacheDirectory directory;
	directory.init(2);
	OSCGICacheKey a;
	a.surface = 1;
	OSCGICacheKey b = a;
	b.block_x = 1;
	OSCGICacheKey c = a;
	c.mip = 1;

	const uint32_t ha = directory.request(a, 0);
	CHECK(ha != OSCGI::INVALID_HANDLE);
	CHECK(directory.find(a) == ha);
	CHECK(directory.request(a, 5) == ha); // Same key, same block.
	const uint32_t hb = directory.request(b, 0);
	CHECK(hb != OSCGI::INVALID_HANDLE);
	CHECK(directory.request(c, 0) == OSCGI::INVALID_HANDLE); // Full.
	CHECK(directory.find(c) == OSCGI::INVALID_HANDLE);

	CHECK(directory.evict_inactive(68, 64) == 1); // b was last used at 0 (68 frames ago), a at 5 (63).
	CHECK(directory.find(b) == OSCGI::INVALID_HANDLE);
	CHECK(directory.find(a) == ha);
	CHECK(directory.get_key_count() == 1);
	CHECK(directory.request(c, 68) != OSCGI::INVALID_HANDLE); // Space again.
}

// --- Surface islands -----------------------------------------------------

static void _add_quad(Vector<Vector3> &r_positions, Vector<int> &r_indices, const Vector3 &p_origin, const Vector3 &p_u, const Vector3 &p_v) {
	// Four new vertices per quad: welding must reconnect them.
	const int base = r_positions.size();
	r_positions.push_back(p_origin);
	r_positions.push_back(p_origin + p_u);
	r_positions.push_back(p_origin + p_u + p_v);
	r_positions.push_back(p_origin + p_v);
	const int quad[6] = { 0, 1, 2, 0, 2, 3 };
	for (int i : quad) {
		r_indices.push_back(base + i);
	}
}

static Vector3 _surface_point(const Vector<Vector3> &p_positions, const Vector<int> &p_indices, uint32_t p_triangle, const Vector3 &p_w) {
	return p_positions[p_indices[p_triangle * 3 + 0]] * p_w.x + p_positions[p_indices[p_triangle * 3 + 1]] * p_w.y + p_positions[p_indices[p_triangle * 3 + 2]] * p_w.z;
}

// Every point mapped into cache space and back lands on the surface near
// where it started (within one triangle ID cell).
static void _check_round_trip(const Vector<Vector3> &p_positions, const Vector<int> &p_indices, const OSCGISurfaceIslands &p_islands) {
	RandomPCG rng(7);
	const uint32_t triangle_count = p_indices.size() / 3;
	const float tolerance = p_islands.texel_size * 1.5f;
	for (uint32_t t = 0; t < triangle_count; t++) {
		if (p_islands.triangle_island[t] == OSCGI::INVALID_ISLAND) {
			continue; // Rejected (no area): no cache space by design.
		}
		for (int s = 0; s < 4; s++) {
			float u = rng.randf();
			float v = rng.randf();
			if (u + v > 1.0f) {
				u = 1.0f - u;
				v = 1.0f - v;
			}
			const Vector3 w(1.0f - u - v, u, v);
			uint32_t island = 0;
			Vector2 coord;
			REQUIRE(OSCGISurfaceMapping::triangle_to_island(p_islands, t, w, island, coord));
			const Vector2i size = p_islands.islands[island].size_entries;
			CHECK(coord.x >= 0.0f);
			CHECK(coord.y >= 0.0f);
			CHECK(coord.x <= float(size.x));
			CHECK(coord.y <= float(size.y));

			uint32_t back_triangle = 0;
			Vector3 back_w;
			REQUIRE(OSCGISurfaceMapping::island_to_triangle(p_islands, island, coord, back_triangle, back_w));
			CHECK(p_islands.triangle_island[back_triangle] == island);
			CHECK(back_w.x >= 0.0f);
			CHECK(back_w.y >= 0.0f);
			CHECK(back_w.z >= 0.0f);
			const Vector3 p = _surface_point(p_positions, p_indices, t, w);
			const Vector3 q = _surface_point(p_positions, p_indices, back_triangle, back_w);
			CHECK(p.distance_to(q) < tolerance);
			// Exact lookup: a point well inside its triangle finds that triangle.
			if (MIN(w.x, MIN(w.y, w.z)) > 0.01f) {
				CHECK(back_triangle == t);
			}
		}
	}
}

TEST_CASE("[OSCGI] A cube makes one island per face") {
	Vector<Vector3> positions;
	Vector<int> indices;
	_add_quad(positions, indices, Vector3(0, 0, 0), Vector3(0, 1, 0), Vector3(1, 0, 0)); // -Z
	_add_quad(positions, indices, Vector3(0, 0, 1), Vector3(1, 0, 0), Vector3(0, 1, 0)); // +Z
	_add_quad(positions, indices, Vector3(0, 0, 0), Vector3(0, 0, 1), Vector3(0, 1, 0)); // -X
	_add_quad(positions, indices, Vector3(1, 0, 0), Vector3(0, 1, 0), Vector3(0, 0, 1)); // +X
	_add_quad(positions, indices, Vector3(0, 0, 0), Vector3(1, 0, 0), Vector3(0, 0, 1)); // -Y
	_add_quad(positions, indices, Vector3(0, 1, 0), Vector3(0, 0, 1), Vector3(1, 0, 0)); // +Y

	OSCGIIslandBuildParams params;
	params.texel_size = 0.1f;
	OSCGISurfaceIslands islands;
	REQUIRE(OSCGISurfaceIslandBuilder::build(positions, indices, params, islands) == OK);
	CHECK(islands.islands.size() == 6);
	CHECK(islands.rejected_triangle_count == 0);
	CHECK(islands.overlapping_cell_count == 0);
	for (const OSCGISurfaceIslands::Island &island : islands.islands) {
		CHECK(island.triangle_count == 2);
		// 1 m at 0.1 m per entry, plus half an entry of margin per side.
		CHECK(island.size_entries.x == 11);
		CHECK(island.size_entries.y == 11);
		CHECK(island.get_size_entries_at_mip(1).x == 6);
		CHECK(island.get_size_entries_at_mip(4).x == 1);
	}
	_check_round_trip(positions, indices, islands);
}

TEST_CASE("[OSCGI] A split plane welds into one island, a degenerate triangle is rejected") {
	Vector<Vector3> positions;
	Vector<int> indices;
	for (int y = 0; y < 8; y++) {
		for (int x = 0; x < 8; x++) {
			_add_quad(positions, indices, Vector3(x * 0.5f, 0, y * 0.5f), Vector3(0, 0, 0.5f), Vector3(0.5f, 0, 0));
		}
	}
	// A triangle with all corners on one line.
	const int base = positions.size();
	positions.push_back(Vector3(10, 0, 0));
	positions.push_back(Vector3(11, 0, 0));
	positions.push_back(Vector3(12, 0, 0));
	indices.push_back(base);
	indices.push_back(base + 1);
	indices.push_back(base + 2);

	OSCGISurfaceIslands islands;
	REQUIRE(OSCGISurfaceIslandBuilder::build(positions, indices, OSCGIIslandBuildParams(), islands) == OK);
	CHECK(islands.islands.size() == 1);
	CHECK(islands.islands[0].triangle_count == 128);
	CHECK(islands.rejected_triangle_count == 1);
	CHECK(islands.triangle_island[128] == OSCGI::INVALID_ISLAND);
	uint32_t island = 0;
	Vector2 coord;
	CHECK_FALSE(OSCGISurfaceMapping::triangle_to_island(islands, 128, Vector3(1, 0, 0) / 3.0f, island, coord));
}

TEST_CASE("[OSCGI] Large surfaces split to the entry limit") {
	Vector<Vector3> positions;
	Vector<int> indices;
	for (int y = 0; y < 20; y++) {
		for (int x = 0; x < 20; x++) {
			_add_quad(positions, indices, Vector3(x * 5.0f, 0, y * 5.0f), Vector3(0, 0, 5.0f), Vector3(5.0f, 0, 0));
		}
	}
	OSCGIIslandBuildParams params;
	params.texel_size = 0.05f; // 100 m wide: 2000 entries, over the 256 limit.
	params.max_island_entries = 256;
	OSCGISurfaceIslands islands;
	REQUIRE(OSCGISurfaceIslandBuilder::build(positions, indices, params, islands) == OK);
	CHECK(islands.islands.size() > 1);
	for (const OSCGISurfaceIslands::Island &island : islands.islands) {
		CHECK(island.size_entries.x <= 256);
		CHECK(island.size_entries.y <= 256);
	}
	for (uint32_t t = 0; t < islands.triangle_island.size(); t++) {
		CHECK(islands.triangle_island[t] != OSCGI::INVALID_ISLAND);
	}
}

TEST_CASE("[OSCGI] Islands of a sphere stay within the normal cone and map back") {
	Ref<SphereMesh> sphere;
	sphere.instantiate();
	sphere->set_radial_segments(24);
	sphere->set_rings(12);
	const Array arrays = sphere->get_mesh_arrays();
	const Vector<Vector3> positions = arrays[Mesh::ARRAY_VERTEX];
	const Vector<int> indices = arrays[Mesh::ARRAY_INDEX];

	OSCGIIslandBuildParams params;
	params.texel_size = 0.05f;
	OSCGISurfaceIslands islands;
	REQUIRE(OSCGISurfaceIslandBuilder::build(positions, indices, params, islands) == OK);
	CHECK(islands.islands.size() >= 6); // A sphere needs at least a cube's worth of 50 degree cones.
	CHECK(islands.overlapping_cell_count == 0);
	const float cos_limit = Math::cos(Math::deg_to_rad(params.max_normal_angle_degrees));
	for (uint32_t t = 0; t < indices.size() / 3; t++) {
		const uint32_t island = islands.triangle_island[t];
		if (island == OSCGI::INVALID_ISLAND) {
			continue; // Pole triangles of the UV sphere have zero area.
		}
		const Vector3 a = positions[indices[t * 3]];
		const Vector3 b = positions[indices[t * 3 + 1]];
		const Vector3 c = positions[indices[t * 3 + 2]];
		const Vector3 n = (b - a).cross(c - a).normalized();
		CHECK(n.dot(islands.islands[island].axis_normal) >= cos_limit - 1e-4f);
	}
	_check_round_trip(positions, indices, islands);
}

TEST_CASE("[OSCGI] Builder rejects bad input") {
	Vector<Vector3> positions = { Vector3(), Vector3(1, 0, 0), Vector3(0, 1, 0) };
	OSCGISurfaceIslands islands;
	ERR_PRINT_OFF;
	CHECK(OSCGISurfaceIslandBuilder::build(positions, Vector<int>({ 0, 1, 5 }), OSCGIIslandBuildParams(), islands) == ERR_INVALID_DATA);
	CHECK(OSCGISurfaceIslandBuilder::build(positions, Vector<int>({ 0, 1 }), OSCGIIslandBuildParams(), islands) == ERR_INVALID_DATA);
	OSCGIIslandBuildParams bad;
	bad.texel_size = 0.0f;
	CHECK(OSCGISurfaceIslandBuilder::build(positions, Vector<int>(), bad, islands) == ERR_INVALID_PARAMETER);
	ERR_PRINT_ON;
	// Non-indexed input works.
	CHECK(OSCGISurfaceIslandBuilder::build(positions, Vector<int>(), OSCGIIslandBuildParams(), islands) == OK);
	CHECK(islands.islands.size() == 1);
	// Same geometry, same hash; moved geometry, different hash.
	const uint64_t h = OSCGISurfaceIslandBuilder::hash_geometry(positions, Vector<int>());
	positions.write[2].y = 2.0f;
	CHECK(OSCGISurfaceIslandBuilder::hash_geometry(positions, Vector<int>()) != h);
}

TEST_CASE("[OSCGI] Lookup memory follows triangles, not area") {
	// A 100 m square of two triangles at 5 cm entries: a dense grid at the
	// paper's resolution would need 8000 x 8000 cells per island.
	Vector<Vector3> positions;
	Vector<int> indices;
	_add_quad(positions, indices, Vector3(), Vector3(0, 0, 100.0f), Vector3(100.0f, 0, 0));
	OSCGIIslandBuildParams params;
	params.texel_size = 0.05f;
	OSCGISurfaceIslands islands;
	REQUIRE(OSCGISurfaceIslandBuilder::build(positions, indices, params, islands) == OK);
	CHECK(islands.get_memory_bytes() < 64 * 1024);
	for (const OSCGISurfaceIslands::Island &island : islands.islands) {
		// One 100 m triangle cannot be split: its island starts at a coarser
		// mip, where it fits the key's block coordinates.
		CHECK(island.min_mip > 0);
		const Vector2i finest = island.get_size_entries_at_mip(island.min_mip);
		CHECK(finest.x <= int(params.max_island_entries));
		CHECK(finest.y <= int(params.max_island_entries));
	}
	_check_round_trip(positions, indices, islands);
}

TEST_CASE("[OSCGI] Slivers and tiny triangles are found exactly") {
	// A fan of 200 thin triangles in a 1 m disk, at 1 m entries: many
	// triangles per entry, the case of the paper's figures 4 and 5.
	Vector<Vector3> positions;
	Vector<int> indices;
	positions.push_back(Vector3());
	const int segments = 200;
	for (int i = 0; i <= segments; i++) {
		const float a = float(Math::TAU) * i / segments;
		positions.push_back(Vector3(Math::cos(a), 0, Math::sin(a)));
	}
	for (int i = 0; i < segments; i++) {
		indices.push_back(0);
		indices.push_back(i + 2);
		indices.push_back(i + 1);
	}
	OSCGIIslandBuildParams params;
	params.texel_size = 1.0f;
	OSCGISurfaceIslands islands;
	REQUIRE(OSCGISurfaceIslandBuilder::build(positions, indices, params, islands) == OK);
	CHECK(islands.islands.size() == 1);
	CHECK(islands.overlapping_cell_count == 0);
	CHECK(islands.islands[0].cells_per_entry == doctest::Approx(4.0f)); // Finest: triangles are smaller than cells.
	_check_round_trip(positions, indices, islands);
}

// --- Mesh buffers ----------------------------------------------------------

TEST_CASE("[OSCGI] Positions decode from float and compressed vertex buffers") {
	const AABB aabb(Vector3(-1, 0, 2), Vector3(2, 4, 8));
	Vector<uint8_t> plain;
	const float floats[6] = { 1.0f, 2.0f, 3.0f, -1.0f, 0.5f, 9.0f };
	plain.resize(sizeof(floats));
	memcpy(plain.ptrw(), floats, sizeof(floats));
	Vector<Vector3> out;
	REQUIRE(OSCGIMeshSurfaceData::decode_positions(plain, 2, 0, aabb, out) == OK);
	CHECK(out[0] == Vector3(1, 2, 3));
	CHECK(out[1] == Vector3(-1, 0.5f, 9));

	// Compressed: xyz unorm16 relative to the AABB, w packs the normal.
	Vector<uint8_t> packed;
	const uint16_t shorts[8] = { 0, 0, 0, 1234, 65535, 32768, 65535, 0 };
	packed.resize(sizeof(shorts));
	memcpy(packed.ptrw(), shorts, sizeof(shorts));
	REQUIRE(OSCGIMeshSurfaceData::decode_positions(packed, 2, RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES, aabb, out) == OK);
	CHECK(out[0].distance_to(aabb.position) < 1e-5f);
	CHECK(out[1].distance_to(Vector3(1, 2.00003f, 10)) < 1e-3f);

	ERR_PRINT_OFF;
	CHECK(OSCGIMeshSurfaceData::decode_positions(plain, 3, 0, aabb, out) == ERR_INVALID_DATA); // Too short.
	CHECK(OSCGIMeshSurfaceData::decode_positions(plain, 1, RSE::ARRAY_FLAG_USE_2D_VERTICES, aabb, out) == ERR_UNAVAILABLE);
	ERR_PRINT_ON;
}

TEST_CASE("[OSCGI] Indices decode at 16 and 32 bits") {
	Vector<uint8_t> narrow;
	const uint16_t n[4] = { 0, 1, 2, 0 }; // Three indices, padded to 8 bytes.
	narrow.resize(sizeof(n));
	memcpy(narrow.ptrw(), n, sizeof(n));
	Vector<int> out;
	REQUIRE(OSCGIMeshSurfaceData::decode_indices(narrow, 3, out) == OK);
	CHECK(out.size() == 3);
	CHECK(out[2] == 2);

	Vector<uint8_t> wide;
	const uint32_t w[3] = { 70000, 1, 65536 };
	wide.resize(sizeof(w));
	memcpy(wide.ptrw(), w, sizeof(w));
	REQUIRE(OSCGIMeshSurfaceData::decode_indices(wide, 3, out) == OK);
	CHECK(out[0] == 70000);
	CHECK(out[2] == 65536);
	REQUIRE(OSCGIMeshSurfaceData::decode_indices(Vector<uint8_t>(), 0, out) == OK);
	CHECK(out.is_empty());
}

// --- Settings ------------------------------------------------------------

TEST_CASE("[OSCGI] Presets scale up and clamping removes bad values") {
	const OSCGISettings::Values low = OSCGISettings::get_preset(OSCGISettings::QUALITY_LOW);
	const OSCGISettings::Values medium = OSCGISettings::get_preset(OSCGISettings::QUALITY_MEDIUM);
	const OSCGISettings::Values high = OSCGISettings::get_preset(OSCGISettings::QUALITY_HIGH);
	const OSCGISettings::Values ultra = OSCGISettings::get_preset(OSCGISettings::QUALITY_ULTRA);
	CHECK(low.cache_memory_budget_mib < medium.cache_memory_budget_mib);
	CHECK(medium.cache_memory_budget_mib < high.cache_memory_budget_mib);
	CHECK(high.cache_memory_budget_mib < ultra.cache_memory_budget_mib);
	CHECK(low.primary_mip_bias > ultra.primary_mip_bias); // Coarser entries at Low.
	CHECK_FALSE(low.glossy_reflections);
	CHECK(medium.secondary_rays == 32); // The paper's reference.
	CHECK(medium.cache_lifetime_frames == 64);
	CHECK(low.spatial_filter_radius < medium.spatial_filter_radius);
	CHECK(medium.spatial_filter_radius <= ultra.spatial_filter_radius);
	CHECK(medium.spatial_filter_radius == 2); // Measured against the path tracer (BENCHMARKS.md).
	CHECK_FALSE(medium.foliage_world_grid); // D17.

	OSCGISettings::Values bad = medium;
	bad.primary_mip_bias = NAN;
	bad.secondary_rays = 0;
	const OSCGISettings::Values fixed = OSCGISettings::clamped(bad);
	CHECK(Math::is_finite(fixed.primary_mip_bias));
	CHECK(fixed.secondary_rays >= 1);
}

} // namespace TestOSCGI
