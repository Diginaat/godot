/**************************************************************************/
/*  osc_gi_capabilities.cpp                                               */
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

#include "osc_gi_capabilities.h"

#include "servers/rendering/rendering_device.h"

String OSCGICapabilities::describe() const {
	if (!has_rendering_device) {
		return "OSC-GI unavailable: no RenderingDevice (Compatibility renderer or headless).";
	}
	if (supports_hardware_tracing()) {
		return "OSC-GI supported on " + device_name + ".";
	}
	String missing;
	if (!ray_query) {
		missing += " ray queries";
	}
	if (!buffer_device_address) {
		missing += " buffer device addresses";
	}
	return "OSC-GI unavailable on " + device_name + ", missing:" + missing + ".";
}

OSCGICapabilities OSCGICapabilities::query() {
	OSCGICapabilities caps;
	RenderingDevice *rd = RenderingDevice::get_singleton();
	if (rd == nullptr) {
		return caps;
	}
	caps.has_rendering_device = true;
	caps.ray_query = rd->has_feature(RD::SUPPORTS_RAY_QUERY);
	caps.raytracing_pipeline = rd->has_feature(RD::SUPPORTS_RAYTRACING_PIPELINE);
	caps.buffer_device_address = rd->has_feature(RD::SUPPORTS_BUFFER_DEVICE_ADDRESS);
	caps.half_float = rd->has_feature(RD::SUPPORTS_HALF_FLOAT);
	caps.device_name = rd->get_device_name();
	return caps;
}
