/**************************************************************************/
/*  mesh_surface_data.h                                                   */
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

#include "core/error/error_list.h"
#include "core/math/aabb.h"
#include "core/templates/vector.h"

// Reads triangles from a mesh surface's GPU buffers, as RenderingDevice
// returns them (RenderingDevice::buffer_get_data_async()).
//
// Layout (RendererRD::MeshStorage, Godot 4.2 and later): the vertex buffer
// starts with the position stream, one position per vertex, followed by
// the normal and tangent stream. A position is three floats (12 bytes), or
// with RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES four 16-bit unorm values whose
// xyz are relative to the surface AABB (the fourth packs the normal).
// Indices are 16 bit when the index buffer holds 2 bytes per index,
// otherwise 32 bit. 2D vertices are not handled (no OSC-GI on 2D meshes).
namespace OSCGIMeshSurfaceData {

// Positions in object space. Fails on a buffer smaller than p_vertex_count
// positions or on 2D vertices.
Error decode_positions(const Vector<uint8_t> &p_vertex_buffer, uint32_t p_vertex_count, uint64_t p_format, const AABB &p_aabb, Vector<Vector3> &r_positions);

// Indices as ints. p_index_buffer_size / p_index_count decides the width.
Error decode_indices(const Vector<uint8_t> &p_index_buffer, uint32_t p_index_count, Vector<int> &r_indices);

} // namespace OSCGIMeshSurfaceData
