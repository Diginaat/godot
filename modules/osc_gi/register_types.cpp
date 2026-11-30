/**************************************************************************/
/*  register_types.cpp                                                    */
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

#include "register_types.h"

#include "core/osc_gi_settings.h"

#ifdef RD_ENABLED
#include "rendering/osc_gi_renderer.h"

// Owned by the module; registered with Forward+ for the whole run.
static OSCGIRenderer *osc_gi_renderer = nullptr;
#endif

void initialize_osc_gi_module(ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_SERVERS) {
		// The renderer reads these settings, so they exist before it starts.
		OSCGISettings::register_project_settings();
#ifdef RD_ENABLED
		// Registering costs nothing per frame while OSC-GI is off: the
		// provider returns after one cached project setting lookup.
		osc_gi_renderer = memnew(OSCGIRenderer);
		RenderGIProviderRD::register_provider(osc_gi_renderer);
#endif
	}
}

void uninitialize_osc_gi_module(ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_SERVERS) {
#ifdef RD_ENABLED
		if (osc_gi_renderer != nullptr) {
			RenderGIProviderRD::unregister_provider(osc_gi_renderer);
			memdelete(osc_gi_renderer);
			osc_gi_renderer = nullptr;
		}
#endif
	}
}
