/**************************************************************************/
/*  dynamic_bvh.h                                                         */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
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

#include "core/math/aabb.h"
#include "core/templates/list.h"
#include "core/templates/local_vector.h"
#include "core/templates/paged_allocator.h"
#include "core/typedefs.h"

// x86-64 single precision: the volumes keep each corner in an aligned
// 16-byte slot and the hot tests use SSE2 (docs/core-modernization, D014).
// Every kernel does the scalar operations in the same order, so results and
// the tree's shape are bit for bit those of the scalar code.
#if (defined(__x86_64__) || defined(_M_X64)) && !defined(REAL_T_IS_DOUBLE)
#define DYNAMIC_BVH_SSE
#include <emmintrin.h>
#endif

// Based on bullet Dbvh

/*
Bullet Continuous Collision Detection and Physics Library
Copyright (c) 2003-2013 Erwin Coumans  http://bulletphysics.org

This software is provided 'as-is', without any express or implied warranty.
In no event will the authors be held liable for any damages arising from the use of this software.
Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it freely,
subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not claim that you wrote the original software. If you use this software in a product, an acknowledgment in the product documentation would be appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
*/

///DynamicBVH implementation by Nathanael Presson
// The DynamicBVH class implements a fast dynamic bounding volume tree based on axis aligned bounding boxes (aabb tree).

class DynamicBVH {
	struct Node;

public:
	struct ID {
		Node *node = nullptr;

	public:
		_FORCE_INLINE_ bool is_valid() const { return node != nullptr; }
	};

private:
#ifdef DYNAMIC_BVH_SSE
	struct alignas(16) Volume {
		Vector3 min;
		float min_pad = 0.0f; // Fourth lane of the aligned loads of min.
		Vector3 max;
		float max_pad = 0.0f;

		_FORCE_INLINE_ __m128 _min4() const { return _mm_load_ps(&min.x); }
		_FORCE_INLINE_ __m128 _max4() const { return _mm_load_ps(&max.x); }
		_FORCE_INLINE_ static __m128 _sign_mask() { return _mm_castsi128_ps(_mm_set1_epi32(int32_t(0x80000000u))); }
#else
	struct Volume {
		Vector3 min, max;
#endif

		_FORCE_INLINE_ Vector3 get_center() const { return ((min + max) / 2); }
		_FORCE_INLINE_ Vector3 get_length() const { return (max - min); }

		_FORCE_INLINE_ bool contains(const Volume &p_a) const {
#ifdef DYNAMIC_BVH_SSE
			const int lower = _mm_movemask_ps(_mm_cmple_ps(_min4(), p_a._min4()));
			const int upper = _mm_movemask_ps(_mm_cmpge_ps(_max4(), p_a._max4()));
			return (lower & upper & 7) == 7;
#else
			return ((min.x <= p_a.min.x) &&
					(min.y <= p_a.min.y) &&
					(min.z <= p_a.min.z) &&
					(max.x >= p_a.max.x) &&
					(max.y >= p_a.max.y) &&
					(max.z >= p_a.max.z));
#endif
		}

		_FORCE_INLINE_ Volume merge(const Volume &p_b) const {
			Volume r;
#ifdef DYNAMIC_BVH_SSE
			// minps/maxps return the second operand for NaN and equal values, as `a < b ? a : b`.
			_mm_store_ps(&r.min.x, _mm_min_ps(_min4(), p_b._min4()));
			_mm_store_ps(&r.max.x, _mm_max_ps(_max4(), p_b._max4()));
#else
			for (int i = 0; i < 3; ++i) {
				if (min[i] < p_b.min[i]) {
					r.min[i] = min[i];
				} else {
					r.min[i] = p_b.min[i];
				}
				if (max[i] > p_b.max[i]) {
					r.max[i] = max[i];
				} else {
					r.max[i] = p_b.max[i];
				}
			}
#endif
			return r;
		}

		_FORCE_INLINE_ real_t get_size() const {
			const Vector3 edges = get_length();
			return (edges.x * edges.y * edges.z +
					edges.x + edges.y + edges.z);
		}

		_FORCE_INLINE_ bool is_not_equal_to(const Volume &p_b) const {
#ifdef DYNAMIC_BVH_SSE
			return (_mm_movemask_ps(_mm_or_ps(_mm_cmpneq_ps(_min4(), p_b._min4()), _mm_cmpneq_ps(_max4(), p_b._max4()))) & 7) != 0;
#else
			return ((min.x != p_b.min.x) ||
					(min.y != p_b.min.y) ||
					(min.z != p_b.min.z) ||
					(max.x != p_b.max.x) ||
					(max.y != p_b.max.y) ||
					(max.z != p_b.max.z));
#endif
		}

		_FORCE_INLINE_ real_t get_proximity_to(const Volume &p_b) const {
#ifdef DYNAMIC_BVH_SSE
			const __m128 d = _mm_sub_ps(_mm_add_ps(_min4(), _max4()), _mm_add_ps(p_b._min4(), p_b._max4()));
			const __m128 a = _mm_andnot_ps(_sign_mask(), d);
			// (|x| + |y|) + |z|, the scalar order (ties choose the branch).
			const __m128 xy = _mm_add_ss(a, _mm_shuffle_ps(a, a, _MM_SHUFFLE(1, 1, 1, 1)));
			return _mm_cvtss_f32(_mm_add_ss(xy, _mm_movehl_ps(a, a)));
#else
			const Vector3 d = (min + max) - (p_b.min + p_b.max);
			return (Math::abs(d.x) + Math::abs(d.y) + Math::abs(d.z));
#endif
		}

		_FORCE_INLINE_ int select_by_proximity(const Volume &p_a, const Volume &p_b, uint32_t &p_tiebreaker) const {
			real_t prox_a = get_proximity_to(p_a);
			real_t prox_b = get_proximity_to(p_b);
			if (prox_a == prox_b) {
				p_tiebreaker *= 1664525U;
				return (p_tiebreaker % 48271U) & 1;
			}
			return prox_a < prox_b ? 0 : 1;
		}

		//
		_FORCE_INLINE_ bool intersects(const Volume &p_b) const {
#ifdef DYNAMIC_BVH_SSE
			const int lower = _mm_movemask_ps(_mm_cmple_ps(_min4(), p_b._max4()));
			const int upper = _mm_movemask_ps(_mm_cmpge_ps(_max4(), p_b._min4()));
			return (lower & upper & 7) == 7;
#else
			return ((min.x <= p_b.max.x) &&
					(max.x >= p_b.min.x) &&
					(min.y <= p_b.max.y) &&
					(max.y >= p_b.min.y) &&
					(min.z <= p_b.max.z) &&
					(max.z >= p_b.min.z));
#endif
		}

#ifdef DYNAMIC_BVH_SSE
		// intersects_convex() with the planes already in registers: normals as
		// (x, y, z, 0), distances apart. The same operations in the same order.
		_FORCE_INLINE_ bool intersects_convex_sse(const __m128 *p_normals, const float *p_distances, int p_plane_count, const Vector3 *p_points, int p_point_count) const {
			const __m128 half_extents = _mm_mul_ps(_mm_sub_ps(_max4(), _min4()), _mm_set1_ps(0.5f));
			const __m128 ofs = _mm_add_ps(_min4(), half_extents);
			const __m128 negated_half_extents = _mm_xor_ps(half_extents, _sign_mask()); // -x, also for zeros.
			for (int i = 0; i < p_plane_count; i++) {
				const __m128 normal = p_normals[i];
				const __m128 positive = _mm_cmpgt_ps(normal, _mm_setzero_ps());
				const __m128 point = _mm_add_ps(_mm_or_ps(_mm_and_ps(positive, negated_half_extents), _mm_andnot_ps(positive, half_extents)), ofs);
				const __m128 product = _mm_mul_ps(normal, point);
				// Plane::is_point_over(): (x + y) + z > d.
				const __m128 dot = _mm_add_ss(_mm_add_ss(product, _mm_shuffle_ps(product, product, _MM_SHUFFLE(1, 1, 1, 1))), _mm_movehl_ps(product, product));
				if (_mm_ucomigt_ss(dot, _mm_load_ss(&p_distances[i]))) {
					return false;
				}
			}

			alignas(16) float ofs_array[4];
			alignas(16) float half_array[4];
			_mm_store_ps(ofs_array, ofs);
			_mm_store_ps(half_array, half_extents);
			for (int k = 0; k < 3; k++) {
				int bad_positive = 0;
				int bad_negative = 0;
				for (int i = 0; i < p_point_count; i++) {
					if (p_points[i][k] > ofs_array[k] + half_array[k]) {
						bad_positive++;
					}
					if (p_points[i][k] < ofs_array[k] - half_array[k]) {
						bad_negative++;
					}
				}
				if (bad_negative == p_point_count || bad_positive == p_point_count) {
					return false;
				}
			}
			return true;
		}
#endif

		_FORCE_INLINE_ bool intersects_convex(const Plane *p_planes, int p_plane_count, const Vector3 *p_points, int p_point_count) const {
			Vector3 half_extents = (max - min) * 0.5;
			Vector3 ofs = min + half_extents;

			for (int i = 0; i < p_plane_count; i++) {
				const Plane &p = p_planes[i];
				Vector3 point(
						(p.normal.x > 0) ? -half_extents.x : half_extents.x,
						(p.normal.y > 0) ? -half_extents.y : half_extents.y,
						(p.normal.z > 0) ? -half_extents.z : half_extents.z);
				point += ofs;
				if (p.is_point_over(point)) {
					return false;
				}
			}

			// Make sure all points in the shape aren't fully separated from the AABB on
			// each axis.
			int bad_point_counts_positive[3] = { 0 };
			int bad_point_counts_negative[3] = { 0 };

			for (int k = 0; k < 3; k++) {
				for (int i = 0; i < p_point_count; i++) {
					if (p_points[i][k] > ofs[k] + half_extents[k]) {
						bad_point_counts_positive[k]++;
					}
					if (p_points[i][k] < ofs[k] - half_extents[k]) {
						bad_point_counts_negative[k]++;
					}
				}

				if (bad_point_counts_negative[k] == p_point_count) {
					return false;
				}
				if (bad_point_counts_positive[k] == p_point_count) {
					return false;
				}
			}

			return true;
		}
	};
#ifdef DYNAMIC_BVH_SSE
	static_assert(sizeof(Volume) == 32 && alignof(Volume) == 16, "Volume: two aligned 16-byte corners.");
#endif

	struct Node {
		Volume volume;
		Node *parent = nullptr;
		union {
			Node *children[2];
			void *data;
		};
		// The refit pass that marked this internal node as having a moved leaf
		// below it (refit_leaf()). In the padding of the SSE layout.
		uint32_t refit_pass = 0;

		_FORCE_INLINE_ bool is_leaf() const { return children[1] == nullptr; }
		_FORCE_INLINE_ bool is_internal() const { return (!is_leaf()); }

		_FORCE_INLINE_ int get_index_in_parent() const {
			ERR_FAIL_NULL_V(parent, 0);
			return (parent->children[1] == this) ? 1 : 0;
		}
		void get_max_depth(int p_depth, int &r_maxdepth) {
			if (is_internal()) {
				children[0]->get_max_depth(p_depth + 1, r_maxdepth);
				children[1]->get_max_depth(p_depth + 1, r_maxdepth);
			} else {
				r_maxdepth = MAX(r_maxdepth, p_depth);
			}
		}

		//
		int count_leaves() const {
			if (is_internal()) {
				return children[0]->count_leaves() + children[1]->count_leaves();
			} else {
				return (1);
			}
		}

		bool is_left_of_axis(const Vector3 &p_org, const Vector3 &p_axis) const {
			return p_axis.dot(volume.get_center() - p_org) <= 0;
		}

		Node() {
			children[0] = nullptr;
			children[1] = nullptr;
		}
	};

	PagedAllocator<Node> node_allocator;
	// Fields
	Node *bvh_root = nullptr;
	int lkhd = -1;
	// Batched refit (refit_leaf(), refit_end()).
	uint32_t refit_pass = 0;
	bool refit_open = false;
	LocalVector<Node *> refit_order;
	int total_leaves = 0;
	uint32_t opath = 0;
	uint32_t index = 0;
	uint32_t tiebreaker = 134775813U;

	enum {
		ALLOCA_STACK_SIZE = 128
	};

	_FORCE_INLINE_ void _delete_node(Node *p_node);
	void _recurse_delete_node(Node *p_node);
	_FORCE_INLINE_ Node *_create_node(Node *p_parent, void *p_data);
	_FORCE_INLINE_ DynamicBVH::Node *_create_node_with_volume(Node *p_parent, const Volume &p_volume, void *p_data);
	_FORCE_INLINE_ void _insert_leaf(Node *p_root, Node *p_leaf);
	_FORCE_INLINE_ Node *_remove_leaf(Node *r_leaf);
	void _fetch_leaves(Node *p_root, LocalVector<Node *> &r_leaves, int p_depth = -1);
	static int _split(Node **r_leaves, int p_count, const Vector3 &p_org, const Vector3 &p_axis);
	static Volume _bounds(Node **r_leaves, int p_count);
	void _bottom_up(Node **r_leaves, int p_count);
	Node *_top_down(Node **r_leaves, int p_count, int p_bu_threshold);
	Node *_node_sort(Node *r_node, Node *&r_root);

	_FORCE_INLINE_ void _update(Node *r_leaf, int p_lookahead = -1);

	void _extract_leaves(Node *p_node, List<ID> *r_elements);

	_FORCE_INLINE_ bool _ray_aabb(const Vector3 &p_ray_from, const Vector3 &p_ray_inv_direction, const unsigned int p_ray_sign[3], const Vector3 p_bounds[2], real_t &r_tmin, real_t p_lambda_min, real_t p_lambda_max) {
		real_t tmax, tymin, tymax, tzmin, tzmax;
		r_tmin = (p_bounds[p_ray_sign[0]].x - p_ray_from.x) * p_ray_inv_direction.x;
		tmax = (p_bounds[1 - p_ray_sign[0]].x - p_ray_from.x) * p_ray_inv_direction.x;
		tymin = (p_bounds[p_ray_sign[1]].y - p_ray_from.y) * p_ray_inv_direction.y;
		tymax = (p_bounds[1 - p_ray_sign[1]].y - p_ray_from.y) * p_ray_inv_direction.y;

		if ((r_tmin > tymax) || (tymin > tmax)) {
			return false;
		}

		if (tymin > r_tmin) {
			r_tmin = tymin;
		}

		if (tymax < tmax) {
			tmax = tymax;
		}

		tzmin = (p_bounds[p_ray_sign[2]].z - p_ray_from.z) * p_ray_inv_direction.z;
		tzmax = (p_bounds[1 - p_ray_sign[2]].z - p_ray_from.z) * p_ray_inv_direction.z;

		if ((r_tmin > tzmax) || (tzmin > tmax)) {
			return false;
		}
		if (tzmin > r_tmin) {
			r_tmin = tzmin;
		}
		if (tzmax < tmax) {
			tmax = tzmax;
		}
		return ((r_tmin < p_lambda_max) && (tmax > p_lambda_min));
	}

public:
	// Methods
	void clear();
	bool is_empty() const { return (nullptr == bvh_root); }
	void optimize_bottom_up();
	void optimize_top_down(int p_bu_threshold = 128);
	void optimize_incremental(int p_passes);
	ID insert(const AABB &p_box, void *p_userdata);
	bool update(const ID &p_id, const AABB &p_box);
	// Batched moves: for many leaves moving at once, refit_leaf() gives each
	// its new volume and marks its ancestors, and refit_end() recomputes the
	// marked nodes once, children before parents, keeping the tree's shape.
	// update() removes and reinserts every leaf instead (a walk down the tree
	// each), which keeps the tree tighter but cost 63% of the main thread
	// with 100k moving instances. Refitting is what physics broadphases and
	// ray tracing BVHs do for dynamic scenes; the tree's quality is restored
	// a little each frame with optimize_incremental(). Nothing may query the
	// tree between the first refit_leaf() and refit_end(); insert() and
	// remove() may run in between.
	bool refit_leaf(const ID &p_id, const AABB &p_box);
	// For refits on several threads at once: refit_begin() on one thread,
	// then refit_leaf_concurrent() on any number of threads (each leaf on one
	// thread; nothing else may change the tree meanwhile), then the threads
	// are joined and refit_end() runs on one thread as usual.
	void refit_begin();
	bool refit_leaf_concurrent(const ID &p_id, const AABB &p_box);
	void refit_end();
	void remove(const ID &p_id);
	void get_elements(List<ID> *r_elements);

	int get_leaf_count() const;
	int get_max_depth() const;

	/* Discouraged, but works as a reference on how it must be used */
	struct DefaultQueryResult {
		virtual bool operator()(void *p_data) = 0; //return true whether you want to continue the query
		virtual ~DefaultQueryResult() {}
	};

	template <typename QueryResult>
	_FORCE_INLINE_ void aabb_query(const AABB &p_aabb, QueryResult &r_result);
	template <typename QueryResult>
	_FORCE_INLINE_ void convex_query(const Plane *p_planes, int p_plane_count, const Vector3 *p_points, int p_point_count, QueryResult &r_result);
	template <typename QueryResult>
	_FORCE_INLINE_ void ray_query(const Vector3 &p_from, const Vector3 &p_to, QueryResult &r_result);

	void set_index(uint32_t p_index);
	uint32_t get_index() const;

	~DynamicBVH();
};

template <typename QueryResult>
void DynamicBVH::aabb_query(const AABB &p_box, QueryResult &r_result) {
	if (!bvh_root) {
		return;
	}

	Volume volume;
	volume.min = p_box.position;
	volume.max = p_box.position + p_box.size;

	const Node **alloca_stack = (const Node **)alloca(ALLOCA_STACK_SIZE * sizeof(const Node *));
	const Node **stack = alloca_stack;
	stack[0] = bvh_root;
	int32_t depth = 1;
	int32_t threshold = ALLOCA_STACK_SIZE - 2;

	LocalVector<const Node *> aux_stack; //only used in rare occasions when you run out of alloca memory because tree is too unbalanced. Should correct itself over time.

	do {
		depth--;
		const Node *n = stack[depth];
		if (n->volume.intersects(volume)) {
			if (n->is_internal()) {
				if (depth > threshold) {
					if (aux_stack.is_empty()) {
						aux_stack.resize(ALLOCA_STACK_SIZE * 2);
						memcpy(aux_stack.ptr(), alloca_stack, ALLOCA_STACK_SIZE * sizeof(const Node *));
						alloca_stack = nullptr;
					} else {
						aux_stack.resize(aux_stack.size() * 2);
					}
					stack = aux_stack.ptr();
					threshold = aux_stack.size() - 2;
				}
				stack[depth++] = n->children[0];
				stack[depth++] = n->children[1];
			} else {
				if (r_result(n->data)) {
					return;
				}
			}
		}
	} while (depth > 0);
}

template <typename QueryResult>
void DynamicBVH::convex_query(const Plane *p_planes, int p_plane_count, const Vector3 *p_points, int p_point_count, QueryResult &r_result) {
	if (!bvh_root) {
		return;
	}

	//generate a volume anyway to improve pre-testing
	Volume volume;
	for (int i = 0; i < p_point_count; i++) {
		if (i == 0) {
			volume.min = p_points[0];
			volume.max = p_points[0];
		} else {
			volume.min = volume.min.min(p_points[i]);
			volume.max = volume.max.max(p_points[i]);
		}
	}

	const Node **alloca_stack = (const Node **)alloca(ALLOCA_STACK_SIZE * sizeof(const Node *));
	const Node **stack = alloca_stack;
	stack[0] = bvh_root;
	int32_t depth = 1;
	int32_t threshold = ALLOCA_STACK_SIZE - 2;

	LocalVector<const Node *> aux_stack; //only used in rare occasions when you run out of alloca memory because tree is too unbalanced. Should correct itself over time.

#ifdef DYNAMIC_BVH_SSE
	// The planes once in registers (the caller's array has no alignment to rely on).
	constexpr int SSE_PLANES_MAX = 32;
	const bool sse_planes = p_plane_count <= SSE_PLANES_MAX;
	__m128 normals[SSE_PLANES_MAX];
	float distances[SSE_PLANES_MAX];
	if (sse_planes) {
		for (int i = 0; i < p_plane_count; i++) {
			normals[i] = _mm_set_ps(0.0f, p_planes[i].normal.z, p_planes[i].normal.y, p_planes[i].normal.x);
			distances[i] = p_planes[i].d;
		}
	}
#endif

	do {
		depth--;
		const Node *n = stack[depth];
#ifdef DYNAMIC_BVH_SSE
		const bool inside = n->volume.intersects(volume) && (sse_planes ? n->volume.intersects_convex_sse(normals, distances, p_plane_count, p_points, p_point_count) : n->volume.intersects_convex(p_planes, p_plane_count, p_points, p_point_count));
#else
		const bool inside = n->volume.intersects(volume) && n->volume.intersects_convex(p_planes, p_plane_count, p_points, p_point_count);
#endif
		if (inside) {
			if (n->is_internal()) {
				if (depth > threshold) {
					if (aux_stack.is_empty()) {
						aux_stack.resize(ALLOCA_STACK_SIZE * 2);
						memcpy(aux_stack.ptr(), alloca_stack, ALLOCA_STACK_SIZE * sizeof(const Node *));
						alloca_stack = nullptr;
					} else {
						aux_stack.resize(aux_stack.size() * 2);
					}
					stack = aux_stack.ptr();
					threshold = aux_stack.size() - 2;
				}
				stack[depth++] = n->children[0];
				stack[depth++] = n->children[1];
			} else {
				if (r_result(n->data)) {
					return;
				}
			}
		}
	} while (depth > 0);
}
template <typename QueryResult>
void DynamicBVH::ray_query(const Vector3 &p_from, const Vector3 &p_to, QueryResult &r_result) {
	if (!bvh_root) {
		return;
	}

	Vector3 ray_dir = (p_to - p_from);
	ray_dir.normalize();

	///what about division by zero? --> just set rayDirection[i] to INF/B3_LARGE_FLOAT
	Vector3 inv_dir;
	inv_dir[0] = ray_dir[0] == real_t(0.0) ? real_t(1e20) : real_t(1.0) / ray_dir[0];
	inv_dir[1] = ray_dir[1] == real_t(0.0) ? real_t(1e20) : real_t(1.0) / ray_dir[1];
	inv_dir[2] = ray_dir[2] == real_t(0.0) ? real_t(1e20) : real_t(1.0) / ray_dir[2];
	unsigned int signs[3] = { inv_dir[0] < 0.0, inv_dir[1] < 0.0, inv_dir[2] < 0.0 };

	real_t lambda_max = ray_dir.dot(p_to - p_from);

	Vector3 bounds[2];

	const Node **alloca_stack = (const Node **)alloca(ALLOCA_STACK_SIZE * sizeof(const Node *));
	const Node **stack = alloca_stack;
	stack[0] = bvh_root;
	int32_t depth = 1;
	int32_t threshold = ALLOCA_STACK_SIZE - 2;

	LocalVector<const Node *> aux_stack; //only used in rare occasions when you run out of alloca memory because tree is too unbalanced. Should correct itself over time.

	do {
		depth--;
		const Node *node = stack[depth];
		bounds[0] = node->volume.min;
		bounds[1] = node->volume.max;
		real_t tmin = 1.f, lambda_min = 0.f;
		unsigned int result1 = false;
		result1 = _ray_aabb(p_from, inv_dir, signs, bounds, tmin, lambda_min, lambda_max);
		if (result1) {
			if (node->is_internal()) {
				if (depth > threshold) {
					if (aux_stack.is_empty()) {
						aux_stack.resize(ALLOCA_STACK_SIZE * 2);
						memcpy(aux_stack.ptr(), alloca_stack, ALLOCA_STACK_SIZE * sizeof(const Node *));
						alloca_stack = nullptr;
					} else {
						aux_stack.resize(aux_stack.size() * 2);
					}
					stack = aux_stack.ptr();
					threshold = aux_stack.size() - 2;
				}
				stack[depth++] = node->children[0];
				stack[depth++] = node->children[1];
			} else {
				if (r_result(node->data)) {
					return;
				}
			}
		}
	} while (depth > 0);
}
