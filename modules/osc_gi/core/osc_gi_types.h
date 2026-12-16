/**************************************************************************/
/*  osc_gi_types.h                                                        */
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

#include "core/typedefs.h"

// Fixed parameters of the on-surface radiance caches.
//
// The values come from "Radiance Caching with On-Surface Caches for
// Real-Time Global Illumination" (Tatzgern et al., Proc. ACM CGIT 7(3),
// 2024, https://doi.org/10.1145/3675382), called "the paper" in this module.
// They are reference values, not tuned for this renderer yet: see
// docs/DESIGN_DECISIONS.md before changing one, and record the measurement
// that justifies the change there.
//
// Everything a user can tune lives in OSCGISettings instead; these are the
// layout constants the CPU and GPU code must agree on.
namespace OSCGI {

// Directions per cache entry: an 8 x 8 hemisphere (paper section 3.1.1).
// Both caches use the same resolution so one mapping serves both.
inline constexpr uint32_t HEMISPHERE_RESOLUTION = 8;
inline constexpr uint32_t HEMISPHERE_TEXELS = HEMISPHERE_RESOLUTION * HEMISPHERE_RESOLUTION;

// Cache entries per allocation block side: blocks of 2 x 2 entries (paper
// section 4.3; the earlier OSC work used 8 x 8 and wasted most of them on
// fine geometry). Not to be confused with the 8 x 8 directions inside one
// entry.
inline constexpr uint32_t BLOCK_ENTRIES_PER_SIDE = 2;
inline constexpr uint32_t BLOCK_ENTRIES = BLOCK_ENTRIES_PER_SIDE * BLOCK_ENTRIES_PER_SIDE;

// The triangle ID grid that maps cache texels back to triangles is this
// many mip levels finer than the cache it serves (paper section 3.1.1 and
// figures 4 and 5): -2 means 4 x 4 triangle cells per cache entry.
inline constexpr int TRIANGLE_ID_MIP_BIAS = -2;
inline constexpr uint32_t TRIANGLE_CELLS_PER_ENTRY_SIDE = 1u << uint32_t(-TRIANGLE_ID_MIP_BIAS);

// Regular updates touch one texel quad in this many per frame, rotating
// (paper section 3.1). New entries are always updated.
inline constexpr uint32_t UPDATE_PHASES = 4;

// Mip levels of the primary cache per island. Level 0 is the finest; each
// level halves the entry count per side.
inline constexpr uint32_t MAX_MIP_LEVELS = 8;

// World-grid payload: total irradiance, point, normal, indirect irradiance.
// Each entry is one std430 vec4; the key is a separate uint32_t.
inline constexpr uint32_t GRID_DATA_STRIDE = 4;

// Handle of a block in the GPU block pool: 24 bits of slot index and 8 bits
// of generation, so a handle read after its block was evicted and reused
// fails validation instead of reading another surface's light.
inline constexpr uint32_t HANDLE_INDEX_BITS = 24;
inline constexpr uint32_t HANDLE_INDEX_MASK = (1u << HANDLE_INDEX_BITS) - 1;
inline constexpr uint32_t HANDLE_GENERATION_SHIFT = HANDLE_INDEX_BITS;
inline constexpr uint32_t HANDLE_GENERATION_MASK = 0xFFu;
inline constexpr uint32_t INVALID_HANDLE = 0xFFFFFFFFu;
inline constexpr uint32_t MAX_BLOCKS = HANDLE_INDEX_MASK; // Index HANDLE_INDEX_MASK is never handed out.

// Marks a triangle the island builder rejected (degenerate or no area).
inline constexpr uint32_t INVALID_ISLAND = 0xFFFFFFFFu;
inline constexpr uint32_t INVALID_TRIANGLE = 0xFFFFFFFFu;

} // namespace OSCGI
