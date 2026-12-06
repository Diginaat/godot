#define M_PI 3.14159265359
#define M_TAU 6.28318530718
#define ROUGHNESS_MAX_LOD 5

#define MAX_VOXEL_GI_INSTANCES 8
#define MAX_VIEWS 2

#extension GL_KHR_shader_subgroup_ballot : enable
#extension GL_KHR_shader_subgroup_arithmetic : enable

#include "../cluster_data_inc.glsl"
#include "../decal_data_inc.glsl"
#include "../oct_inc.glsl"
#include "../scene_data_inc.glsl"

#if !defined(MODE_RENDER_DEPTH) || defined(MODE_RENDER_MATERIAL) || defined(MODE_RENDER_SDF) || defined(MODE_RENDER_NORMAL_ROUGHNESS) || defined(MODE_RENDER_VOXEL_GI) || defined(TANGENT_USED) || defined(NORMAL_MAP_USED) || defined(BENT_NORMAL_MAP_USED) || defined(LIGHT_ANISOTROPY_USED)
#ifndef NORMAL_USED
#define NORMAL_USED
#endif
#endif

#if !defined(TANGENT_USED) && (defined(NORMAL_MAP_USED) || defined(BENT_NORMAL_MAP_USED) || defined(LIGHT_ANISOTROPY_USED))
#define TANGENT_USED
#endif

layout(push_constant, std430) uniform DrawCall {
	uint instance_index;
	uint uv_offset;
	uint multimesh_motion_vectors_current_offset;
	uint multimesh_motion_vectors_previous_offset;
	uint multimesh_visible_ids_offset;
	uint cluster_lod_group; // Cluster LOD debug draw only: the drawn group, 0xffffffff otherwise.
#ifdef UBERSHADER
	uint sc_packed_0;
	uint sc_packed_1;
	uint sc_packed_2;
	uint uc_packed_0;
#endif
}
draw_call;

/* Specialization Constants */

#ifdef UBERSHADER

#define POLYGON_CULL_DISABLED 0
#define POLYGON_CULL_FRONT 1
#define POLYGON_CULL_BACK 2

// Pull the constants from the draw call's push constants.
uint sc_packed_0() {
	return draw_call.sc_packed_0;
}

uint sc_packed_1() {
	return draw_call.sc_packed_1;
}

uint uc_cull_mode() {
	return (draw_call.uc_packed_0 >> 0) & 3U;
}

// The specialization bits an ubershader pipeline keeps (see
// sc_ddgi_probe_capture()); the others come from the draw call.
layout(constant_id = 1) const uint pso_ubershader_packed_1 = 0;

#else

// Pull the constants from the pipeline's specialization constants.
layout(constant_id = 0) const uint pso_sc_packed_0 = 0;
layout(constant_id = 1) const uint pso_sc_packed_1 = 0;

uint sc_packed_0() {
	return pso_sc_packed_0;
}

uint sc_packed_1() {
	return pso_sc_packed_1;
}

#endif

bool sc_use_forward_gi() {
	return ((sc_packed_0() >> 0) & 1U) != 0;
}

bool sc_use_light_projector() {
	return ((sc_packed_0() >> 1) & 1U) != 0;
}

bool sc_use_light_soft_shadows() {
	return ((sc_packed_0() >> 2) & 1U) != 0;
}

bool sc_use_directional_soft_shadows() {
	return ((sc_packed_0() >> 3) & 1U) != 0;
}

bool sc_decal_use_mipmaps() {
	return ((sc_packed_0() >> 4) & 1U) != 0;
}

bool sc_projector_use_mipmaps() {
	return ((sc_packed_0() >> 5) & 1U) != 0;
}

bool sc_use_depth_fog() {
	return ((sc_packed_0() >> 6) & 1U) != 0;
}

bool sc_use_lightmap_bicubic_filter() {
	return ((sc_packed_0() >> 7) & 1U) != 0;
}

uint sc_soft_shadow_samples() {
	return (sc_packed_0() >> 8) & 63U;
}

uint sc_penumbra_shadow_samples() {
	return (sc_packed_0() >> 14) & 63U;
}

uint sc_directional_soft_shadow_samples() {
	return (sc_packed_0() >> 20) & 63U;
}

uint sc_directional_penumbra_shadow_samples() {
	return (sc_packed_0() >> 26) & 63U;
}

bool sc_multimesh() {
	return ((sc_packed_1() >> 0) & 1U) != 0;
}

bool sc_multimesh_format_2d() {
	return ((sc_packed_1() >> 1) & 1U) != 0;
}

bool sc_multimesh_has_color() {
	return ((sc_packed_1() >> 2) & 1U) != 0;
}

bool sc_multimesh_has_custom_data() {
	return ((sc_packed_1() >> 3) & 1U) != 0;
}

bool sc_fog_use_legacy_blending() {
	return ((sc_packed_1() >> 4) & 1U) != 0;
}

bool sc_cluster_has_area_light() {
	return ((sc_packed_1() >> 5) & 1U) != 0;
}

bool sc_use_lightmap_specular() {
	return ((sc_packed_1() >> 6) & 1U) != 0;
}

bool sc_ddgi_probe_capture() {
#ifdef UBERSHADER
	// A pipeline constant even in the ubershader: only reflection probe
	// captures under DDGI use this code, and as a draw-time choice it made
	// every ubershader pipeline about 6% more work for the driver. Capture
	// draws get their own ubershader pipelines.
	return ((pso_ubershader_packed_1 >> 8) & 1U) != 0;
#else
	return ((sc_packed_1() >> 8) & 1U) != 0;
#endif
}

bool sc_multimesh_gpu_culling() {
	return ((sc_packed_1() >> 9) & 1U) != 0;
}

// Draws of the GPU path for eligible instances (docs/renderer, Phase 2) read
// the instance data a compute pass wrote (binding 47) instead of the CPU's.
bool sc_gpu_instances() {
	return ((sc_packed_1() >> 10) & 1U) != 0;
}

// A light in the frame has a size. When false the sized-light shading is
// compiled out, because its registers slowed point lights down even when
// no light took that path (docs/rendering/PERFORMANCE.md).
bool sc_use_light_size() {
	return ((sc_packed_1() >> 11) & 1U) != 0;
}

bool sc_material_feedback() {
	return ((sc_packed_1() >> 7) & 1U) != 0;
}

float sc_luminance_multiplier() {
	// Not used in clustered renderer but we share some code with the mobile renderer that requires this.
	return 1.0;
}

layout(constant_id = 2) const bool sc_emulate_point_size = false;

#ifdef POINT_SIZE_USED

#define VERTEX_INDEX (sc_emulate_point_size ? gl_InstanceIndex : gl_VertexIndex)
#define RAW_INSTANCE_INDEX (sc_emulate_point_size ? (gl_VertexIndex / 6) : gl_InstanceIndex)

#else

#define VERTEX_INDEX gl_VertexIndex
#define RAW_INSTANCE_INDEX gl_InstanceIndex

#endif

// Both built-in INSTANCE_ID and transform/custom-data/motion lookups retain
// source identity, regardless of the order of atomic visibility appends.
#define INSTANCE_INDEX int(sc_multimesh_gpu_culling() ? multimesh_visible_ids.data[draw_call.multimesh_visible_ids_offset + uint(RAW_INSTANCE_INDEX)] : uint(RAW_INSTANCE_INDEX))

#define REFLECTION_MULTIPLIER 1.0

#define SDFGI_MAX_CASCADES 8

/* Set 0: Base Pass (never changes) */

#include "../light_data_inc.glsl"

layout(set = 0, binding = 2) uniform sampler shadow_sampler;

#define INSTANCE_FLAGS_DYNAMIC (1 << 3)
#define INSTANCE_FLAGS_NON_UNIFORM_SCALE (1 << 4)
#define INSTANCE_FLAGS_USE_GI_BUFFERS (1 << 5)
#define INSTANCE_FLAGS_USE_SDFGI (1 << 6)
#define INSTANCE_FLAGS_USE_LIGHTMAP_CAPTURE (1 << 7)
#define INSTANCE_FLAGS_USE_LIGHTMAP (1 << 8)
#define INSTANCE_FLAGS_USE_SH_LIGHTMAP (1 << 9)
#define INSTANCE_FLAGS_USE_VOXEL_GI (1 << 10)
#define INSTANCE_FLAGS_PARTICLES (1 << 11)
#define INSTANCE_FLAGS_PARTICLE_TRAIL_SHIFT 16
#define INSTANCE_FLAGS_FADE_SHIFT 24
//3 bits of stride
#define INSTANCE_FLAGS_PARTICLE_TRAIL_MASK 0xFF

#define SCREEN_SPACE_EFFECTS_FLAGS_USE_SSAO (1 << 0)
#define SCREEN_SPACE_EFFECTS_FLAGS_USE_SSIL (1 << 1)
#define SCREEN_SPACE_EFFECTS_FLAGS_USE_SSR (1 << 2)
#define SCREEN_SPACE_EFFECTS_FLAGS_RESOLVE_SSR (1 << 3)
#define SCREEN_SPACE_EFFECTS_FLAGS_USE_SSCS (1 << 4)
#define SCREEN_SPACE_EFFECTS_FLAGS_USE_PLANAR_REFLECTIONS (1 << 5)

#define REFLECTION_FLAGS_DDGI_OVERRIDES_PROBE_AMBIENT (1 << 0)
#define REFLECTION_FLAGS_DDGI_IN_PROBE_CAPTURE (1 << 1)
#define REFLECTION_FLAGS_PROBES_CAPTURED_WITH_DDGI (1 << 2)

layout(set = 0, binding = 3, std430) restrict readonly buffer OmniLights {
	LightData data[];
}
omni_lights;

layout(set = 0, binding = 4, std430) restrict readonly buffer SpotLights {
	LightData data[];
}
spot_lights;

layout(set = 0, binding = 5, std430) restrict readonly buffer AreaLights {
	LightData data[];
}
area_lights;

layout(set = 0, binding = 6, std430) restrict readonly buffer ReflectionProbeData {
	ReflectionData data[];
}
reflections;

layout(set = 0, binding = 7, std140) uniform DirectionalLights {
	DirectionalLightData data[MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS];
}
directional_lights;

#define LIGHTMAP_FLAG_USE_DIRECTION 1
#define LIGHTMAP_FLAG_USE_SPECULAR_DIRECTION 2

#define LIGHTMAP_SHADOWMASK_MODE_NONE 0
#define LIGHTMAP_SHADOWMASK_MODE_REPLACE 1
#define LIGHTMAP_SHADOWMASK_MODE_OVERLAY 2
#define LIGHTMAP_SHADOWMASK_MODE_ONLY 3

struct Lightmap {
	mat3x4 normal_xform_and_specular_intensity; // "normal_xform" is the 3x3 matrix. "specular_intensity" is the 4th row of the 1st column.
	vec2 light_texture_size;
	float exposure_normalization;
	uint flags;
};

layout(set = 0, binding = 8, std140) restrict readonly buffer Lightmaps {
	Lightmap data[];
}
lightmaps;

struct LightmapCapture {
	vec4 sh[9];
};

layout(set = 0, binding = 9, std140) restrict readonly buffer LightmapCaptures {
	LightmapCapture data[];
}
lightmap_captures;

layout(set = 0, binding = 10) uniform texture2D decal_atlas;
layout(set = 0, binding = 11) uniform texture2D decal_atlas_srgb;

layout(set = 0, binding = 12, std430) restrict readonly buffer Decals {
	DecalData data[];
}
decals;

layout(set = 0, binding = 13, std430) restrict readonly buffer GlobalShaderUniformData {
	vec4 data[];
}
global_shader_uniforms;

struct SDFVoxelGICascadeData {
	vec3 position;
	float to_probe;
	ivec3 probe_world_offset;
	float to_cell; // 1/bounds * grid_size
	vec3 pad;
	float exposure_normalization;
};

layout(set = 0, binding = 14, std140) uniform SDFGI {
	vec3 grid_size;
	uint max_cascades;

	bool use_occlusion;
	int probe_axis_size;
	float probe_to_uvw;
	float normal_bias;

	vec3 lightprobe_tex_pixel_size;
	float energy;

	vec3 lightprobe_uv_offset;
	float y_mult;

	vec3 occlusion_clamp;
	uint pad3;

	vec3 occlusion_renormalize;
	uint pad4;

	vec3 cascade_probe_size;
	uint pad5;

	SDFVoxelGICascadeData cascades[SDFGI_MAX_CASCADES];
}
sdfgi;

layout(set = 0, binding = 15) uniform sampler DEFAULT_SAMPLER_LINEAR_WITH_MIPMAPS_CLAMP;

layout(set = 0, binding = 16) uniform texture2D best_fit_normal_texture;

layout(set = 0, binding = 17) uniform texture2D dfg;

layout(set = 0, binding = 18) uniform texture2D ltc_lut1;

layout(set = 0, binding = 19) uniform texture2D ltc_lut2;

layout(set = 0, binding = 20) uniform texture2D area_light_atlas;

// Specular occlusion from AO, N.V and roughness (specular_occlusion_lut.h).
layout(set = 0, binding = 21) uniform texture3D specular_occlusion_lut;
/* Set 1: Render Pass (changes per render pass) */

layout(set = 1, binding = 0, std140) uniform SceneDataBlock {
	SceneData data;
	SceneData prev_data;
}
scene_data_block;

struct ImplementationData {
	uint cluster_shift;
	uint cluster_width;
	uint cluster_type_size;
	uint max_cluster_element_count_div_32;

	uint ss_effects_flags;
	float ssao_light_affect;
	float ssao_ao_affect;
	uint pad1;

	mat4 sdf_to_bounds;

	ivec3 sdf_offset;
	uint pad2;

	ivec3 sdf_size;
	bool gi_upscale_for_msaa;

	bool volumetric_fog_enabled;
	float volumetric_fog_inv_length;
	float volumetric_fog_detail_spread;
	uint volumetric_fog_pad;

	// Reflection probes under DDGI (rendering/global_illumination/reflections/).
	float reflection_normalization; // Strength 0..1 of the DDGI normalization of probe reflections.
	float reflection_normalization_max; // Upper clamp of the normalization factor.
	uint reflection_flags;
	uint reflection_pad;
};

layout(set = 1, binding = 1, std140) uniform ImplementationDataBlock {
	ImplementationData data;
}
implementation_data_block;

#define implementation_data implementation_data_block.data

struct InstanceData {
	mat3x4 transform;
	vec4 compressed_aabb_position_pad; // .xyz: compressed AABB position. .w: material table slot (uint bits).
	vec3 compressed_aabb_size_pad; // Only .xyz is used. .w is padding.
	uint material_feedback_index; // Index into the material feedback buffer.
	vec4 uv_scale;
	uint flags;
	uint instance_uniforms_ofs; //base offset in global buffer for instance variables
	uint gi_offset; //GI information when using lightmapping (VCT or lightmap index)
	uint layer_mask;
	mat3x4 prev_transform;
	vec4 lightmap_uv_scale;
#ifdef USE_DOUBLE_PRECISION
	vec4 model_precision;
	vec4 prev_model_precision;
#endif
};

layout(set = 1, binding = 2, std430) buffer restrict readonly InstanceDataBuffer {
	InstanceData data[];
}
instances;

layout(set = 1, binding = 46, std430) readonly buffer MultiMeshVisibleIDs {
	uint data[];
}
multimesh_visible_ids;

// The GPU path (sc_gpu_instances()) builds the drawn instance's data from
// its instance table record, its member and bucket, and the view's flags
// (gpu_instance_data()), as _fill_instance_data() would write it. No copy
// per member is kept (OD10).
struct GPUInstanceRecord { // GPUInstanceTable::Record, 96 bytes.
	mat3x4 transform;
	uint flags;
	uint instance_uniforms_ofs;
	uint layer_mask;
	uint generation;
	vec3 aabb_position;
	uint gpu_flags;
	vec3 aabb_size;
	float lod_scale;
};

struct GPUInstanceBucket { // RenderForwardClustered::GPUInstanceBucketData, 80 bytes.
	vec3 compressed_aabb_position;
	uint ids_first;
	vec3 compressed_aabb_size;
	uint material_feedback_index;
	vec4 uv_scale;
	uint command;
	uint capacity;
	uint lod_count;
	uint lod_edges_first;
	uint depth_command;
	uint pad0;
	uint pad1;
	uint pad2;
};

layout(set = 1, binding = 47, std430) buffer restrict readonly GPUInstanceTable {
	GPUInstanceRecord records[];
}
gpu_instance_table;

// Per GPU path draw, the instances it draws (member indices).
layout(set = 1, binding = 48, std430) buffer restrict readonly GPUInstanceIDs {
	uint data[];
}
gpu_instance_ids;

layout(set = 1, binding = 49, std430) buffer restrict readonly GPUInstanceMembers {
	uvec4 data[]; // Table slot, bucket, material table slot, unused.
}
gpu_instance_members;

layout(set = 1, binding = 50, std430) buffer restrict readonly GPUInstanceBuckets {
	GPUInstanceBucket data[];
}
gpu_instance_buckets;

layout(set = 1, binding = 51, std430) buffer restrict readonly GPUInstanceView {
	uint flags; // GPU_INSTANCE_VIEW_* of the last camera view (gpu_instances.cpp).
}
gpu_instance_view;

// Previous transforms of the instances that moved last frame; a record
// points to its entry from bit GPU_INSTANCE_PREV_SHIFT of gpu_flags (entry
// plus one; 0: the previous transform is the transform).
layout(set = 1, binding = 52, std430) buffer restrict readonly GPUInstancePrev {
	mat3x4 data[];
}
gpu_instance_prev;

#define GPU_INSTANCE_PREV_SHIFT 8u
#define GPU_INSTANCE_FLAG_MOVED 1u
#define GPU_INSTANCE_FLAG_CAN_SDFGI 2u
#define GPU_INSTANCE_VIEW_USE_GI_BUFFERS 1u
#define GPU_INSTANCE_VIEW_USE_SDFGI 2u
#define GPU_INSTANCE_VIEW_MOTION 8u

// What _fill_render_list() and _fill_instance_data() write for an opaque
// instance without lightmap, VoxelGI, fade or motion pass. Shadow passes
// read none of the view-dependent flags.
InstanceData gpu_instance_data(uint p_member) {
	uvec4 member = gpu_instance_members.data[p_member];
	GPUInstanceRecord record = gpu_instance_table.records[member.x];
	GPUInstanceBucket bucket = gpu_instance_buckets.data[member.y];
	uint view_flags = gpu_instance_view.flags;

	uint flags = (record.flags & ~(0xFFu << INSTANCE_FLAGS_FADE_SHIFT)) | (255u << INSTANCE_FLAGS_FADE_SHIFT);
	if (bool(record.gpu_flags & GPU_INSTANCE_FLAG_MOVED) && !bool(view_flags & GPU_INSTANCE_VIEW_MOTION)) {
		flags |= INSTANCE_FLAGS_DYNAMIC; // The motion pass computes motion vectors instead.
	}
	if (bool(view_flags & GPU_INSTANCE_VIEW_USE_GI_BUFFERS)) {
		flags |= INSTANCE_FLAGS_USE_GI_BUFFERS;
	}
	if (bool(view_flags & GPU_INSTANCE_VIEW_USE_SDFGI) && bool(record.gpu_flags & GPU_INSTANCE_FLAG_CAN_SDFGI)) {
		flags |= INSTANCE_FLAGS_USE_SDFGI;
	}

	InstanceData data;
	data.transform = record.transform;
	data.compressed_aabb_position_pad = vec4(bucket.compressed_aabb_position, uintBitsToFloat(member.z)); // .w: material table slot (D036).
	data.compressed_aabb_size_pad = vec3(bucket.compressed_aabb_size);
	data.material_feedback_index = bucket.material_feedback_index;
	data.uv_scale = bucket.uv_scale;
	data.flags = flags;
	data.instance_uniforms_ofs = record.instance_uniforms_ofs;
	data.gi_offset = 0xFFFFFFFFu;
	data.layer_mask = record.layer_mask;
	uint prev_entry = record.gpu_flags >> GPU_INSTANCE_PREV_SHIFT;
	data.prev_transform = prev_entry != 0u ? gpu_instance_prev.data[prev_entry - 1u] : record.transform;
	data.lightmap_uv_scale = vec4(0.0, 0.0, 1.0, 1.0); // Read only with INSTANCE_FLAGS_USE_LIGHTMAP; the GPU path takes no lightmapped instances.
#ifdef USE_DOUBLE_PRECISION
	data.model_precision = vec4(0.0);
	data.prev_model_precision = vec4(0.0);
#endif
	return data;
}

// The drawn instance's data, loaded once per stage (scene_instance_load())
// for the GPU path, and in the ubershader for both paths: there a field
// read from either buffer per use compiled two loads at every use, and the
// driver's work on the ubershader pipelines (the cold stall) grew with them.
InstanceData scene_instance;

void scene_instance_load(uint p_instance_index) {
	if (sc_gpu_instances()) {
		scene_instance = gpu_instance_data(p_instance_index);
	}
#ifdef UBERSHADER
	else {
		scene_instance = instances.data[p_instance_index];
	}
#endif
}

#ifdef UBERSHADER
#define SCENE_INSTANCE(m_field) (scene_instance.m_field)
#else
#define SCENE_INSTANCE(m_field) (sc_gpu_instances() ? scene_instance.m_field : instances.data[instance_index].m_field)
#endif

#ifdef USE_RADIANCE_OCTMAP_ARRAY

layout(set = 1, binding = 3) uniform texture2DArray radiance_octmap;

#else

layout(set = 1, binding = 3) uniform texture2D radiance_octmap;

#endif

layout(set = 1, binding = 4) uniform texture2DArray reflection_atlas;

layout(set = 1, binding = 5) uniform texture2D shadow_atlas;

layout(set = 1, binding = 6) uniform texture2D directional_shadow_atlas;

layout(set = 1, binding = 7) uniform texture2DArray lightmap_textures[MAX_LIGHTMAP_TEXTURES * 2];

layout(set = 1, binding = 8) uniform texture3D voxel_gi_textures[MAX_VOXEL_GI_INSTANCES];

layout(set = 1, binding = 9, std430) buffer restrict readonly ClusterBuffer {
	uint data[];
}
cluster_buffer;

layout(set = 1, binding = 10) uniform sampler decal_sampler;

layout(set = 1, binding = 11) uniform sampler light_projector_sampler;

layout(set = 1, binding = 12 + 0) uniform sampler SAMPLER_NEAREST_CLAMP;
layout(set = 1, binding = 12 + 1) uniform sampler SAMPLER_LINEAR_CLAMP;
layout(set = 1, binding = 12 + 2) uniform sampler SAMPLER_NEAREST_WITH_MIPMAPS_CLAMP;
layout(set = 1, binding = 12 + 3) uniform sampler SAMPLER_LINEAR_WITH_MIPMAPS_CLAMP;
layout(set = 1, binding = 12 + 4) uniform sampler SAMPLER_NEAREST_WITH_MIPMAPS_ANISOTROPIC_CLAMP;
layout(set = 1, binding = 12 + 5) uniform sampler SAMPLER_LINEAR_WITH_MIPMAPS_ANISOTROPIC_CLAMP;
layout(set = 1, binding = 12 + 6) uniform sampler SAMPLER_NEAREST_REPEAT;
layout(set = 1, binding = 12 + 7) uniform sampler SAMPLER_LINEAR_REPEAT;
layout(set = 1, binding = 12 + 8) uniform sampler SAMPLER_NEAREST_WITH_MIPMAPS_REPEAT;
layout(set = 1, binding = 12 + 9) uniform sampler SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT;
layout(set = 1, binding = 12 + 10) uniform sampler SAMPLER_NEAREST_WITH_MIPMAPS_ANISOTROPIC_REPEAT;
layout(set = 1, binding = 12 + 11) uniform sampler SAMPLER_LINEAR_WITH_MIPMAPS_ANISOTROPIC_REPEAT;

#ifdef MODE_RENDER_SDF

layout(r16ui, set = 1, binding = 24) uniform restrict writeonly uimage3D albedo_volume_grid;
layout(r32ui, set = 1, binding = 25) uniform restrict writeonly uimage3D emission_grid;
layout(r32ui, set = 1, binding = 26) uniform restrict writeonly uimage3D emission_aniso_grid;
layout(r32ui, set = 1, binding = 27) uniform restrict uimage3D geom_facing_grid;

//still need to be present for shaders that use it, so remap them to something
#define depth_buffer shadow_atlas
#define color_buffer shadow_atlas
#define normal_roughness_buffer shadow_atlas

#define multiviewSampler sampler2D
#else

#ifdef USE_MULTIVIEW
layout(set = 1, binding = 24) uniform texture2DArray depth_buffer;
layout(set = 1, binding = 25) uniform texture2DArray color_buffer;
layout(set = 1, binding = 26) uniform texture2DArray normal_roughness_buffer;
layout(set = 1, binding = 27) uniform texture2DArray ao_buffer;
layout(set = 1, binding = 28) uniform texture2DArray ambient_buffer;
layout(set = 1, binding = 29) uniform texture2DArray reflection_buffer;
#define multiviewSampler sampler2DArray
#else // USE_MULTIVIEW
layout(set = 1, binding = 24) uniform texture2D depth_buffer;
layout(set = 1, binding = 25) uniform texture2D color_buffer;
layout(set = 1, binding = 26) uniform texture2D normal_roughness_buffer;
layout(set = 1, binding = 27) uniform texture2D ao_buffer;
layout(set = 1, binding = 28) uniform texture2D ambient_buffer;
layout(set = 1, binding = 29) uniform texture2D reflection_buffer;
#define multiviewSampler sampler2D
#endif
layout(set = 1, binding = 30) uniform texture2DArray sdfgi_lightprobe_texture;
layout(set = 1, binding = 31) uniform texture3D sdfgi_occlusion_cascades;

struct VoxelGIData {
	mat4 xform; // 64 - 64

	vec3 bounds; // 12 - 76
	float dynamic_range; // 4 - 80

	float bias; // 4 - 84
	float normal_bias; // 4 - 88
	bool blend_ambient; // 4 - 92
	uint mipmaps; // 4 - 96

	vec3 octree_size; // 12 - 108
	float exposure_normalization; // 4 - 112
};

layout(set = 1, binding = 32, std140) uniform VoxelGIs {
	VoxelGIData data[MAX_VOXEL_GI_INSTANCES];
}
voxel_gi_instances;

layout(set = 1, binding = 33) uniform texture3D volumetric_fog_texture;

#ifdef USE_MULTIVIEW
layout(set = 1, binding = 34) uniform texture2DArray ssil_buffer;
layout(set = 1, binding = 35) uniform texture2DArray ssr_buffer;
layout(set = 1, binding = 36) uniform texture2DArray ssr_mip_level_buffer;
layout(set = 1, binding = 37) uniform texture2DArray sscs_buffer;
#else
layout(set = 1, binding = 34) uniform texture2D ssil_buffer;
layout(set = 1, binding = 35) uniform texture2D ssr_buffer;
layout(set = 1, binding = 36) uniform texture2D ssr_mip_level_buffer;
layout(set = 1, binding = 37) uniform texture2DArray sscs_buffer;
#endif // USE_MULTIVIEW

// Planar reflections (pixel-projected, see planar_reflections.glsl); single view only.
// Color: reflected radiance, alpha = weight. Params: view depth of the reflector
// plane (0 = no reflector), its thickness, normal distortion, roughness cutoff.
// Physically based atmosphere: in-scattered luminance and transmittance
// from the camera, over the view frustum. Slice k holds the value at
// distance D * ((k + 1) / 32)^2 (SkyRD::update_atmosphere).
layout(set = 1, binding = 53) uniform texture3D atmosphere_aerial_perspective_luminance;
layout(set = 1, binding = 54) uniform texture3D atmosphere_aerial_perspective_transmittance;

void atmosphere_aerial_perspective_process(vec2 p_screen_uv, float p_distance_km, out vec3 r_luminance, out vec3 r_transmittance) {
	const float slices = 32.0;
	// Slice position: slice k at s = k + 1, the camera at s = 0. Both values grow
	// about linearly with distance, so neighbor slices are blended by distance
	// (s^2) rather than by s.
	float s = min(sqrt(max(p_distance_km * scene_data_block.data.atmosphere_inv_ap_distance, 0.0)) * slices, slices);
	float k = min(floor(s), slices - 1.0);
	float f = clamp((s * s - k * k) / (2.0 * k + 1.0), 0.0, 1.0);
	// Between slices k - 1 and k; in front of slice 0, between the camera (nothing) and slice 0.
	bool front = k < 0.5;
	vec3 uvw = vec3(p_screen_uv, (front ? 0.5 : k - 0.5 + f) / slices);
	float first = front ? f : 1.0;
	r_luminance = textureLod(sampler3D(atmosphere_aerial_perspective_luminance, SAMPLER_LINEAR_CLAMP), uvw, 0.0).rgb * first;
	r_transmittance = mix(vec3(1.0), textureLod(sampler3D(atmosphere_aerial_perspective_transmittance, SAMPLER_LINEAR_CLAMP), uvw, 0.0).rgb, first);
}

layout(set = 1, binding = 40) uniform texture2D planar_reflection_color;
layout(set = 1, binding = 41) uniform texture2D planar_reflection_params;

// DDGI probes, for reflection probe captures (REFLECTION_FLAGS_DDGI_IN_PROBE_CAPTURE):
// a capture has no view and so no GI buffer. Zeros (no volumes) in other passes.
#include "../raytracing/ddgi_inc.glsl"

layout(set = 1, binding = 42, std140) uniform DDGIUniforms {
	DDGIDataBlock ddgi;
};

layout(set = 1, binding = 43, std430) restrict readonly buffer DDGIProbes {
	DDGIProbe ddgi_probes[];
};

layout(set = 1, binding = 44) uniform texture2D ddgi_irradiance_atlas;
layout(set = 1, binding = 45) uniform texture2D ddgi_distance_atlas;

#define DDGI_SAMPLER SAMPLER_LINEAR_CLAMP
#define DDGI_SAMPLING
#include "../raytracing/ddgi_sample_inc.glsl"

#endif

vec4 normal_roughness_compatibility(vec4 p_normal_roughness) {
	float roughness = p_normal_roughness.w;
	if (roughness > 0.5) {
		roughness = 1.0 - roughness;
	}
	roughness /= (127.0 / 255.0);
	return vec4(normalize(p_normal_roughness.xyz * 2.0 - 1.0) * 0.5 + 0.5, roughness);
}

// https://google.github.io/filament/Filament.html#toc5.3.4.7
// Note: We have an inverted Y-axis in the DFG; therefore, the roughness value must be inverted.
vec2 prefiltered_dfg(float lod, float NoV) {
	return textureLod(sampler2D(dfg, SAMPLER_LINEAR_CLAMP), vec2(NoV, 1.0 - lod), 0.0).rg;
}

// Compute multiscatter compensation
// https://google.github.io/filament/Filament.html#listing_energycompensationimpl
vec3 get_energy_compensation(vec3 f0, float env) {
	return 1.0 + f0 * (1.0 / env - 1.0);
}

#ifdef TEXTURE_STREAMING
// Texture streaming material feedback buffer access
layout(set = 1, binding = 38, std430) buffer restrict MaterialFeedbackBuffer {
	uint data[];
}
material_feedback;
#endif

/* Set 2 Skeleton & Instancing (can change per item) */

layout(set = 2, binding = 0, std430) restrict readonly buffer Transforms {
	vec4 data[];
}
transforms;

/* Set 3 User Material */
