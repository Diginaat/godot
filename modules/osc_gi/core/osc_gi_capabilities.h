/**************************************************************************/
/*  osc_gi_capabilities.h                                                 */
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

#include "core/string/ustring.h"

// What the current RenderingDevice offers OSC-GI.
//
// The hardware path traces with inline ray queries from compute shaders:
// a ray tracing pipeline alone is not enough (some drivers expose
// pipelines without ray queries). It also needs buffer device addresses,
// because hit shading reads vertex and index data through the addresses in
// RenderRaytracing's geometry buffer. When any of these is missing,
// OSC-GI stays off and the renderer keeps its other GI.
struct OSCGICapabilities {
	bool has_rendering_device = false;
	bool ray_query = false;
	bool raytracing_pipeline = false;
	bool buffer_device_address = false;
	bool half_float = false;
	String device_name;

	bool supports_hardware_tracing() const {
		return has_rendering_device && ray_query && buffer_device_address;
	}

	// One line for logs and the editor: what is missing, or "supported".
	String describe() const;

	// Reads the features of RenderingDevice::get_singleton(). Safe to call
	// before the device exists (everything is false then).
	static OSCGICapabilities query();
};
