/**************************************************************************/
/*  mesh_surface_data.cpp                                                 */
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

#include "mesh_surface_data.h"

#include "core/error/error_macros.h"
#include "servers/rendering/rendering_server_enums.h"

#include <cstring>

Error OSCGIMeshSurfaceData::decode_positions(const Vector<uint8_t> &p_vertex_buffer, uint32_t p_vertex_count, uint64_t p_format, const AABB &p_aabb, Vector<Vector3> &r_positions) {
	ERR_FAIL_COND_V_MSG(p_format & RSE::ARRAY_FLAG_USE_2D_VERTICES, ERR_UNAVAILABLE, "OSC-GI does not cache 2D meshes.");
	const bool compressed = p_format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES;
	const uint32_t stride = compressed ? 4 * sizeof(uint16_t) : 3 * sizeof(float);
	ERR_FAIL_COND_V_MSG(uint64_t(p_vertex_buffer.size()) < uint64_t(p_vertex_count) * stride, ERR_INVALID_DATA, "OSC-GI: vertex buffer smaller than its positions.");

	r_positions.resize(p_vertex_count);
	Vector3 *out = r_positions.ptrw();
	const uint8_t *in = p_vertex_buffer.ptr();
	if (compressed) {
		const Vector3 scale = p_aabb.size / 65535.0f;
		for (uint32_t i = 0; i < p_vertex_count; i++) {
			uint16_t v[4];
			memcpy(v, in + i * stride, sizeof(v));
			out[i] = p_aabb.position + Vector3(v[0], v[1], v[2]) * scale;
		}
	} else {
		for (uint32_t i = 0; i < p_vertex_count; i++) {
			float v[3];
			memcpy(v, in + i * stride, sizeof(v));
			out[i] = Vector3(v[0], v[1], v[2]);
		}
	}
	return OK;
}

Error OSCGIMeshSurfaceData::decode_indices(const Vector<uint8_t> &p_index_buffer, uint32_t p_index_count, Vector<int> &r_indices) {
	r_indices.clear();
	if (p_index_count == 0) {
		return OK;
	}
	const uint64_t bytes = p_index_buffer.size();
	const uint32_t width = bytes >= uint64_t(p_index_count) * 4 ? 4 : 2;
	ERR_FAIL_COND_V_MSG(bytes < uint64_t(p_index_count) * width, ERR_INVALID_DATA, "OSC-GI: index buffer smaller than its indices.");

	r_indices.resize(p_index_count);
	int *out = r_indices.ptrw();
	const uint8_t *in = p_index_buffer.ptr();
	if (width == 2) {
		for (uint32_t i = 0; i < p_index_count; i++) {
			uint16_t v;
			memcpy(&v, in + i * 2, 2);
			out[i] = v;
		}
	} else {
		for (uint32_t i = 0; i < p_index_count; i++) {
			uint32_t v;
			memcpy(&v, in + i * 4, 4);
			out[i] = int(v);
		}
	}
	return OK;
}
