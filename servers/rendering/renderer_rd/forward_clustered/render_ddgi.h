/**************************************************************************/
/*  render_ddgi.h                                                         */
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

#include "core/math/random_pcg.h"
#include "core/math/vector3i.h"
#include "servers/rendering/renderer_rd/shaders/raytracing/ddgi_apply.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/raytracing/ddgi_update.glsl.gen.h"
#include "servers/rendering/renderer_rd/storage_rd/render_buffer_custom_data_rd.h"
#include "servers/rendering/rendering_device.h"
#include "servers/rendering/storage/environment_storage.h"

#define RB_SCOPE_DDGI SNAME("ddgi")
// Low resolution apply data (rendering/global_illumination/ddgi/apply_resolution).
#define RB_SCOPE_DDGI_LOW SNAME("ddgi_low")
#define RB_TEX_DDGI_LOW0 SNAME("data0")
#define RB_TEX_DDGI_LOW1 SNAME("data1")
#define RB_TEX_DDGI_LOW2 SNAME("data2")
#define RB_TEX_DDGI_LOW3 SNAME("data3")
// Near-field rays (rendering/global_illumination/ddgi/near_field_rays), one
// texel per low resolution block.
#define RB_TEX_DDGI_NF_PROBE SNAME("nf_probe")
#define RB_TEX_DDGI_NF_RAY SNAME("nf_ray")
#define RB_TEX_DDGI_NF_RAW SNAME("nf_raw")
#define RB_TEX_DDGI_NF_HISTORY0 SNAME("nf_history0")
#define RB_TEX_DDGI_NF_HISTORY1 SNAME("nf_history1")
#define RB_TEX_DDGI_NF_GEOMETRY0 SNAME("nf_geometry0")
#define RB_TEX_DDGI_NF_GEOMETRY1 SNAME("nf_geometry1")
#define RB_TEX_DDGI_NF_OBJECT SNAME("nf_object")
#define RB_TEX_DDGI_NF_OBJECT_WEIGHT SNAME("nf_object_weight")
#define RB_TEX_DDGI_NF_NOISE SNAME("nf_noise")
#define RB_TEX_DDGI_NF_MOMENTS0 SNAME("nf_moments0")
#define RB_TEX_DDGI_NF_MOMENTS1 SNAME("nf_moments1")

class RenderDataRD;
class RenderSceneBuffersRD;

namespace RendererSceneRenderImplementation {

class RenderRaytracing;
struct RTViewportState;

// GPU data layouts, shared with shaders/raytracing/ddgi_inc.glsl.

// std140, 160 bytes.
struct DDGIVolumeGPU {
	float world_to_local[12]; // Rows of a 3x4 affine transform.
	float local_to_world[12];
	int32_t grid[4]; // xyz: probes per axis, w: global index of the first probe.
	int32_t scroll[4]; // xyz: storage offset, w: flags.
	float spacing[4]; // x: spacing, y: normal bias, z: view bias, w: max ray distance.
	float params[4]; // x: energy, y: hysteresis, z: update weight, w: edge blend (probes).
};
static_assert(sizeof(DDGIVolumeGPU) == 160, "DDGIVolumeGPU must match the std140 layout of DDGIVolume");

// std140.
struct DDGIDataGPU {
	DDGIVolumeGPU volumes[8];
	int32_t volume_reset[8][4];
	float ray_rotation[12];
	float camera_view_projection[16];
	float camera_position[4];
	uint32_t counts[4]; // Volumes, rays per probe, fixed rays per probe, update capacity.
	uint32_t atlas[4]; // Irradiance texels, distance texels, probes per row, frame.
	float atlas_inv_size[4];
	float schedule[4]; // Base update rate, total probes, max radiance per ray, bounce energy.
	float miss_color[4];
	float smoothing[4]; // x: blend of the display irradiance toward the probes' per frame, y: 1 keeps the update budget full (adaptive budget), z: brightness clamp threshold, w: unused.
};
static_assert(sizeof(DDGIDataGPU) == 1632, "DDGIDataGPU must match the std140 layout of DDGIDataBlock");

// std430, 80 bytes.
struct DDGIProbeGPU {
	float offset[3];
	uint32_t state;
	float urgency;
	float variability;
	uint32_t last_update_frame;
	float pending_change;
	uint32_t updates;
	uint32_t history_rays;
	uint32_t pad[2];
	float guide[4];
	float guide_next[4];
};
static_assert(sizeof(DDGIProbeGPU) == 80, "DDGIProbeGPU must match DDGIProbe");

/// Resources the ray tracing scene set binds at 34-40 (raytracing_ddgi_inc.glsl).
struct RTDDGIBindings {
	RID uniform_buffer;
	RID irradiance_atlas;
	RID distance_atlas;
	RID probe_buffer;
	RID ray_data;
	RID update_list;
	RID ray_bounce;
	/// True when the dispatch traces probe rays instead of camera paths.
	bool trace = false;
	/// Emissive lights mode: the apply pass lights surfaces from emitters
	/// directly, so probe rays sample emitters as lights instead of seeing them.
	bool emitters_as_lights = false;
	/// Near-field rays: one ray per low resolution block (update_list holds
	/// the rays, ray_data is per block) instead of probe rays.
	bool near_field = false;
};

/// Dynamic diffuse global illumination: ray traced irradiance probes for the
/// Forward+ rasterizer. See DDGI.md in the repository root.
///
/// The probes are traced with the path tracer's ray tracing pipeline (same
/// TLAS, materials, custom shader hit groups, lights and sky); the raygen
/// shader switches to probe rays when RT_PARAM_DDGI_TRACE is set. The result
/// reaches the scene shader through the GI ambient buffer, like SDFGI.
class RenderDDGI {
public:
	enum {
		MAX_VOLUMES = 8,
		MAX_CASCADES = 4,
		MAX_FIXED_RAYS = 32, // DDGI_MAX_FIXED_RAYS in ddgi_inc.glsl.
	};

	enum DebugMode {
		DEBUG_DISABLED,
		DEBUG_INDIRECT_LIGHT,
		DEBUG_PROBE_IRRADIANCE,
		DEBUG_PROBE_DISTANCE,
		DEBUG_PROBE_STATES,
		DEBUG_PROBE_PRIORITY,
		DEBUG_CASCADES,
	};

	/// Workload settings from rendering/global_illumination/ddgi/*.
	struct Quality {
		uint32_t rays_per_probe = 128;
		uint32_t probes_per_frame = 2048;
		uint32_t irradiance_texels = 6;
		uint32_t distance_texels = 14;
		float gpu_time_budget_ms = 0.0;
		// Brightness clamp threshold of probe updates (0: off); only the Low
		// and Custom presets use it (rendering/global_illumination/ddgi/brightness_clamp).
		float brightness_clamp = 0.0;
		// Pixels per side of a block of the low resolution apply; 1: full
		// resolution (rendering/global_illumination/ddgi/apply_resolution).
		uint32_t apply_block = 1;
	};
	static Quality get_quality();

	/// Per-viewport probe state (each camera has its own volumes).
	class ViewportData : public RenderBufferCustomDataRD {
		GDCLASS(ViewportData, RenderBufferCustomDataRD)

	public:
		// What the resources were created for; a change reallocates them.
		int cascades = 0;
		Vector3i grid;
		Quality quality;
		uint32_t capacity = 0;

		uint32_t total_probes = 0;
		uint32_t probes_per_row = 0;
		Size2i irradiance_size;
		Size2i distance_size;

		RID data_buffer;
		RID probe_buffer;
		RID update_list;
		RID stats_buffer;
		RID fixed_history; // Luminance and hit distance (two halfs) of each fixed ray at the previous update, MAX_FIXED_RAYS per probe.
		// The frame (DDGIDataGPU atlas.w) each probe was last sampled by a
		// surface in the apply pass; 0: never. The scheduler favors them.
		RID sampled_frame;
		// Emissive lights (center, radius, radiance) for the apply pass.
		RID emitter_buffer;
		uint32_t emitter_capacity = 0;
		RID ray_data;
		// Per probe ray, where its hit needs the probes' light (one uvec4 per ray,
		// see MODE_BOUNCE in ddgi_update.glsl): looked up in a compute pass after
		// the trace, which is much cheaper than inside the ray tracing pipeline.
		RID ray_bounce;
		RID irradiance_atlas; // What the probe updates write.
		// What surfaces sample: eases toward irradiance_atlas every frame, so a
		// probe's update never shows as a jump (see DDGI.md, "Smooth light changes").
		RID irradiance_display;
		RID distance_atlas;

		// Near-field rays: the rays (header + one uvec4 per block), their
		// bounce data, and the passes' parameters.
		RID nf_rays;
		RID nf_bounce;
		RID nf_params;
		RID nf_moving; // Shapes of moving objects (RenderRaytracing::ddgi_moving).
		RID nf_bins[2]; // Light leaving the moving objects' sides, last frame's and this frame's.
		uint32_t nf_bins_parity = 0;
		uint32_t nf_blocks = 0;
		uint32_t nf_parity = 0; // Which history texture is this frame's.
		bool nf_history_valid = false;

		// The GI reflection buffer holds DDGI's constant (alpha -1) when it
		// is this texture and DDGI wrote it the frame before.
		RID reflection_written;
		uint64_t reflection_frame = 0;

		bool node_volume = false; // The volumes were set up for a DDGIVolume node (fixed), not the camera.
		uint32_t realtime_offset = 0; // Realtime updates: first probe of the next frame's chunk.
		uint64_t baked_version = 0; // Baked data uploaded into the atlases, 0 for none.

		struct VolumeState {
			Vector3i origin; // World probe index of logical probe (0,0,0).
			Vector3i scroll;
			Vector3 center;
			float spacing = 0.0;
			bool valid = false;
		};
		VolumeState volumes[MAX_VOLUMES];

		uint32_t frame = 0;
		uint32_t update_capacity_used = 0; // Probes the trace dispatch covers (budget control).
		// Probe updates since the probes were last reset, and how many of the
		// reflection probe recapture points (1, 4, 16 updates of every probe)
		// they passed (see get_capture_generation()). The adaptive budget
		// (rendering/global_illumination/ddgi/adaptive_budget) stays full for the
		// first four.
		uint64_t updates_since_reset = 0;
		int capture_milestone = 0;
		// The light state (directional lights, the background's energy) last
		// seen and the frame it changed: reflection probes are captured again
		// once DDGI has caught up, and the adaptive budget stays full meanwhile.
		uint32_t light_hash = 0;
		uint32_t light_changed_frame = 0;
		uint32_t light_recapture_frame = 0;
		bool light_recapture_pending = false;
		RandomPCG rng;

		virtual void configure(RenderSceneBuffersRD *p_render_buffers) override {}
		virtual void free_data() override;
	};

private:
	enum UpdateMode {
		UPDATE_SCHEDULE,
		UPDATE_BLEND_IRRADIANCE,
		UPDATE_BLEND_DISTANCE,
		UPDATE_RELOCATE_CLASSIFY,
		UPDATE_SMOOTH,
		UPDATE_BOUNCE,
		UPDATE_MODE_MAX,
	};

	enum ApplyMode {
		APPLY_GI,
		APPLY_DEBUG_PROBES,
		APPLY_MARK,
		APPLY_LOW,
		APPLY_UPSAMPLE,
		APPLY_GI_EMITTERS,
		APPLY_LOW_EMITTERS,
		APPLY_NF_RESOLVE,
		APPLY_NF_TEMPORAL,
		APPLY_NF_FILTER,
		APPLY_MODE_MAX,
	};

	struct UpdatePushConstant {
		uint32_t total_probes;
		uint32_t schedule_new_only;
		uint32_t realtime; // Every probe in turn, in chunks of the update capacity.
		uint32_t realtime_offset;
	};

	struct ApplyPushConstant {
		float inv_projection[16];
		float cam_rotation[12];
		int32_t screen_size[2];
		uint32_t flags; // 1: half resolution GI buffer. Bits 8-15: low resolution block size.
		uint32_t debug_mode;
	};
	static_assert(sizeof(ApplyPushConstant) == 128, "Push constants are limited to 128 bytes");

	// std140, ddgi_apply.glsl DDGINearFieldParams.
	struct NFParams {
		float prev_view_projection[16];
		float params[4]; // Max ray distance, frame, minimum history blend, history valid.
		int32_t size[4]; // Low resolution size, block size, moving objects.
	};
	static constexpr uint32_t NF_PARAMS_SIZE = 96;
	static_assert(sizeof(NFParams) == NF_PARAMS_SIZE, "NFParams must match DDGINearFieldParams");

	DdgiUpdateShaderRD update_shader;
	RID update_shader_version;
	RID update_pipelines[UPDATE_MODE_MAX];

	DdgiApplyShaderRD apply_shader;
	RID apply_shader_version;
	RID apply_pipelines[APPLY_MODE_MAX];

	bool initialized = false;
	// The probes of the last view that applied DDGI (weak: views come and go).
	// Reflection probe captures have no view of their own and sample these.
	ObjectID capture_source;
	uint64_t capture_generation = 0;
	// The apply variants with emissive lights need ray queries.
	bool emitters_supported = false;
	/// rendering/global_illumination/ddgi/emissive_lights, if the GPU can do it.
	bool _emissive_lights() const;
	/// Always false: near-field rays are disabled (see render_ddgi.cpp).
	static bool _near_field_rays();

	Ref<ViewportData> _get_viewport_data(RenderSceneBuffersRD *p_render_buffers);
	/// The probe data these buffers sample (their GI source's for a mirror pass), null if none.
	static Ref<ViewportData> _get_existing_data(RenderSceneBuffersRD *p_render_buffers);
	void _allocate(ViewportData *p_data, int p_cascades, const Vector3i &p_grid, const Quality &p_quality);
	/// The buffers that depend on rays per probe and probes per frame only:
	/// changing those (realtime updates on or off) keeps the probes' light.
	void _allocate_rays(ViewportData *p_data, const Quality &p_quality);
	uint32_t _setup_volumes(ViewportData *p_data, const RenderDataRD *p_render_data, DDGIDataGPU &r_gpu);
	/// Allocates (or reallocates) the viewport's resources for the current
	/// settings and uploads baked probes when needed. Null on failure.
	Ref<ViewportData> _prepare_viewport(RenderDataRD *p_render_data, Quality &r_quality);
	/// Fills the frame's uniform data (volumes, atlas layout, schedule).
	void _write_frame_data(ViewportData *p_data, const RenderDataRD *p_render_data, const Quality &p_quality, uint32_t p_capacity, DDGIDataGPU &r_gpu);
	bool _upload_baked(ViewportData *p_data, const RendererEnvironmentStorage::DDGISettings &p_settings);

public:
	void initialize();

	/// True when DDGI should run for this view (enabled, Forward+ RT available
	/// or baked probes only, not a reflection probe, path tracing off).
	static bool is_enabled_for(const RenderDataRD *p_render_data);

	/// Baked probe data (DDGIProbeData) that fits the environment's volume.
	static bool baked_data_matches(const RendererEnvironmentStorage::DDGISettings &p_settings);
	/// True when the view only samples baked probes: no ray tracing at all.
	static bool is_baked_only(const RenderDataRD *p_render_data);

	/// Uploads baked probes if needed and fills the frame data, without
	/// tracing (baked only mode).
	void update_baked(RenderDataRD *p_render_data);

	/// The probes of a viewport (atlases, offsets, states and the volume they
	/// belong to) for DDGIProbeData, or an empty dictionary.
	Dictionary get_probe_data(RenderSceneBuffersRD *p_render_buffers);

	/// The sampling resources (as get_sampling_resources()) of the last view
	/// that applied DDGI, for reflection probe captures, which have no view of
	/// their own. False when no view has probes.
	bool get_capture_resources(RID &r_data_buffer, RID &r_probe_buffer, RID &r_irradiance_atlas, RID &r_distance_atlas);
	/// Changes when reflection probes should be captured again because the
	/// probes they sample have converged further: after 1, 4 and 16 updates of
	/// every probe since a reset, and when baked probes are uploaded. "Once"
	/// probes are otherwise captured in the first frames, while most DDGI probes
	/// are still untraced (dark bands, blotches). Also after the light changes
	/// (directional lights, the sky's energy), once the probes followed it.
	uint64_t get_capture_generation() const { return capture_generation; }

	/// What sampling the probes needs (as ddgi_sample_inc.glsl does), for
	/// other passes such as volumetric fog. False when the viewport has no
	/// probes yet.
	bool get_sampling_resources(RenderSceneBuffersRD *p_render_buffers, RID &r_data_buffer, RID &r_probe_buffer, RID &r_irradiance_atlas, RID &r_distance_atlas);

	/// Updates the probes: schedule, trace (with the given RT scene uniform
	/// set setup callback), blend, relocate and classify. Called after the TLAS
	/// is built for this frame.
	void update_probes(RenderDataRD *p_render_data, RenderRaytracing *p_raytracing, RTViewportState *p_rt_state, uint32_t p_rt_flags);

	/// Writes the diffuse indirect light into the GI ambient buffer, at half
	/// the internal resolution if p_half_resolution.
	/// p_tlas and p_emitters (RenderRaytracing::ddgi_emitters) when the probes
	/// were traced this frame: emissive surfaces then light the GI directly.
	/// p_raytracing, p_rt_state and p_rt_flags: for the near-field rays
	/// (null when the probes weren't traced this frame).
	void apply(RenderDataRD *p_render_data, const RID *p_normal_roughness_slices, bool p_half_resolution, RID p_tlas = RID(), const LocalVector<float> *p_emitters = nullptr, RenderRaytracing *p_raytracing = nullptr, RTViewportState *p_rt_state = nullptr, uint32_t p_rt_flags = 0);

	/// Debug view of the probes over the internal color buffer (before tonemapping).
	void debug_draw(RenderDataRD *p_render_data);

	/// GI ambient buffer for the "Indirect Light" and "Cascades" debug views.
	static bool debug_shows_gi_buffer(const RenderDataRD *p_render_data);

	~RenderDDGI();
};

} // namespace RendererSceneRenderImplementation
