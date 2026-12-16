#[compute]

#version 460

#VERSION_DEFINES

// OSC-GI cache passes, one mode per variant (OSCGICache::Mode):
//
// MODE_EVICT      per block: free blocks unused for the lifetime, re-insert
//                 the others into the (cleared) hash table, and list the
//                 entries to update this frame (new ones, and a rotating
//                 quarter of the rest; paper section 3.1).
// MODE_CLAMP      one thread: caps the update counts at the budgets.
// MODE_VISIBILITY per pixel: ray query to the depth buffer's point, finds or
//                 allocates the primary entry there, stores this frame's
//                 sample point for it, and writes the pixel's entry index.
// MODE_SECONDARY  per listed secondary entry (64 threads, one per direction):
//                 direct light from the scene's lights plus cosine rays into
//                 other secondary entries (last frame's values), written to
//                 a scratch slot.
// MODE_COMMIT     per listed secondary entry: scratch to the stable buffer.
// MODE_PRIMARY    per listed primary entry (64 threads): one ray per
//                 direction, radiance from the secondary entry it hits (or
//                 the sky), temporal blend, SH projection.
// MODE_FILTER     per listed primary entry: SH averaged over the entries
//                 around it in its island (cache-space spatial filter,
//                 paper section 3.4), skipping neighbors facing elsewhere.
// MODE_RESOLVE    per pixel: SH irradiance of the four entries around the
//                 pixel (bilinear in cache space) with the pixel's own
//                 normal, into the GI ambient buffer.
// MODE_REFLECT    per pixel: reflections (paper section 3.6). Rough enough
//                 surfaces read the incoming radiance of their primary entry
//                 through a GGX-shaped lobe (no rays); smoother ones trace one
//                 reflection ray (GGX visible normal sample) whose hit reads
//                 the secondary cache.
// MODE_GRID       per world grid cell (D5): updates the cells that no
//                 secondary entry feeds (surfaces without islands, beyond
//                 the GI distance).

#if defined(MODE_VISIBILITY) || defined(MODE_SECONDARY) || defined(MODE_PRIMARY) || defined(MODE_REFLECT) || defined(MODE_GRID)
#define USES_RAYS
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_nonuniform_qualifier : require
#endif

#if defined(MODE_SECONDARY) || defined(MODE_PRIMARY)
layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;
#elif defined(MODE_VISIBILITY) || defined(MODE_RESOLVE) || defined(MODE_REFLECT)
layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;
#else
layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;
#endif

#include "osc_gi_common_inc.glsl"

// Must match OSCGICache::FrameParams (std140).
layout(set = 0, binding = 27, std140) uniform FrameParamsBlock {
	vec4 camera_position; // w: GI distance.
	vec4 sky; // xy: octahedral border, z: energy, w: mip level.
	vec4 miss_color; // rgb: radiance of rays that leave without a sky, w: 1 when the sky texture is used.
	uint frame;
	uint block_capacity;
	uint table_mask;
	uint lifetime;
	uint max_primary_updates;
	uint max_secondary_updates;
	uint light_count;
	uint secondary_rays;
	float diffuse_history;
	float primary_mip_bias;
	float secondary_size;
	float pixel_angle; // Radians per pixel at the screen center.
	uint debug_mode;
	uint geometry_count;
	uint emissive_count; // Emissive meshes sampled as lights (RT_EmissiveMeshData).
	float emissive_exposure; // Scene emissive exposure normalization (as the path tracer).
	vec4 reflection; // x: roughness below which reflections trace rays, y: 1 glossy on, z: 1 sharp on.
	uvec4 grid; // x: world grid cells - 1 (D5), y: 1 when instances need the alpha test, z: 1 foliage in the world grid, w: 1 world grid on.
	vec4 options; // x: spatial filter radius, y: invalidation sensitivity (0 never), z: flags (1 diffuse, 2 emissive lighting), w: update rate scale (adaptive quality).
}
params;

// Entries updated per frame at most (whole blocks of 4), scaled down by the
// adaptive quality while OSC-GI is over its GPU time budget.
uint osc_update_limit(bool p_secondary) {
	uint limit = p_secondary ? params.max_secondary_updates : params.max_primary_updates;
	return max(uint(float(limit) * params.options.w) & ~3u, 64u);
}

// Noise-aware temporal control of an entry (as SVGF and ReLAX use a
// pixel's temporal variance, per cache entry here). An entry keeps the
// fast moments (mean and mean square, exponential average over about 4
// updates) of one scalar per update (its mean luminance). From them:
// - a change is a new value farther from the history than both the
//   relative threshold and 3 standard deviations of the entry's own
//   update noise: dark entries lit by a few lucky rays no longer reset
//   their history on noise, real changes still reset it at once;
// - the moments also widen the spatial filter of noisy entries (FILTER).
struct OscNoise {
	bool changed;
	float history; // Cap of the sample count for the blend weight.
	float mean; // New moments to store.
	float square;
};

OscNoise osc_noise_update(float p_count, float p_mean, float p_square, float p_now, float p_history_value, float p_relative) {
	OscNoise n;
	bool fresh = p_count <= 0.0;
	// sigma from the moments before this update: independent of this
	// sample, so neither the threshold nor the history length is
	// correlated with its noise (that would bias the blend).
	float sigma = fresh ? 0.0 : sqrt(max(p_square - p_mean * p_mean, 0.0));
	n.mean = fresh ? p_now : mix(p_mean, p_now, 0.25);
	n.square = fresh ? p_now * p_now : mix(p_square, p_now * p_now, 0.25);
	// The test compares the fast mean of the earlier updates (not this
	// one) with the history: the decision cannot depend on this sample.
	// Resetting on a bright outlier gave it a large blend weight while dark
	// outliers could not trigger, so dark entries drifted bright (+15 to
	// +30% in the texture view). A real change shows one update later. The
	// fast mean's own noise is about 0.38 sigma (exponential weight 1/4).
	float difference = abs(p_mean - p_history_value) * params.options.y; // invalidation_sensitivity.
	n.changed = !fresh && params.options.y > 0.0 && difference > max(p_relative * max(p_history_value, p_mean), 3.0 * 0.38 * sigma) + 1e-4;
	if (n.changed) {
		n.mean = p_now;
		n.square = p_now * p_now;
	}
	// The history length does not follow the entry's noise: a bright
	// outlier raises sigma, a longer history then keeps that outlier
	// longer, and dark entries drifted 36% bright over 900 frames. It is
	// the preset's diffuse_history for every entry.
	n.history = params.diffuse_history;
	if (any(isnan(vec2(n.mean, n.square))) || any(isinf(vec2(n.mean, n.square)))) {
		n.mean = 0.0;
		n.square = 0.0;
	}
	return n;
}

// --- Scene ----------------------------------------------------------------

#if defined(USES_RAYS)
layout(set = 0, binding = 2) uniform accelerationStructureEXT tlas;

// Per RenderRaytracing geometry index: x surface record (or INVALID),
// y instance surface slot, z world scale (float bits).
layout(set = 0, binding = 3, std430) restrict readonly buffer GeometryMap {
	uvec4 geometry_map[];
};

struct SurfaceRecord {
	uint first_triangle;
	uint triangle_count;
	uint first_island;
	uint texel_size_bits; // Mip 0 entry size in object units.
};
layout(set = 0, binding = 4, std430) restrict readonly buffer Surfaces {
	SurfaceRecord surfaces[];
};

struct TriangleRecord {
	uint island;
	uint pad;
	vec2 corner0;
	vec2 corner1;
	vec2 corner2;
};
layout(set = 0, binding = 5, std430) restrict readonly buffer Triangles {
	TriangleRecord triangles[];
};

// Per global island: x size at mip 0, y size, z min mip.
layout(set = 0, binding = 6, std430) restrict readonly buffer Islands {
	uvec4 islands[];
};

// RenderRaytracing's RT_GeometryData (128 bytes = 32 words per geometry).
layout(set = 0, binding = 7, std430) restrict readonly buffer GeometryData {
	uint geometry_words[];
};
#endif

#if defined(USES_RAYS)
// RenderRaytracing's RT_MaterialData (96 bytes = 24 words per geometry):
// 0 albedo texture, 2 ORM texture, 3 emission texture, 4-7 albedo color,
// 8-10 emission color, 11 emission strength, 12 metallic, 15 flags,
// 16-17 UV scale, 18-19 UV offset.
layout(set = 0, binding = 8, std430) restrict readonly buffer MaterialData {
	uint material_words[];
};

// The textures RT_MaterialData indexes (the path tracer's bindless list;
// index 0 is white), and a trilinear repeating sampler.
layout(set = 1, binding = 0) uniform texture2D material_textures[];
layout(set = 0, binding = 34) uniform sampler material_sampler;
#endif

// --- Cache structures -----------------------------------------------------

#if !defined(MODE_RESOLVE)
layout(set = 0, binding = 9, std430) restrict coherent buffer Table {
	uint table[];
};
#endif

// Per block: x key lo, y key hi, z last used frame, w flags.
layout(set = 0, binding = 10, std430) restrict coherent buffer BlockMeta {
	uvec4 block_meta[];
};

#if !defined(MODE_RESOLVE)
layout(set = 0, binding = 11, std430) restrict coherent buffer FreeList {
	uint free_list[];
};

// 0 free blocks, 1 allocation failures, 2 allocations, 3 live blocks,
// 4 table full, 5 history resets (change detection), 6 world grid
// updates, 7 world grid full.
layout(set = 0, binding = 12, std430) restrict coherent buffer Counters {
	uint counters[];
};
#endif

#if defined(MODE_EVICT) || defined(MODE_CLAMP) || defined(MODE_SECONDARY) || defined(MODE_COMMIT) || defined(MODE_PRIMARY) || defined(MODE_FILTER)
// Primary list at [0, max_primary_updates), secondary at
// [max_primary_updates, + max_secondary_updates).
layout(set = 0, binding = 13, std430) restrict coherent buffer UpdateList {
	uint update_list[];
};
// Indirect dispatch: primary (x, y, z), secondary (x, y, z).
layout(set = 0, binding = 14, std430) restrict coherent buffer DispatchArgs {
	uint dispatch_args[];
};
#endif

// Per entry: [2e] position (xyz, w 1 when sampled this frame), [2e + 1]
// geometric normal (xyz) and sample count (w).
layout(set = 0, binding = 15, std430) restrict coherent buffer EntrySurface {
	vec4 entry_surface[];
};

#if defined(MODE_SECONDARY) || defined(MODE_COMMIT) || defined(MODE_PRIMARY) || defined(MODE_REFLECT) || defined(MODE_GRID)
// Per entry, 64 texels of rgb radiance + hit distance as two half2.
layout(set = 0, binding = 16, std430) restrict coherent buffer EntryRadiance {
	uvec2 entry_radiance[];
};
#endif

#if defined(MODE_SECONDARY) || defined(MODE_COMMIT)
layout(set = 0, binding = 17, std430) restrict coherent buffer EntryScratch {
	uvec2 entry_scratch[];
};
#endif

#if defined(MODE_PRIMARY) || defined(MODE_FILTER) || defined(MODE_SECONDARY) || defined(MODE_REFLECT) || defined(MODE_GRID)
// Per primary entry: 9 SH coefficients (rgb in xyz), as updated. The w
// channels (secondary entries too, which have no SH): 0 and 1 the noise
// moments (OscNoise), 2 the last update's value, 3 the sequence counter,
// 4 to 6 a secondary entry's anchor point (its light-change test point).
layout(set = 0, binding = 18, std430) restrict coherent buffer EntrySH {
	vec4 entry_sh[];
};
#endif

#if defined(MODE_EVICT)
// One bit per instance surface slot: the instance moved this frame
// (OSCGIGPUScene).
layout(set = 0, binding = 31, std430) restrict readonly buffer MovedSlots {
	uint moved_slots[];
};
#endif

#if defined(MODE_FILTER) || defined(MODE_RESOLVE) || defined(MODE_REFLECT)
// The same after the spatial filter; what the resolve reads.
layout(set = 0, binding = 29, std430) restrict coherent buffer EntrySHFiltered {
	vec4 entry_sh_filtered[];
};
#endif

#if defined(MODE_PRIMARY) || defined(MODE_SECONDARY) || defined(MODE_REFLECT) || defined(MODE_GRID)
// Per entry: albedo (rgb), emission (rgb).
layout(set = 0, binding = 19, std430) restrict coherent buffer EntryMaterial {
	vec4 entry_material[];
};

// core/radiance_hemisphere.h HemisphereTexelIntegrals: per texel the mean
// direction (xyz), and the mean SH basis (9 values in 3 vec4).
layout(set = 0, binding = 20, std140) uniform HemisphereTables {
	vec4 mean_direction[64];
	vec4 mean_sh[192];
}
hemisphere;

layout(set = 0, binding = 22) uniform texture2D sky_radiance;
layout(set = 0, binding = 1) uniform sampler linear_sampler;
#endif

#if defined(MODE_SECONDARY) || defined(MODE_GRID)
// RT_LightData (80 bytes = 20 floats).
layout(set = 0, binding = 21, std430) restrict readonly buffer Lights {
	float light_words[];
};
// RenderRaytracing's RT_EmissiveMeshData (96 bytes = 24 floats).
layout(set = 0, binding = 30, std430) restrict readonly buffer EmissiveMeshes {
	float emissive_words[];
};
#endif

#if defined(MODE_VISIBILITY)
layout(set = 0, binding = 0) uniform texture2D depth_buffer;
layout(set = 0, binding = 1) uniform sampler nearest_sampler;
#endif

#if defined(MODE_VISIBILITY) || defined(MODE_RESOLVE) || defined(MODE_REFLECT)
// The four entries around the pixel (index + 1, 0 none). Pixel weight holds
// bilinear xy, world cell + 1 (0 none), and distance-based surface coverage.
// Float32 preserves every cell index exactly (at most 2^20 cells).
layout(rgba32ui, set = 0, binding = 23) uniform restrict uimage2D pixel_entry;
layout(rgba32f, set = 0, binding = 28) uniform restrict image2D pixel_weight;
layout(rgba16f, set = 0, binding = 25) uniform restrict writeonly image2D ambient_image;
layout(rgba16f, set = 0, binding = 26) uniform restrict writeonly image2D reflection_image;

layout(push_constant, std430) uniform ViewParams {
	mat4 inv_projection; // Includes the depth correction of the depth buffer.
	vec4 view_to_world[3]; // Rows of the camera transform (3x4).
	ivec2 size;
	uint pad0;
	uint pad1;
}
view;
#endif

#if defined(MODE_RESOLVE)
layout(set = 0, binding = 24) uniform texture2D normal_roughness_buffer;
layout(set = 0, binding = 1) uniform sampler nearest_sampler;
#endif

#if defined(MODE_REFLECT)
layout(set = 0, binding = 0) uniform texture2D depth_buffer;
layout(set = 0, binding = 24) uniform texture2D normal_roughness_buffer;
#endif

// --- Helpers --------------------------------------------------------------

#if !defined(MODE_RESOLVE)
// The block holding p_key, or OSC_INVALID.
uint osc_table_find(uvec2 p_key) {
	uint slot = osc_key_hash(p_key) & params.table_mask;
	for (uint probe = 0u; probe < OSC_TABLE_MAX_PROBES; probe++) {
		uint value = table[slot];
		if (value == OSC_TABLE_EMPTY) {
			return OSC_INVALID;
		}
		if ((value & OSC_TABLE_PENDING) == 0u) {
			uint block = value - 1u;
			if (block_meta[block].x == p_key.x && block_meta[block].y == p_key.y) {
				return block;
			}
		}
		slot = (slot + 1u) & params.table_mask;
	}
	return OSC_INVALID;
}

// Puts an existing block into the table (MODE_EVICT rebuild). No two blocks
// share a key, so this never meets its own key.
void osc_table_insert_block(uint p_block, uvec2 p_key) {
	uint slot = osc_key_hash(p_key) & params.table_mask;
	for (uint probe = 0u; probe < OSC_TABLE_MAX_PROBES; probe++) {
		if (atomicCompSwap(table[slot], OSC_TABLE_EMPTY, p_block + 1u) == OSC_TABLE_EMPTY) {
			return;
		}
		slot = (slot + 1u) & params.table_mask;
	}
	atomicAdd(counters[4], 1u); // Table too full: the block is unreachable this frame.
}

// Finds the block for p_key, or allocates it. OSC_INVALID while another
// thread inserts the same key (it will exist next frame), when the pool is
// empty, or when the table is too full.
uint osc_table_find_or_allocate(uvec2 p_key, uint p_flags) {
	uint hash = osc_key_hash(p_key);
	uint tag = OSC_TABLE_PENDING | (hash >> 1u);
	uint slot = hash & params.table_mask;
	for (uint probe = 0u; probe < OSC_TABLE_MAX_PROBES; probe++) {
		uint value = table[slot];
		if (value == OSC_TABLE_EMPTY) {
			uint previous = atomicCompSwap(table[slot], OSC_TABLE_EMPTY, tag);
			if (previous == OSC_TABLE_EMPTY) {
				// Claimed: take a free block.
				uint free_count = atomicAdd(counters[0], 0xFFFFFFFFu);
				if (int(free_count) <= 0) {
					atomicAdd(counters[0], 1u);
					atomicAdd(counters[1], 1u);
					atomicExchange(table[slot], OSC_TABLE_EMPTY);
					return OSC_INVALID;
				}
				uint block = free_list[free_count - 1u];
				block_meta[block] = uvec4(p_key, params.frame, OSC_BLOCK_LIVE | OSC_BLOCK_NEW | p_flags);
				for (uint e = 0u; e < 4u; e++) {
					entry_surface[(block * 4u + e) * 2u] = vec4(0.0);
					entry_surface[(block * 4u + e) * 2u + 1u] = vec4(0.0);
				}
				memoryBarrierBuffer();
				atomicExchange(table[slot], block + 1u);
				atomicAdd(counters[2], 1u);
				return block;
			}
			value = previous;
		}
		if ((value & OSC_TABLE_PENDING) != 0u) {
			if (value == tag) {
				return OSC_INVALID; // Probably this key, being inserted.
			}
		} else {
			uint block = value - 1u;
			if (block_meta[block].x == p_key.x && block_meta[block].y == p_key.y) {
				return block;
			}
		}
		slot = (slot + 1u) & params.table_mask;
	}
	atomicAdd(counters[4], 1u);
	return OSC_INVALID;
}
#endif

#if defined(USES_RAYS)
layout(buffer_reference, std430, buffer_reference_align = 4) readonly buffer OscWords {
	uint v[];
};

uint osc_geometry_word(uint p_geometry, uint p_word) {
	return geometry_words[p_geometry * 32u + p_word];
}

// Object-space corner positions of a triangle, from the geometry's vertex
// and index buffers through their device addresses (RT_GeometryData).
// Compressed meshes are in their AABB's unit space, as their BLAS is.
// The vertex indices of a triangle (16-bit, 32-bit or no index buffer).
uvec3 osc_triangle_indices(uint p_geometry, uint p_primitive) {
	uvec2 index_address = uvec2(osc_geometry_word(p_geometry, 4u), osc_geometry_word(p_geometry, 5u));
	uint index_format = osc_geometry_word(p_geometry, 15u);
	uvec3 index = uvec3(p_primitive * 3u) + uvec3(0u, 1u, 2u);
	if (index_format == 0u) {
		OscWords words = OscWords(index_address);
		uvec3 w = uvec3(words.v[index.x >> 1u], words.v[index.y >> 1u], words.v[index.z >> 1u]);
		index = (w >> ((index & 1u) * 16u)) & 0xFFFFu;
	} else if (index_format == 1u) {
		OscWords words = OscWords(index_address);
		index = uvec3(words.v[index.x], words.v[index.y], words.v[index.z]);
	}
	return index;
}

// UV1 at the corners of a triangle (RT_GeometryData attributes; compressed
// meshes store unorm16 UVs scaled by uv_scale_packed), or false without.
bool osc_triangle_uvs(uint p_geometry, uvec3 p_index, out vec2 r_uv[3]) {
	uint uv_offset = osc_geometry_word(p_geometry, 13u);
	uvec2 attribute_address = uvec2(osc_geometry_word(p_geometry, 2u), osc_geometry_word(p_geometry, 3u));
	if (uv_offset == 0xFFFFFFFFu || all(equal(attribute_address, uvec2(0u)))) {
		return false;
	}
	uint stride = osc_geometry_word(p_geometry, 12u) / 4u;
	uint offset = uv_offset / 4u;
	OscWords attributes = OscWords(attribute_address);
	if ((osc_geometry_word(p_geometry, 17u) & 1u) != 0u) {
		vec2 scale = unpackHalf2x16(osc_geometry_word(p_geometry, 14u));
		for (uint k = 0u; k < 3u; k++) {
			uint packed = attributes.v[p_index[k] * stride + offset];
			r_uv[k] = vec2(float(packed & 0xFFFFu), float(packed >> 16u)) / 65535.0;
			if (scale.x != 0.0 || scale.y != 0.0) {
				r_uv[k] = (r_uv[k] - 0.5) * scale;
			}
		}
	} else {
		for (uint k = 0u; k < 3u; k++) {
			uint word = p_index[k] * stride + offset;
			r_uv[k] = vec2(uintBitsToFloat(attributes.v[word]), uintBitsToFloat(attributes.v[word + 1u]));
		}
	}
	return true;
}

// A material texture's value at a UV and mip level (index 0 is white).
vec4 osc_material_texture(uint p_texture, vec2 p_uv, float p_lod) {
	return textureLod(sampler2D(material_textures[nonuniformEXT(p_texture)], material_sampler), p_uv, p_lod);
}

// The material's UV transform (StandardMaterial3D uv1_scale, uv1_offset).
vec2 osc_material_uv(uint p_m, vec2 p_uv) {
	vec2 scale = vec2(uintBitsToFloat(material_words[p_m + 16u]), uintBitsToFloat(material_words[p_m + 17u]));
	vec2 offset = vec2(uintBitsToFloat(material_words[p_m + 18u]), uintBitsToFloat(material_words[p_m + 19u]));
	return p_uv * scale + offset;
}

// Whether a ray stops at a candidate triangle of a non-opaque instance, as
// the path tracer's any-hit test (ray_query_alpha_test()): alpha scissor
// at the material's threshold, alpha blend with probability alpha (by a
// hash of the ray and the triangle), refraction always.
bool osc_alpha_hit(uint p_geometry, uint p_primitive, vec2 p_barycentrics, uint p_ray_hash) {
	uint m = p_geometry * 24u;
	uint flags = material_words[m + 15u];
	if ((flags & 16u) != 0u) {
		return true;
	}
	float alpha = uintBitsToFloat(material_words[m + 7u]);
	uint texture_index = material_words[m];
	vec2 uv[3];
	if (texture_index != 0u && osc_triangle_uvs(p_geometry, osc_triangle_indices(p_geometry, p_primitive), uv)) {
		vec3 b = vec3(1.0 - p_barycentrics.x - p_barycentrics.y, p_barycentrics);
		alpha *= osc_material_texture(texture_index, osc_material_uv(m, b.x * uv[0] + b.y * uv[1] + b.z * uv[2]), 0.0).a;
	}
	if ((flags & 8u) != 0u) {
		uint h = osc_hash(p_ray_hash ^ osc_hash(p_geometry * 9781u + osc_hash(p_primitive)));
		return float(h) / 4294967296.0 < alpha;
	}
	return alpha >= float((flags >> 16u) & 0xFFu) / 255.0;
}

// A hash of a ray, for the alpha blend test (the same ray agrees with
// itself, different rays and frames differ).
uint osc_ray_hash(vec3 p_origin, vec3 p_direction) {
	return osc_hash(floatBitsToUint(p_origin.x) ^ osc_hash(floatBitsToUint(p_origin.y) ^ osc_hash(floatBitsToUint(p_origin.z) ^ osc_hash(floatBitsToUint(p_direction.x) ^ osc_hash(floatBitsToUint(p_direction.y) + params.frame)))));
}

// Runs a ray query to its end, alpha testing the candidates of non-opaque
// instances (instances without alpha are built opaque and never stop here).
// A macro: a ray query cannot be a function parameter. Without non-opaque
// instances in the scene, rays are traced opaque (OSC_RAY_FLAGS), faster.
#define OSC_RAY_FLAGS (params.grid.y != 0u ? gl_RayFlagsNoneEXT : gl_RayFlagsOpaqueEXT)
#define osc_proceed(m_query, m_ray_hash) \
	while (rayQueryProceedEXT(m_query)) { \
		if (rayQueryGetIntersectionTypeEXT(m_query, false) == gl_RayQueryCandidateIntersectionTriangleEXT && \
				osc_alpha_hit(rayQueryGetIntersectionInstanceCustomIndexEXT(m_query, false), rayQueryGetIntersectionPrimitiveIndexEXT(m_query, false), rayQueryGetIntersectionBarycentricsEXT(m_query, false), m_ray_hash)) { \
			rayQueryConfirmIntersectionEXT(m_query); \
		} \
	}

void osc_fetch_triangle(uint p_geometry, uint p_primitive, out vec3 r_p0, out vec3 r_p1, out vec3 r_p2) {
	uvec2 vertex_address = uvec2(osc_geometry_word(p_geometry, 0u), osc_geometry_word(p_geometry, 1u));
	uint position_stride = osc_geometry_word(p_geometry, 7u);
	uint flags = osc_geometry_word(p_geometry, 17u);
	uvec3 index = osc_triangle_indices(p_geometry, p_primitive);

	OscWords vertices = OscWords(vertex_address);
	vec3 corners[3];
	for (uint k = 0u; k < 3u; k++) {
		uint word = index[k] * (position_stride / 4u);
		if ((flags & 1u) != 0u) {
			uint xy = vertices.v[word];
			uint zw = vertices.v[word + 1u];
			corners[k] = vec3(float(xy & 0xFFFFu), float(xy >> 16u), float(zw & 0xFFFFu)) / 65535.0;
		} else {
			corners[k] = vec3(uintBitsToFloat(vertices.v[word]), uintBitsToFloat(vertices.v[word + 1u]), uintBitsToFloat(vertices.v[word + 2u]));
		}
	}
	r_p0 = corners[0];
	r_p1 = corners[1];
	r_p2 = corners[2];
}

struct OscHit {
	bool valid;
	uint geometry;
	uint primitive;
	vec2 barycentrics;
	float distance;
	vec3 position;
	vec3 normal; // Geometric, facing the ray origin.
	bool back; // The ray met the triangle's back face.
	float area; // The triangle's world area.
};

OscHit osc_trace(vec3 p_origin, vec3 p_direction, float p_t_min, float p_t_max) {
	OscHit hit;
	hit.valid = false;
	rayQueryEXT query;
	rayQueryInitializeEXT(query, tlas, OSC_RAY_FLAGS, 0xFF, p_origin, p_t_min, p_direction, p_t_max);
	osc_proceed(query, osc_ray_hash(p_origin, p_direction));
	if (rayQueryGetIntersectionTypeEXT(query, true) == gl_RayQueryCommittedIntersectionNoneEXT) {
		return hit;
	}
	hit.valid = true;
	hit.geometry = rayQueryGetIntersectionInstanceCustomIndexEXT(query, true);
	hit.primitive = rayQueryGetIntersectionPrimitiveIndexEXT(query, true);
	hit.barycentrics = rayQueryGetIntersectionBarycentricsEXT(query, true);
	hit.distance = rayQueryGetIntersectionTEXT(query, true);
	hit.position = p_origin + p_direction * hit.distance;
	mat4x3 object_to_world = rayQueryGetIntersectionObjectToWorldEXT(query, true);
	vec3 p0;
	vec3 p1;
	vec3 p2;
	osc_fetch_triangle(hit.geometry, hit.primitive, p0, p1, p2);
	p0 = object_to_world * vec4(p0, 1.0);
	p1 = object_to_world * vec4(p1, 1.0);
	p2 = object_to_world * vec4(p2, 1.0);
	vec3 n = cross(p1 - p0, p2 - p0);
	float n_length = length(n);
	hit.area = 0.5 * n_length;
	n = n_length > 0.0 ? n / n_length : -p_direction;
	hit.back = dot(n, p_direction) > 0.0;
	hit.normal = hit.back ? -n : n;
	return hit;
}

// A hit's material as the path tracer's StandardMaterial3D hit group sees
// it: textures times colors. p_footprint is the world size the result
// stands for (a cache entry, a grid cell); the texture mip covers it, so
// the value is the texture's mean over that area.
struct OscSurface {
	vec3 albedo; // Diffuse reflectance (base color times 1 - metallic).
	vec3 emission; // Radiance, with the scene's exposure normalization.
};

OscSurface osc_hit_surface(OscHit p_hit, float p_footprint) {
	uint m = p_hit.geometry * 24u;
	vec3 color = vec3(uintBitsToFloat(material_words[m + 4u]), uintBitsToFloat(material_words[m + 5u]), uintBitsToFloat(material_words[m + 6u]));
	float metallic = uintBitsToFloat(material_words[m + 12u]);
	uint flags = material_words[m + 15u];
	OscSurface s;
	s.emission = vec3(uintBitsToFloat(material_words[m + 8u]), uintBitsToFloat(material_words[m + 9u]), uintBitsToFloat(material_words[m + 10u])) * (uintBitsToFloat(material_words[m + 11u]) * params.emissive_exposure);

	uint albedo_texture = material_words[m];
	uint orm_texture = material_words[m + 2u];
	uint emission_texture = (flags & 2u) != 0u ? material_words[m + 3u] : 0u;
	vec2 uv[3];
	if ((albedo_texture | orm_texture | emission_texture) != 0u && osc_triangle_uvs(p_hit.geometry, osc_triangle_indices(p_hit.geometry, p_hit.primitive), uv)) {
		vec3 b = vec3(1.0 - p_hit.barycentrics.x - p_hit.barycentrics.y, p_hit.barycentrics);
		vec2 hit_uv = osc_material_uv(m, b.x * uv[0] + b.y * uv[1] + b.z * uv[2]);
		// Texels per world unit from the triangle's UV and world areas.
		vec2 e1 = osc_material_uv(m, uv[1]) - osc_material_uv(m, uv[0]);
		vec2 e2 = osc_material_uv(m, uv[2]) - osc_material_uv(m, uv[0]);
		float uv_area = 0.5 * abs(e1.x * e2.y - e1.y * e2.x);
		float uv_per_world = sqrt(uv_area / max(p_hit.area, 1e-12));
		if (albedo_texture != 0u) {
			vec2 size = vec2(textureSize(sampler2D(material_textures[nonuniformEXT(albedo_texture)], material_sampler), 0));
			color *= osc_material_texture(albedo_texture, hit_uv, log2(max(p_footprint * uv_per_world * max(size.x, size.y), 1.0))).rgb;
		}
		if (orm_texture != 0u) {
			vec2 size = vec2(textureSize(sampler2D(material_textures[nonuniformEXT(orm_texture)], material_sampler), 0));
			metallic *= osc_material_texture(orm_texture, hit_uv, log2(max(p_footprint * uv_per_world * max(size.x, size.y), 1.0))).b;
		}
		if (emission_texture != 0u) {
			vec2 size = vec2(textureSize(sampler2D(material_textures[nonuniformEXT(emission_texture)], material_sampler), 0));
			s.emission *= osc_material_texture(emission_texture, hit_uv, log2(max(p_footprint * uv_per_world * max(size.x, size.y), 1.0))).rgb;
		}
	}
	s.albedo = color * (1.0 - clamp(metallic, 0.0, 1.0));
	if ((uint(params.options.z) & 2u) == 0u) {
		s.emission = vec3(0.0); // emissive_lighting off.
	}
	return s;
}

struct OscLocation {
	uint slot;
	uint island; // Local to the surface.
	uint mip;
	vec2 coord; // In entries at that mip.
	uvec2 size; // Island size in entries at that mip.
};

// Foliage policy: with it on, alpha-tested surfaces (leaves, grass cards;
// not refractive glass) own no on-surface entries and take the world grid.
bool osc_foliage(uint p_geometry) {
	return params.grid.z != 0u && (osc_geometry_word(p_geometry, 17u) & 128u) != 0u && (material_words[p_geometry * 24u + 15u] & 16u) == 0u;
}

// Where a hit lies in cache space at a given entry size; false when the
// surface has no islands (yet) or the triangle was rejected.
bool osc_hit_location(OscHit p_hit, float p_target_size, out OscLocation r_location) {
	if (p_hit.geometry >= params.geometry_count) {
		return false;
	}
	uvec4 map = geometry_map[p_hit.geometry];
	if (map.x == OSC_INVALID || osc_foliage(p_hit.geometry)) {
		return false;
	}
	SurfaceRecord surface = surfaces[map.x];
	if (p_hit.primitive >= surface.triangle_count) {
		return false;
	}
	TriangleRecord triangle = triangles[surface.first_triangle + p_hit.primitive];
	if (triangle.island == OSC_INVALID) {
		return false;
	}
	vec2 b = p_hit.barycentrics;
	vec2 coord = triangle.corner0 * (1.0 - b.x - b.y) + triangle.corner1 * b.x + triangle.corner2 * b.y;
	uvec4 island = islands[surface.first_island + triangle.island];
	float texel_world = uintBitsToFloat(surface.texel_size_bits) * uintBitsToFloat(map.z);
	uint mip = uint(clamp(floor(log2(max(p_target_size / max(texel_world, 1e-6), 1.0))), float(island.z), float(OSC_MAX_MIP)));
	float scale = exp2(float(mip));
	r_location.slot = map.y;
	r_location.island = triangle.island;
	r_location.mip = mip;
	r_location.coord = coord / scale;
	r_location.size = max(uvec2(ceil(vec2(island.xy) / scale)), uvec2(1u));
	return true;
}

uvec2 osc_entry_key(OscLocation p_location, bool p_back, bool p_secondary, uvec2 p_entry, out uint r_entry_in_block) {
	r_entry_in_block = (p_entry.y & 1u) * 2u + (p_entry.x & 1u);
	return osc_make_key(p_location.slot, p_back, p_secondary, p_location.mip, p_location.island, p_entry >> 1u);
}

// The cache key of a hit at a given entry size, or false when the surface
// has no islands (yet) or the triangle was rejected.
bool osc_hit_key(OscHit p_hit, bool p_secondary, float p_target_size, out uvec2 r_key, out uint r_entry_in_block) {
	if (p_hit.geometry >= params.geometry_count) {
		return false;
	}
	uvec4 map = geometry_map[p_hit.geometry];
	if (map.x == OSC_INVALID || osc_foliage(p_hit.geometry)) {
		return false;
	}
	SurfaceRecord surface = surfaces[map.x];
	if (p_hit.primitive >= surface.triangle_count) {
		return false;
	}
	TriangleRecord triangle = triangles[surface.first_triangle + p_hit.primitive];
	if (triangle.island == OSC_INVALID) {
		return false;
	}
	vec2 b = p_hit.barycentrics;
	vec2 coord = triangle.corner0 * (1.0 - b.x - b.y) + triangle.corner1 * b.x + triangle.corner2 * b.y;
	uvec4 island = islands[surface.first_island + triangle.island];
	float texel_world = uintBitsToFloat(surface.texel_size_bits) * uintBitsToFloat(map.z);
	uint mip = uint(clamp(floor(log2(max(p_target_size / max(texel_world, 1e-6), 1.0))), float(island.z), float(OSC_MAX_MIP)));
	uvec2 entry = uvec2(max(floor(coord / exp2(float(mip))), vec2(0.0)));
	r_entry_in_block = (entry.y & 1u) * 2u + (entry.x & 1u);
	r_key = osc_make_key(map.y, p_hit.back, p_secondary, mip, triangle.island, entry >> 1u);
	return true;
}

#if defined(MODE_SECONDARY) || defined(MODE_PRIMARY) || defined(MODE_REFLECT) || defined(MODE_GRID)
vec3 osc_sky(vec3 p_direction) {
	if (params.miss_color.w > 0.5) {
		vec2 uv = osc_vec3_to_oct(p_direction) * params.sky.y + params.sky.x;
		return textureLod(sampler2D(sky_radiance, linear_sampler), uv, params.sky.w).rgb * params.sky.z;
	}
	return params.miss_color.rgb;
}
#endif
#endif

vec3 osc_unpack_radiance(uvec2 p_packed, out float r_distance) {
	vec2 rg = unpackHalf2x16(p_packed.x);
	vec2 ba = unpackHalf2x16(p_packed.y);
	r_distance = ba.y;
	return vec3(rg, ba.x);
}

uvec2 osc_pack_radiance(vec3 p_radiance, float p_distance) {
	return uvec2(packHalf2x16(p_radiance.rg), packHalf2x16(vec2(p_radiance.b, p_distance)));
}

// --- Modes ----------------------------------------------------------------

#if defined(MODE_EVICT)
void main() {
	uint block = gl_GlobalInvocationID.x;
	if (block >= params.block_capacity) {
		return;
	}
	uvec4 meta = block_meta[block];
	if ((meta.w & OSC_BLOCK_LIVE) == 0u) {
		return;
	}
	if (params.frame - meta.z > params.lifetime) {
		block_meta[block] = uvec4(0u);
		uint slot = atomicAdd(counters[0], 1u);
		free_list[slot] = block;
		return;
	}
	atomicAdd(counters[3], 1u);
	osc_table_insert_block(block, meta.xy);

	// A moved instance keeps its entries (they live on its islands, in mesh
	// space), but their light is stale: shorten the history to one sample,
	// and drop a secondary entry's world sample point so the next ray hit
	// gives a new one (-1: moved; 0: never had one). Visible primary
	// entries get a new sample point from the visibility pass each frame.
	uint slot = meta.y >> 13u;
	bool moved = (moved_slots[slot >> 5u] & (1u << (slot & 31u))) != 0u;
	bool secondary_block = (meta.w & OSC_BLOCK_SECONDARY) != 0u;
	if (moved) {
		for (uint e = 0u; e < 4u; e++) {
			uint entry = block * 4u + e;
			float count = entry_surface[entry * 2u + 1u].w;
			// 3 samples at invalidation_sensitivity 1, fewer above, none cut at 0.
			entry_surface[entry * 2u + 1u].w = params.options.y > 0.0 ? min(count, max(1.0, 3.0 / params.options.y)) : count;
			if (secondary_block) {
				entry_surface[entry * 2u].w = count > 0.0 ? -1.0 : 0.0;
			}
		}
	}

	// Update new and moved blocks now, the rest one frame in four
	// (rotating), and only blocks used in the last frame (visible, or hit
	// by rays).
	bool fresh = (meta.w & OSC_BLOCK_NEW) != 0u;
	// Young blocks (fewer than 4 samples: just seen, or reset by a change)
	// update every frame until they settle, so a surface the camera
	// uncovers converges within a few frames (as ReBLUR accelerates pixels
	// with short history); settled blocks one frame in four.
	// (Count 0 means no sample point yet: nothing to update, no hurry.)
	float first_count = entry_surface[block * 8u + 1u].w;
	bool young = first_count > 0.0 && first_count < 4.0;
	bool scheduled = fresh || moved || young || ((block + params.frame) & 3u) == 0u;
	if (!scheduled || params.frame - meta.z > 1u) {
		return;
	}
	bool secondary = (meta.w & OSC_BLOCK_SECONDARY) != 0u;
	uint args_index = secondary ? 3u : 0u;
	uint limit = osc_update_limit(secondary);
	if (!fresh && !moved && !young && atomicAdd(dispatch_args[args_index], 0u) + 4u > (limit / 4u) * 3u) {
		// The rotating refresh takes at most three quarters of the budget:
		// when the camera moves fast, newly seen and moved blocks always
		// get updated this frame.
		return;
	}
	uint first = atomicAdd(dispatch_args[args_index], 4u);
	if (first + 4u > limit) {
		return; // Over budget; MODE_CLAMP trims the count, NEW stays for next frame.
	}
	uint list_base = secondary ? params.max_primary_updates : 0u;
	for (uint e = 0u; e < 4u; e++) {
		update_list[list_base + first + e] = block * 4u + e;
	}
	if (fresh) {
		block_meta[block].w = meta.w & ~OSC_BLOCK_NEW;
	}
}
#endif

#if defined(MODE_CLAMP)
void main() {
	dispatch_args[0] = min(dispatch_args[0], osc_update_limit(false));
	dispatch_args[3] = min(dispatch_args[3], osc_update_limit(true));
	dispatch_args[1] = 1u;
	dispatch_args[2] = 1u;
	dispatch_args[4] = 1u;
	dispatch_args[5] = 1u;
}
#endif

// --- World-space fallback (DESIGN_DECISIONS.md D5) ------------------------
//
// A hash grid of irradiance. A cell is a position quantized at a fixed
// world-space size, plus the dominant axis of the
// normal (6 faces), so the two sides of a wall never share a cell.
// Secondary entries feed the cell they lie in after each update; cells on
// surfaces without entries (no islands: MultiMesh, procedural geometry; or
// beyond the GI distance) are updated by MODE_GRID. The grid is read only
// where no entry answers, with a distance fade for visible surface entries.
// Irradiance, not outgoing light: a reader applies its own albedo and emission.
#if defined(MODE_VISIBILITY) || defined(MODE_SECONDARY) || defined(MODE_PRIMARY) || defined(MODE_REFLECT) || defined(MODE_GRID) || defined(MODE_RESOLVE)
layout(set = 0, binding = 32, std430) restrict coherent buffer GridKeys {
	uint grid_keys[]; // 0 empty, else the cell's check value.
};
// Per cell OSC_GRID_STRIDE vec4: [0] total irradiance rgb, sample count; [1] sample point xyz,
// last used frame (bits); [2] normal xyz, last frame a secondary entry fed
// it (bits, 0 never); [3] indirect-only irradiance rgb, sample count.
layout(set = 0, binding = 33, std430) restrict coherent buffer GridData {
	vec4 grid_data[];
};
#endif

float osc_surface_coverage(float p_distance) {
	float radius = max(params.camera_position.w, 1e-4);
	return 1.0 - smoothstep(radius * 0.75, radius, p_distance);
}

float osc_allocation_distance() {
	return params.camera_position.w * 1.20;
}

#if defined(MODE_VISIBILITY) || defined(MODE_SECONDARY) || defined(MODE_PRIMARY) || defined(MODE_REFLECT) || defined(MODE_GRID)
// Persistent world-space grid.
// Camera movement must not change the cache identity.
float osc_grid_cell_size() {
	return max(params.secondary_size * 2.0, 1e-4);
}

uvec2 osc_grid_key(vec3 p_position, vec3 p_normal) {
	const uint level = 1u;
	ivec3 c = ivec3(floor(p_position / osc_grid_cell_size()));
	vec3 an = abs(p_normal);
	uint axis = (an.x >= an.y && an.x >= an.z) ? 0u : (an.y >= an.z ? 1u : 2u);
	uint face = axis * 2u + (p_normal[axis] < 0.0 ? 1u : 0u);
	uint h = osc_hash(uint(c.x) ^ osc_hash(uint(c.y) ^ osc_hash(uint(c.z) ^ osc_hash((level << 3u) | face))));
	return uvec2(h, osc_hash(h ^ 0x9E3779B9u) | 1u);
}

// The cell of a key, or OSC_INVALID. With p_allocate, claims an empty cell
// or one unused for the lifetime (reused in place, so probe chains stay
// whole) with the given surface point. Marks the cell used this frame.
uint osc_grid_find(uvec2 p_key, bool p_allocate, vec3 p_position, vec3 p_normal) {
	if (params.grid.w == 0u) {
		return OSC_INVALID;
	}
	for (uint probe = 0u; probe < OSC_GRID_PROBES; probe++) {
		uint cell = (p_key.x + probe) & params.grid.x;
		uint base = cell * OSC_GRID_STRIDE;
		uint k = grid_keys[cell];
		if (k == p_key.y) {
			grid_data[base + 1u].w = uintBitsToFloat(params.frame);
			return cell;
		}
		if (k == 0u && !p_allocate) {
			return OSC_INVALID;
		}
		if (!p_allocate || (k != 0u && params.frame - floatBitsToUint(grid_data[base + 1u].w) <= params.lifetime)) {
			continue;
		}
		uint previous = atomicCompSwap(grid_keys[cell], k, p_key.y);
		if (previous == k) {
			grid_data[base] = vec4(0.0);
			grid_data[base + 1u] = vec4(p_position, uintBitsToFloat(params.frame));
			grid_data[base + 2u] = vec4(p_normal, uintBitsToFloat(0u));
			grid_data[base + 3u] = vec4(0.0);
			return cell;
		}
		if (previous == p_key.y) {
			return cell;
		}
	}

	atomicAdd(counters[7], 1u);
	return OSC_INVALID;
}

#if defined(MODE_SECONDARY) || defined(MODE_GRID)
// Ray bounces need total incident light; the raster resolve must not add direct
// light a second time. Both writers advance these two histories together.
bool osc_grid_store_irradiance(uint p_cell, vec3 p_direct, vec3 p_indirect) {
	uint base = p_cell * OSC_GRID_STRIDE;
	vec4 total = grid_data[base];
	vec4 indirect = grid_data[base + 3u];
	vec3 total_blended = total.w > 0.0 ? mix(total.rgb, p_direct + p_indirect, 1.0 / min(total.w + 1.0, OSC_GRID_HISTORY)) : p_direct + p_indirect;
	vec3 indirect_blended = indirect.w > 0.0 ? mix(indirect.rgb, p_indirect, 1.0 / min(indirect.w + 1.0, OSC_GRID_HISTORY)) : p_indirect;
	if (any(isnan(total_blended)) || any(isinf(total_blended)) || any(isnan(indirect_blended)) || any(isinf(indirect_blended))) {
		return false;
	}
	grid_data[base] = vec4(total_blended, total.w + 1.0);
	grid_data[base + 3u] = vec4(indirect_blended, indirect.w + 1.0);
	return true;
}
#endif
#endif

#if defined(MODE_VISIBILITY)
vec3 osc_debug_color(uint p_value) {
	uint h = osc_hash(p_value);
	return vec3(float(h & 255u), float((h >> 8u) & 255u), float((h >> 16u) & 255u)) / 255.0 * 0.8 + 0.2;
}

void main() {
	ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pixel, view.size))) {
		return;
	}
	ivec2 depth_size = textureSize(sampler2D(depth_buffer, nearest_sampler), 0);
	ivec2 depth_pixel = min(ivec2((vec2(pixel) + 0.5) * vec2(depth_size) / vec2(view.size)), depth_size - 1);
	float depth = texelFetch(sampler2D(depth_buffer, nearest_sampler), depth_pixel, 0).r;
	uvec4 entries = uvec4(0u);
	vec2 weights = vec2(0.0);
	uint world_cell = OSC_INVALID;
	float surface_coverage = 0.0;
	bool needs_world_grid = false;
	vec4 debug = vec4(0.0);

	// Reverse Z: the far plane (sky) is at depth 0.
	if (depth > 0.0) {
		vec4 view_pos = view.inv_projection * vec4((vec2(depth_pixel) + 0.5) / vec2(depth_size) * 2.0 - 1.0, depth, 1.0);
		view_pos.xyz /= view_pos.w;
		vec4 vp = vec4(view_pos.xyz, 1.0);
		vec3 world = vec3(dot(view.view_to_world[0], vp), dot(view.view_to_world[1], vp), dot(view.view_to_world[2], vp));
		vec3 camera = vec3(view.view_to_world[0].w, view.view_to_world[1].w, view.view_to_world[2].w);
		vec3 to_point = world - camera;
		float dist = length(to_point);
		vec3 dir = to_point / max(dist, 1e-6);
		// Depth precision falls with distance; the segment grows with it.
		float margin = 0.01 + dist * 0.01;
		OscHit hit = osc_trace(camera, dir, max(dist - margin, 0.0), dist + margin);
		if (!hit.valid) {
			debug = vec4(1.0, 0.0, 0.0, 1.0);
		} else {
			// Entry size: 2^bias pixels at this distance (paper: mip bias).
			float pixel_world = dist * params.pixel_angle;
			OscLocation location;
			bool has_islands = osc_hit_location(hit, pixel_world * exp2(params.primary_mip_bias), location);
			surface_coverage = has_islands ? osc_surface_coverage(dist) : 0.0;
			if (params.grid.w == 0u) {
				surface_coverage = 1.0; // Disabling fallback must not fade valid surface entries.
			}
			needs_world_grid = !has_islands || surface_coverage < 1.0;
			if (has_islands) {
				// The four entries around the pixel, clamped to the island
				// (entry centers at +0.5): bilinear weights for the resolve.
				vec2 f = location.coord - 0.5;
				vec2 base = floor(f);
				vec2 frac = f - base;
				bool allocate = dist < osc_allocation_distance();
				uvec2 nearest = uvec2(clamp(floor(location.coord), vec2(0.0), vec2(location.size) - 1.0));
				bool any_ready = false;
				for (uint k = 0u; k < 4u; k++) {
					uvec2 entry_coord = uvec2(clamp(base + vec2(k & 1u, k >> 1u), vec2(0.0), vec2(location.size) - 1.0));
					uint entry_in_block;
					uvec2 key = osc_entry_key(location, hit.back, false, entry_coord, entry_in_block);
					uint block = allocate ? osc_table_find_or_allocate(key, 0u) : osc_table_find(key);
					if (block == OSC_INVALID) {
						needs_world_grid = true;
						continue;
					}
					uint entry = block * 4u + entry_in_block;
					entries[k] = entry + 1u;
					any_ready = any_ready || entry_surface[entry * 2u + 1u].w > 0.0;
					if (entry_surface[entry * 2u + 1u].w <= 0.0) {
						needs_world_grid = true;
					}
					if (block_meta[block].z != params.frame) {
						block_meta[block].z = params.frame;
					}
					if (all(equal(entry_coord, nearest))) {
						// This frame's sample point: any pixel of the entry, so the
						// samples jitter over its visible surface (paper: jittered
						// sample positions), always on the rasterized surface.
						entry_surface[entry * 2u] = vec4(hit.position, 1.0);
						entry_surface[entry * 2u + 1u].xyz = hit.normal;
					}
				}
				weights = frac;
				needs_world_grid = needs_world_grid || !any_ready;
				if (params.debug_mode == 1u) {
					debug = vec4(osc_debug_color(location.island * 977u + location.slot), 1.0);
				} else if (params.debug_mode == 2u) {
					uint entry_in_block;
					uvec2 key = osc_entry_key(location, hit.back, false, nearest, entry_in_block);
					debug = vec4(osc_debug_color(key.x ^ (key.y * 31u) ^ entry_in_block * 7u) * (entries[0] == 0u ? 0.25 : 1.0), 1.0);
				}
			} else {
				debug = vec4(1.0, 0.0, 1.0, 1.0);
			}
			if (needs_world_grid && params.grid.w != 0u) {
				uint cell = osc_grid_find(
					osc_grid_key(hit.position, hit.normal),
					true,
					hit.position,
					hit.normal
				);

				if (cell != OSC_INVALID) {
					uint cell_base = cell * OSC_GRID_STRIDE;

					vec3 cell_position =
						grid_data[cell_base + 1u].xyz;

					vec3 cell_normal =
						grid_data[cell_base + 2u].xyz;

					float cell_size =
						osc_grid_cell_size();

					bool same_surface =
						dot(cell_normal, hit.normal) > 0.9 &&
						abs(dot(
							hit.position - cell_position,
							hit.normal
						)) < cell_size * 0.25;

					if (same_surface) {
						world_cell = cell;
					}
				}
			}
		}
	}
	// Debug view 3: no indirect light at all (full coverage, black), to
	// compare the renderer's direct light with a path traced direct image.
	if (params.debug_mode == 3u) {
		debug = vec4(0.0, 0.0, 0.0, 1.0);
	}
	imageStore(pixel_entry, pixel, entries);
	float encoded_cell = world_cell == OSC_INVALID
    ? 0.0
    : float(world_cell + 1u);

	imageStore(
		pixel_weight,
		pixel,
		vec4(
			weights,
			encoded_cell,
			surface_coverage
		)
	);
	if (params.debug_mode >= 1u && params.debug_mode <= 3u) {
		imageStore(ambient_image, pixel, debug);
		imageStore(reflection_image, pixel, params.debug_mode == 3u ? vec4(0.0, 0.0, 0.0, -1.0) : vec4(0.0));
	}
}
#endif

#if defined(MODE_SECONDARY) || defined(MODE_PRIMARY) || defined(MODE_REFLECT) || defined(MODE_GRID)


// Outgoing radiance at a hit from the grid cell's irradiance and the hit's
// own material; with p_allocate a missing cell is created there (the hit
// shows only its emission until the cell is updated).
vec3 osc_grid_radiance(OscHit p_hit, bool p_allocate, bool p_without_emission) {
	// The material over the cell's size (osc_grid_key()).
	float cell_size = osc_grid_cell_size();
	OscSurface surface = osc_hit_surface(p_hit, cell_size);
	vec3 emission = p_without_emission ? vec3(0.0) : surface.emission;
	uint cell = osc_grid_find(osc_grid_key(p_hit.position, p_hit.normal), p_allocate, p_hit.position, p_hit.normal);
	if (cell == OSC_INVALID) {
		return emission;
	}
	vec4 irradiance = grid_data[cell * OSC_GRID_STRIDE];
	if (irradiance.w <= 0.0) {
		return emission;
	}
	return emission + surface.albedo * irradiance.rgb / OSC_PI;
}

shared vec3 shared_light[64];
shared uint shared_changed; // Rays of this update that met a recently changed entry.
shared uint shared_generation; // The highest change generation those rays met.
#if defined(MODE_SECONDARY)
shared vec3 shared_emissive[64];
shared vec3 shared_lit[64];
shared float shared_anchor_lit[64];
#endif

// A secondary entry's anchor: the fixed point where its light-change test
// runs (its sample point moves over its area, D18).
void osc_set_anchor(uint p_entry, vec3 p_position) {
	entry_sh[p_entry * 9u + 4u].w = p_position.x;
	entry_sh[p_entry * 9u + 5u].w = p_position.y;
	entry_sh[p_entry * 9u + 6u].w = p_position.z;
}

// The entry the last osc_secondary_radiance() read, or OSC_INVALID when it
// answered from the world grid or the sky.
uint osc_last_entry = OSC_INVALID;
// Whether that entry's own light changed in the last 8 frames (its light
// part or its noise-aware test reset it; the frame is in the w of its
// emission). Updates whose rays meet enough such entries reset their own
// history: a change reaches the entries lit by it in a few frames, from a
// signal that is not their own noisy samples.
bool osc_hit_changed = false;
uint osc_hit_generation = 0u; // 2: its own light changed; 1: lit by such an entry.
const uint OSC_CHANGE_FRAMES = 8u;

// The change mark in the w of an entry's emission: the frame (high bits)
// and the generation (2 bits). Two generations reach light that bounced
// twice; the count runs down, so changes never circle forever.
float osc_change_mark(uint p_generation) {
	return uintBitsToFloat((params.frame << 2u) | p_generation);
}

// Outgoing radiance of the secondary entry a ray hit, toward the ray's
// origin. Requests the entry when it does not exist yet (it is updated
// from the next frame on); until then the ray returns black.
vec3 osc_secondary_radiance(OscHit p_hit, vec3 p_direction) {
	osc_last_entry = OSC_INVALID;
	osc_hit_changed = false;
	osc_hit_generation = 0u;
	uvec2 key;
	uint entry_in_block;
	// Secondary entries cover at least OSC_SECONDARY_MIN_PIXELS pixels
	// at their distance from the camera (paper: secondary resolution falls
	// with distance), so far geometry takes few blocks.
	float far_size = distance(p_hit.position, params.camera_position.xyz) * params.pixel_angle * OSC_SECONDARY_MIN_PIXELS;
#if defined(MODE_SECONDARY) || defined(MODE_GRID)
	// Secondary entries and grid cells sample emissive meshes directly
	// (next-event estimation); a bounce ray that hits one must not add its
	// emission again, only the light it reflects.
	bool without_emission = params.emissive_count > 0u && (osc_geometry_word(p_hit.geometry, 17u) & 8u) != 0u;
#else
	bool without_emission = false;
#endif
	if (params.debug_mode == 5u) {
		// Software tracing proxy (Phase 10): a distance-field hit has no
		// triangle, so it cannot find its on-surface entry; only the grid.
		return osc_grid_radiance(p_hit, true, without_emission);
	}
	if (!osc_hit_key(p_hit, true, max(params.secondary_size, far_size), key, entry_in_block)) {
		return osc_grid_radiance(p_hit, true, without_emission); // No islands: the world grid.
	}
	bool near = distance(p_hit.position, params.camera_position.xyz) < osc_allocation_distance();
	uint block = near ? osc_table_find_or_allocate(key, OSC_BLOCK_SECONDARY) : osc_table_find(key);
	if (block == OSC_INVALID) {
		return osc_grid_radiance(p_hit, true, without_emission); // Beyond the GI distance, or the pool is full.
	}
	uint entry = block * 4u + entry_in_block;
	if (block_meta[block].z != params.frame) {
		block_meta[block].z = params.frame;
	}
	vec4 normal_count = entry_surface[entry * 2u + 1u];
	float point_state = entry_surface[entry * 2u].w;
	if (point_state < 0.0) {
		// Its instance moved: this hit is its new surface point; the
		// history and the material stay.
		entry_surface[entry * 2u] = vec4(p_hit.position, 1.0);
		entry_surface[entry * 2u + 1u].xyz = p_hit.normal;
		osc_set_anchor(entry, p_hit.position);
	} else if (normal_count.w <= 0.0) {
		// Not updated yet: give it this hit as its surface point.
		if (point_state == 0.0) {
			entry_surface[entry * 2u] = vec4(p_hit.position, 1.0);
			entry_surface[entry * 2u + 1u] = vec4(p_hit.normal, 0.0);
			osc_set_anchor(entry, p_hit.position);
			// The material's mean over the entry (the texture mip that
			// covers its size).
			OscSurface surface = osc_hit_surface(p_hit, max(params.secondary_size, far_size));
			entry_material[entry * 2u] = vec4(surface.albedo, 0.0);
			entry_material[entry * 2u + 1u] = vec4(surface.emission, 0.0);
		}
		// Until its first update, the grid cell around it (fed by its
		// neighbors) stands in.
		return osc_grid_radiance(p_hit, false, without_emission);
	} else if ((osc_hash(floatBitsToUint(p_hit.position.x) ^ (floatBitsToUint(p_hit.position.z) * 31u) ^ params.frame) & 3u) == 0u) {
		// Jittered sample point (paper): one hit in four moves it to its own
		// position on the entry, so the entry's light is averaged over its
		// area. A fixed point lit or unlit decided a whole entry (0.3 m or
		// more) under dappled light: the bounce energy of a room depended on
		// where the first rays landed, up to 30% between runs.
		entry_surface[entry * 2u].xyz = p_hit.position;
	}
	vec3 local = osc_to_local(-p_direction, normal_count.xyz);
	uint texel = osc_texel_from_direction(local);
	float d;
	vec3 radiance = osc_unpack_radiance(entry_radiance[entry * 64u + texel], d);
	if (without_emission) {
		radiance = max(radiance - entry_material[entry * 2u + 1u].rgb, vec3(0.0));
	}
	osc_last_entry = entry;
	uint mark = floatBitsToUint(entry_material[entry * 2u + 1u].w);
	osc_hit_changed = (mark & 3u) != 0u && ((params.frame << 2u) - (mark & ~3u)) < (OSC_CHANGE_FRAMES << 2u);
	osc_hit_generation = osc_hit_changed ? (mark & 3u) : 0u;
	return radiance;
}
#endif

#if defined(MODE_SECONDARY) || defined(MODE_GRID)
float osc_light_word(uint p_light, uint p_word) {
	return light_words[p_light * 20u + p_word];
}

// Irradiance from one light at a surface point, unshadowed (p_shadow
// false, the importance weight) or with a ray traced shadow.
vec3 osc_light_irradiance(uint p_light, vec3 p_position, vec3 p_normal, bool p_shadow) {
	uint type = floatBitsToUint(osc_light_word(p_light, 3u));
	vec3 position = vec3(osc_light_word(p_light, 0u), osc_light_word(p_light, 1u), osc_light_word(p_light, 2u));
	vec3 emission = vec3(osc_light_word(p_light, 4u), osc_light_word(p_light, 5u), osc_light_word(p_light, 6u)) * osc_light_word(p_light, 12u);
	vec3 to_light;
	float dist;
	float attenuation = 1.0;
	if (type == 1u) { // Directional: position is the direction the light travels.
		to_light = -normalize(position);
		dist = 1e5;
	} else {
		vec3 delta = position - p_position;
		dist = length(delta);
		to_light = delta / max(dist, 1e-6);
		float inv_range = osc_light_word(p_light, 9u);
		attenuation = min(pow(max(dist, 1e-4), -osc_light_word(p_light, 8u)), 1.0);
		if (inv_range >= 0.0) {
			float nd = dist * inv_range;
			nd = max(1.0 - nd * nd * nd * nd, 0.0);
			attenuation *= nd * nd;
		}
		if (type == 3u) { // Spot.
			vec3 spot_direction = vec3(osc_light_word(p_light, 16u), osc_light_word(p_light, 17u), osc_light_word(p_light, 18u));
			float cos_spot = osc_light_word(p_light, 14u);
			float scos = dot(-to_light, spot_direction);
			if (scos <= cos_spot) {
				return vec3(0.0);
			}
			float rim = max(1e-4, (1.0 - scos) / (1.0 - cos_spot));
			attenuation *= 1.0 - pow(rim, osc_light_word(p_light, 13u));
		}
	}
	float cosine = dot(p_normal, to_light);
	if (cosine <= 0.0 || attenuation <= 0.0) {
		return vec3(0.0);
	}
	if (p_shadow) {
		rayQueryEXT query;
		rayQueryInitializeEXT(query, tlas, gl_RayFlagsTerminateOnFirstHitEXT | OSC_RAY_FLAGS, 0xFF, osc_offset_origin(p_position, p_normal), 0.0, to_light, max(dist - 0.01, 0.0));
		osc_proceed(query, osc_ray_hash(p_position, to_light));
		if (rayQueryGetIntersectionTypeEXT(query, true) != gl_RayQueryCommittedIntersectionNoneEXT) {
			return vec3(0.0);
		}
	}
	return emission * attenuation * cosine;
}

// One estimate of the direct irradiance from all lights, picking one light
// with probability proportional to its unshadowed irradiance. The lights
// are at most RT_LIGHTS_MAX, so the exact weights of all of them are cheap:
// only the visibility is sampled (DESIGN_DECISIONS.md D11).
vec3 osc_sample_light(vec3 p_position, vec3 p_normal, inout uint r_seed) {
	float total = 0.0;
	for (uint i = 0u; i < params.light_count; i++) {
		vec3 e = osc_light_irradiance(i, p_position, p_normal, false);
		total += dot(e, vec3(0.2126, 0.7152, 0.0722));
	}
	if (total <= 0.0) {
		return vec3(0.0);
	}
	float target = osc_random(r_seed) * total;
	for (uint i = 0u; i < params.light_count; i++) {
		vec3 e = osc_light_irradiance(i, p_position, p_normal, false);
		float w = dot(e, vec3(0.2126, 0.7152, 0.0722));
		if (w <= 0.0) {
			continue;
		}
		if (target <= w || i + 1u == params.light_count) {
			// f / p with p = w / total.
			return osc_light_irradiance(i, p_position, p_normal, true) * (total / w);
		}
		target -= w;
	}
	return vec3(0.0);
}

float osc_emissive_word(uint p_mesh, uint p_word) {
	return emissive_words[p_mesh * 24u + p_word];
}

// Selection weight of an emissive mesh (as the path tracer's
// lights_mesh_selection_weight()): power over squared distance, with the
// solid angle bound of its sphere and no weight when it is behind.
float osc_emissive_weight(uint p_mesh, vec3 p_position, vec3 p_normal) {
	vec3 center = vec3(osc_emissive_word(p_mesh, 12u), osc_emissive_word(p_mesh, 13u), osc_emissive_word(p_mesh, 14u));
	vec3 half_extents = vec3(osc_emissive_word(p_mesh, 20u), osc_emissive_word(p_mesh, 21u), osc_emissive_word(p_mesh, 22u));
	float radius = osc_emissive_word(p_mesh, 15u);
	vec3 to_center = center - p_position;
	if (dot(p_normal, to_center) + dot(abs(p_normal), half_extents) <= 0.0) {
		return 0.0;
	}
	float dist_sq = dot(to_center, to_center);
	float radius_sq = radius * radius;
	float cos_w = 1.0;
	if (dist_sq > radius_sq) {
		float inv_dist = inversesqrt(dist_sq);
		cos_w = max(dot(p_normal, to_center * inv_dist) + clamp(radius * inv_dist, 0.0, 1.0), 0.0);
	}
	return osc_emissive_word(p_mesh, 18u) * cos_w / max(dist_sq, max(radius_sq, 1e-4));
}

// One estimate of the irradiance from emissive meshes: a mesh picked by
// weight, a triangle uniformly, a point uniformly (from p_u, a
// low-discrepancy pair: the points of an update spread over the
// triangle), a shadow ray.
vec3 osc_sample_emissive(vec3 p_position, vec3 p_normal, inout uint r_seed, vec2 p_u) {
	float total = 0.0;
	uint chosen = OSC_INVALID;
	float chosen_weight = 0.0;
	for (uint i = 0u; i < params.emissive_count; i++) {
		float w = osc_emissive_weight(i, p_position, p_normal);
		if (w <= 0.0) {
			continue;
		}
		total += w;
		if (osc_random(r_seed) * total < w) {
			chosen = i;
			chosen_weight = w;
		}
	}
	if (chosen == OSC_INVALID) {
		return vec3(0.0);
	}
	uint geometry = floatBitsToUint(osc_emissive_word(chosen, 16u));
	uint primitive_count = floatBitsToUint(osc_emissive_word(chosen, 17u));
	if (primitive_count == 0u) {
		return vec3(0.0);
	}
	uint triangle = min(uint(osc_random(r_seed) * float(primitive_count)), primitive_count - 1u);
	vec3 p0;
	vec3 p1;
	vec3 p2;
	osc_fetch_triangle(geometry, triangle, p0, p1, p2);
	vec4 rows[3];
	for (uint r = 0u; r < 3u; r++) {
		rows[r] = vec4(osc_emissive_word(chosen, r * 4u), osc_emissive_word(chosen, r * 4u + 1u), osc_emissive_word(chosen, r * 4u + 2u), osc_emissive_word(chosen, r * 4u + 3u));
	}
	p0 = vec3(dot(rows[0], vec4(p0, 1.0)), dot(rows[1], vec4(p0, 1.0)), dot(rows[2], vec4(p0, 1.0)));
	p1 = vec3(dot(rows[0], vec4(p1, 1.0)), dot(rows[1], vec4(p1, 1.0)), dot(rows[2], vec4(p1, 1.0)));
	p2 = vec3(dot(rows[0], vec4(p2, 1.0)), dot(rows[1], vec4(p2, 1.0)), dot(rows[2], vec4(p2, 1.0)));
	vec3 cross_e = cross(p1 - p0, p2 - p0);
	float twice_area = length(cross_e);
	if (twice_area < 1e-12) {
		return vec3(0.0);
	}
	float su = sqrt(p_u.x);
	float v = p_u.y;
	vec3 point = p0 * (1.0 - su) + p1 * (su * (1.0 - v)) + p2 * (su * v);
	vec3 to_light = point - p_position;
	float dist_sq = dot(to_light, to_light);
	if (dist_sq < 1e-8) {
		return vec3(0.0);
	}
	float dist = sqrt(dist_sq);
	vec3 l = to_light / dist;
	float cos_surface = dot(p_normal, l);
	float cos_light = abs(dot(cross_e / twice_area, l)); // Two-sided, as ray hits see emission.
	if (cos_surface <= 0.0 || cos_light < 1e-4) {
		return vec3(0.0);
	}
	uint m = geometry * 24u;
	vec3 emitted = vec3(uintBitsToFloat(material_words[m + 8u]), uintBitsToFloat(material_words[m + 9u]), uintBitsToFloat(material_words[m + 10u])) * uintBitsToFloat(material_words[m + 11u]) * params.emissive_exposure;
	if (max(emitted.r, max(emitted.g, emitted.b)) <= 0.0) {
		return vec3(0.0);
	}
	rayQueryEXT query;
	rayQueryInitializeEXT(query, tlas, gl_RayFlagsTerminateOnFirstHitEXT | OSC_RAY_FLAGS, 0xFF, osc_offset_origin(p_position, p_normal), 0.0, l, dist * 0.999);
	osc_proceed(query, osc_ray_hash(p_position, l));
	if (rayQueryGetIntersectionTypeEXT(query, true) != gl_RayQueryCommittedIntersectionNoneEXT) {
		return vec3(0.0);
	}
	// pdf (area) = p(mesh) / (triangles * triangle area); E = L cos_s cos_l / d^2 / pdf.
	float area = 0.5 * twice_area;
	float pdf_mesh = chosen_weight / total;
	return emitted * cos_surface * cos_light / dist_sq * (float(primitive_count) * area / pdf_mesh);
}
#endif

#if defined(MODE_SECONDARY)
void main() {
	uint list_slot = gl_WorkGroupID.x;
	uint entry = update_list[params.max_primary_updates + list_slot];
	uint texel = gl_LocalInvocationID.x;
	vec4 position = entry_surface[entry * 2u];
	vec4 normal_count = entry_surface[entry * 2u + 1u];
	bool valid = position.w > 0.0;
	vec3 normal = normal_count.xyz;

	// Threads 0-31: cosine-weighted bounce rays (up to secondary_rays).
	// Threads 32-47: emissive mesh samples. Threads 48-51: lights (each
	// light exactly when there are at most 4, else 4 importance samples).
	const uint BOUNCE_THREADS = 32u;
	const uint EMISSIVE_FIRST = 32u;
	const uint EMISSIVE_SAMPLES = 16u;
	const uint LIGHT_FIRST = 48u;
	const uint LIGHT_SAMPLES = 4u;
	const uint ANCHOR_FIRST = 52u; // Threads 52-55: the lights at the anchor point.
	float anchor_lit = 0.0;
	uint seed = osc_hash(entry * 64u + texel) ^ osc_hash(params.frame);
	// The entry's own update count drives its low-discrepancy sequences:
	// consecutive updates take consecutive points. (The frame number did
	// not: entries update one frame in four, and R2 taken every 4th or
	// 128th point creeps slowly, so the ray pattern drifted for seconds.)
	uint sequence = uint(entry_sh[entry * 9u + 3u].w);
	vec3 bounce = vec3(0.0);
	vec3 emissive = vec3(0.0);
	vec3 lit = vec3(0.0);
	if (texel == 0u) {
		shared_changed = 0u;
		shared_generation = 0u;
	}
	barrier();
	if (valid) {
		if (texel < min(params.secondary_rays, BOUNCE_THREADS)) {
			// R2 points: this update's rays cover the hemisphere evenly,
			// and the sequence continues over frames, so the temporal blend
			// adds new directions instead of white noise.
			uint rays = min(params.secondary_rays, BOUNCE_THREADS);
			vec2 u = osc_r2(sequence * rays + texel, uvec2(osc_hash(entry * 2u + 1u), osc_hash(entry * 2u + 2u)));
			vec3 direction = osc_to_world(osc_cosine_direction(u), normal);
			OscHit hit = osc_trace(osc_offset_origin(position.xyz, normal), direction, 0.0, 1e4);
			bounce = hit.valid ? osc_secondary_radiance(hit, direction) : osc_sky(direction);
			if (hit.valid && osc_hit_changed) {
				atomicAdd(shared_changed, 1u);
				atomicMax(shared_generation, osc_hit_generation);
			}
		} else if (texel >= EMISSIVE_FIRST && texel < EMISSIVE_FIRST + EMISSIVE_SAMPLES && params.emissive_count > 0u) {
			emissive = osc_sample_emissive(position.xyz, normal, seed, osc_r2(sequence * EMISSIVE_SAMPLES + (texel - EMISSIVE_FIRST), uvec2(osc_hash(entry * 2u + 3u), osc_hash(entry * 2u + 4u))));
		} else if (texel >= LIGHT_FIRST && texel < LIGHT_FIRST + LIGHT_SAMPLES) {
			if (params.light_count <= LIGHT_SAMPLES) {
				if (texel - LIGHT_FIRST < params.light_count) {
					lit = osc_light_irradiance(texel - LIGHT_FIRST, position.xyz, normal, true);
				}
			} else {
				lit = osc_sample_light(position.xyz, normal, seed) / float(LIGHT_SAMPLES);
			}
		} else if (texel >= ANCHOR_FIRST) {
			// The light-change test's input: every light's unshadowed
			// irradiance at the fixed anchor point. Exact for any number of
			// lights (no shadow rays, no sampling) and not moved by the
			// jittered sample point: it changes when a light's energy, color,
			// position or direction does. (Shadow changes by moving objects
			// are the moved-instance cut's and the noisy tests' part.)
			vec3 anchor = vec3(entry_sh[entry * 9u + 4u].w, entry_sh[entry * 9u + 5u].w, entry_sh[entry * 9u + 6u].w);
			if (dot(anchor, anchor) == 0.0) {
				anchor = position.xyz;
			}
			// Spread over the 12 otherwise idle threads 52 to 63 (one thread
			// looping over every light kept the whole group waiting).
			for (uint i = texel - ANCHOR_FIRST; i < params.light_count; i += 64u - ANCHOR_FIRST) {
				anchor_lit += dot(osc_light_irradiance(i, anchor, normal, false), vec3(0.2126, 0.7152, 0.0722));
			}
		}
	}
	shared_anchor_lit[texel] = anchor_lit;
	shared_light[texel] = bounce;
	shared_emissive[texel] = emissive;
	shared_lit[texel] = lit;
	barrier();
	for (uint stride = 32u; stride > 0u; stride >>= 1u) {
		if (texel < stride) {
			shared_light[texel] += shared_light[texel + stride];
			shared_emissive[texel] += shared_emissive[texel + stride];
			shared_lit[texel] += shared_lit[texel + stride];
		}
		barrier();
	}
	if (!valid) {
		return;
	}
	// Lambertian: cos / pdf = pi for cosine sampling, so each bounce ray adds
	// albedo * L / N; direct and emissive light are irradiance: albedo / pi * E.
	vec3 albedo = entry_material[entry * 2u].rgb;
	vec3 emission = entry_material[entry * 2u + 1u].rgb;
	vec3 indirect = shared_light[0] / float(max(min(params.secondary_rays, BOUNCE_THREADS), 1u));
	if (params.debug_mode == 4u) {
		indirect = vec3(0.0); // Debug: a single bounce, to compare with a 2-bounce path traced image.
	}
	vec3 direct = shared_lit[0] + shared_emissive[0] / float(EMISSIVE_SAMPLES);
	vec3 outgoing = emission + albedo * (direct / OSC_PI + indirect);

	// Temporal blend toward the new estimate (paper section 3.3), with change
	// detection: the light part (shadow rays to the scene's lights, without
	// sampling noise when there are few lights) is compared with last
	// update's; a clear change shortens the history, so a light switched or
	// moved shows within a few updates instead of a whole history.
	float count = normal_count.w;
	// The test's light part: unshadowed, at the anchor (exact, D18).
	float lit_now = 0.0;
	for (uint k = ANCHOR_FIRST; k < 64u; k++) {
		lit_now += shared_anchor_lit[k];
	}
	float lit_before = entry_material[entry * 2u].w;
	float d;
	vec3 previous = osc_unpack_radiance(entry_radiance[entry * 64u + texel], d);
	// Changes: the light part (shadow rays, no sampling noise) at once, and
	// the whole outgoing light (bounce light included: entries lit only by
	// other surfaces) from the earlier updates only (OscNoise and the last
	// update's value), never this update's sample: a test on the current
	// noisy value reset on bright outliers and biased dark entries bright
	// (+34% in the texture view).
	const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
	float outgoing_luma = dot(outgoing, luma);
	float history_luma = dot(previous, luma);
	OscNoise noise = osc_noise_update(count, entry_sh[entry * 9u].w, entry_sh[entry * 9u + 1u].w, outgoing_luma, history_luma, 0.15);
	float last_value = entry_sh[entry * 9u + 2u].w;
	float last_sigma = sqrt(max(entry_sh[entry * 9u + 1u].w - entry_sh[entry * 9u].w * entry_sh[entry * 9u].w, 0.0));
	bool last_changed = count > 1.0 && params.options.y > 0.0 && abs(last_value - history_luma) * params.options.y > max(0.15 * max(history_luma, last_value), 3.0 * last_sigma) + 1e-4;
	// Reliable signals replace the history (the entry is young again and
	// updates every frame, so it averages up within a few frames): its
	// light part changed (shadow rays, no sampling noise; recorded, so the
	// entries it lights follow), or its bounce rays met such entries (not
	// recorded, so changes do not chase each other around the scene).
	// The noise-aware tests on the whole light only shorten the history:
	// a false alarm there must not flash a single noisy update.
	// The light part's test is exact (unshadowed irradiance of all lights at
	// the anchor): a reliable signal. (The shadowed, sampled light part
	// fired on noise with many lights: the room view reset every frame.)
	bool own_changed = count > 0.0 && abs(lit_now - lit_before) * params.options.y > 0.1 * max(lit_before, lit_now) + 1e-4;
	bool input_changed = count > 0.0 && params.options.y > 0.0 && shared_changed >= 2u;
	bool noisy_changed = count > 0.0 && (noise.changed || last_changed);
	bool light_changed = own_changed || input_changed || noisy_changed;
	if (own_changed || input_changed) {
		count = 0.0;
	} else if (noisy_changed) {
		count = min(count, 1.0);
	}
	barrier(); // Every thread read lit_before and the moments before thread 0 replaces them.
	if (texel == 0u) {
		entry_material[entry * 2u].w = lit_now;
		if (own_changed) {
			entry_material[entry * 2u + 1u].w = osc_change_mark(2u);
		} else if (input_changed && shared_generation >= 2u) {
			entry_material[entry * 2u + 1u].w = osc_change_mark(1u); // Passed on once.
		}
		entry_sh[entry * 9u].w = noise.mean;
		entry_sh[entry * 9u + 1u].w = noise.square;
		entry_sh[entry * 9u + 2u].w = outgoing_luma;
		entry_sh[entry * 9u + 3u].w = float((sequence + 1u) & 0xFFFFFFu);
		if (light_changed) {
			atomicAdd(counters[5], 0x10000u); // Secondary resets in the high half.
		}
		if (light_changed) {
			// Store the shortened history (COMMIT adds this update): the
			// entry is young again and updates every frame until it settles,
			// instead of one update at a short history and then the long
			// one again.
			entry_surface[entry * 2u + 1u].w = 1.0;
		}
	}
	float weight = 1.0 / min(count + 1.0, noise.history);
	vec3 blended = count > 0.0 ? mix(previous, outgoing, weight) : outgoing;
	if (any(isnan(blended)) || any(isinf(blended))) {
		blended = vec3(0.0);
	}
	entry_scratch[list_slot * 64u + texel] = osc_pack_radiance(blended, 0.0);

	// Feed both histories of the world grid cell this entry lies in (D5).
	if (texel == 0u) {
		uint cell = osc_grid_find(osc_grid_key(position.xyz, normal), true, position.xyz, normal);
		if (cell != OSC_INVALID && osc_grid_store_irradiance(cell, direct, OSC_PI * indirect)) {
			grid_data[cell * OSC_GRID_STRIDE + 2u].w = uintBitsToFloat(params.frame);
		}
	}
}
#endif

#if defined(MODE_GRID)
// Per world grid cell used last frame that no secondary entry fed lately:
// light and emissive samples with shadow rays, OSC_GRID_RAYS cosine bounce
// rays into the secondary cache, a temporal blend (new and young cells
// every frame, the rest one frame in four).
void main() {
	uint cell = gl_GlobalInvocationID.x;
	if (cell > params.grid.x || grid_keys[cell] == 0u) {
		return;
	}
	uint base = cell * OSC_GRID_STRIDE;
	vec4 point = grid_data[base + 1u];
	if (params.frame - floatBitsToUint(point.w) > 1u) {
		return;
	}
	uint fed = floatBitsToUint(grid_data[base + 2u].w);
	if (fed != 0u && params.frame - fed < 8u) {
		return; // Secondary entries keep it current.
	}
	vec4 r = grid_data[base];
	if (r.w >= 4.0 && ((cell + params.frame) & 3u) != 0u) {
		return;
	}
	atomicAdd(counters[6], 1u);
	vec3 normal = normalize(grid_data[base + 2u].xyz);
	uint seed = osc_hash(cell * 7919u + 1u) ^ osc_hash(params.frame * 31u + 17u);
	vec3 direct = vec3(0.0);
	if (params.light_count > 0u) {
		direct += osc_sample_light(point.xyz, normal, seed);
	}
	if (params.emissive_count > 0u) {
		direct += osc_sample_emissive(point.xyz, normal, seed, osc_r2(uint(r.w), uvec2(osc_hash(cell * 2u + 3u), osc_hash(cell * 2u + 4u))));
	}
	vec3 indirect = vec3(0.0);
	if (params.debug_mode != 4u) {
		for (uint i = 0u; i < OSC_GRID_RAYS; i++) {
			vec2 u = osc_r2(uint(r.w) * OSC_GRID_RAYS + i, uvec2(osc_hash(cell * 2u + 1u), osc_hash(cell * 2u + 2u)));
			vec3 direction = osc_to_world(osc_cosine_direction(u), normal);
			OscHit hit = osc_trace(osc_offset_origin(point.xyz, normal), direction, 0.0, 1e4);
			indirect += hit.valid ? osc_secondary_radiance(hit, direction) : osc_sky(direction);
		}
		indirect /= float(OSC_GRID_RAYS);
	}
	osc_grid_store_irradiance(cell, direct, OSC_PI * indirect);
}
#endif

#if defined(MODE_COMMIT)
void main() {
	uint list_slot = gl_GlobalInvocationID.x / 64u;
	uint texel = gl_GlobalInvocationID.x % 64u;
	if (list_slot >= dispatch_args[3]) {
		return;
	}
	uint entry = update_list[params.max_primary_updates + list_slot];
	entry_radiance[entry * 64u + texel] = entry_scratch[list_slot * 64u + texel];
	if (texel == 0u && entry_surface[entry * 2u].w > 0.0) {
		entry_surface[entry * 2u + 1u].w += 1.0;
	}
}
#endif

#if defined(MODE_PRIMARY)
shared vec3 shared_sh[64];
shared float shared_cdf[64];
shared uint shared_pick[64];
shared vec4 shared_ray[64];

void main() {
	uint entry = update_list[gl_WorkGroupID.x];
	uint texel = gl_LocalInvocationID.x;
	vec4 position = entry_surface[entry * 2u];
	vec4 normal_count = entry_surface[entry * 2u + 1u];
	if (position.w <= 0.0) {
		return; // Not seen since it was allocated.
	}
	vec3 normal = normal_count.xyz;

	// Guided rays (as this fork's DDGI guides its probe rays): the 64 rays
	// pick their direction texel from a mixture of uniform (half) and the
	// texels' stored radiance (half). Where most light comes from a small
	// bright source (a sun patch on the floor seen from a dark wall), the
	// rays find it every update instead of 0 to 2 times; the entry-to-
	// entry noise that the spatial filter spread into spots drops. A
	// texel's new estimate is the mean of the rays that landed in it (so it
	// stays unbiased however many there are); one without a ray keeps its
	// value this update. Fresh entries (no stored radiance yet) and entries
	// that just reset use one ray per texel.
	float count = normal_count.w;
	const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
	uint sequence = uint(entry_sh[entry * 9u + 3u].w); // Per-entry, as in MODE_SECONDARY.
	float previous_distance;
	vec3 previous = osc_unpack_radiance(entry_radiance[entry * 64u + texel], previous_distance);
	float previous_luma = count > 0.0 ? max(dot(previous, luma), 0.0) : 0.0;
	if (any(isnan(vec2(previous_luma))) || any(isinf(vec2(previous_luma)))) {
		previous_luma = 0.0;
	}
	// Inclusive prefix sum of the stored luminance over the 64 texels.
	shared_cdf[texel] = previous_luma;
	barrier();
	for (uint offset = 1u; offset < 64u; offset <<= 1u) {
		float add = texel >= offset ? shared_cdf[texel - offset] : 0.0;
		barrier();
		shared_cdf[texel] += add;
		barrier();
	}
	float total = shared_cdf[63];
	// Settled entries only (4 samples or more): young ones (fresh, or reset
	// while a change spreads) replace their values update after update,
	// and guided picks would keep re-rolling the directions that came out
	// bright while dark draws stayed: the image dipped 14% too dark after a
	// light change. One ray per direction there.
	bool guided = count >= 4.0 && total > 1e-6;
	// Mixture CDF up to and including texel t: 0.5 (t + 1) / 64 + 0.5 prefix / total.
	uint pick = texel;
	if (guided) {
		float u = (float(texel) + osc_r1(sequence, osc_hash(entry * 3u + 1u))) / 64.0;
		uint lo = 0u;
		uint hi = 63u;
		while (lo < hi) {
			uint mid = (lo + hi) >> 1u;
			float cdf = 0.5 * float(mid + 1u) / 64.0 + 0.5 * shared_cdf[mid] / total;
			if (cdf > u) {
				hi = mid;
			} else {
				lo = mid + 1u;
			}
		}
		pick = lo;
	}
	// Probability of the picked texel, for the unbiased mean below.
	float pick_luma = guided ? shared_cdf[pick] - (pick > 0u ? shared_cdf[pick - 1u] : 0.0) : 0.0;
	float pick_probability = guided ? 0.5 / 64.0 + 0.5 * pick_luma / total : 1.0 / 64.0;

	// The ray, jittered inside its texel along R2 over frames.
	uint ray_id = entry * 64u + texel;
	vec2 jitter = osc_r2(sequence, uvec2(osc_hash(ray_id), osc_hash(ray_id ^ 0x5bd1e995u)));
	vec3 direction = osc_to_world(osc_texel_direction(pick, jitter), normal);
	OscHit hit = osc_trace(osc_offset_origin(position.xyz, normal), direction, 0.0, 1e4);
	vec3 radiance = hit.valid ? osc_secondary_radiance(hit, direction) : osc_sky(direction);
	if (any(isnan(radiance)) || any(isinf(radiance))) {
		radiance = vec3(0.0);
	}
	float hit_distance = hit.valid ? hit.distance : 1e4;
	bool ray_met_change = hit.valid && osc_hit_changed;
	if (texel == 0u) {
		shared_changed = 0u;
	}
	barrier(); // Everyone read shared_cdf; the count is zero.
	if (ray_met_change) {
		atomicAdd(shared_changed, 1u);
	}
	shared_pick[texel] = pick;
	shared_ray[texel] = vec4(radiance, hit_distance);

	// Change detection on the mean incoming radiance: the importance
	// sampled estimate (1/64) sum L_k / (64 p_k), unbiased for any mixture.
	shared_sh[texel] = radiance / (64.0 * pick_probability);
	barrier();
	for (uint stride = 32u; stride > 0u; stride >>= 1u) {
		if (texel < stride) {
			shared_sh[texel] += shared_sh[texel + stride];
		}
		barrier();
	}
	float mean_now = dot(shared_sh[0] / 64.0, luma);
	// The first SH coefficient is 0.2821 * 2 pi times the mean radiance.
	float mean_before = dot(entry_sh[entry * 9u].rgb, luma) / (0.282094792 * OSC_TAU);
	OscNoise noise = osc_noise_update(count, entry_sh[entry * 9u].w, entry_sh[entry * 9u + 1u].w, mean_now, mean_before, 0.15);
	// Also the previous update's own value (w of coefficient 2): a clear
	// step shows there one update after it happens, before the fast mean
	// has moved far. Still independent of this update's sample (no bias);
	// 3 sigma of the entry's noise keeps noise from triggering it.
	float last_value = entry_sh[entry * 9u + 2u].w;
	float last_sigma = sqrt(max(entry_sh[entry * 9u + 1u].w - entry_sh[entry * 9u].w * entry_sh[entry * 9u].w, 0.0));
	bool last_changed = count > 1.0 && params.options.y > 0.0 && abs(last_value - mean_before) * params.options.y > max(0.15 * max(mean_before, last_value), 3.0 * last_sigma) + 1e-4;
	// Rays that met entries whose own light just changed (OSC_CHANGE_FRAMES):
	// the light this entry gathers is changing; noise does not set this.
	bool input_changed = count > 0.0 && params.options.y > 0.0 && float(shared_changed) * params.options.y >= 4.0;
	// Rays that met changed entries (a reliable signal) replace the
	// history; the noise-aware tests only shorten it (false alarms must
	// not flash a single noisy update).
	bool reset = input_changed;
	if (reset) {
		count = 0.0; // Young: every frame until it settles.
	} else if (noise.changed || last_changed || input_changed) {
		count = min(count, 1.0);
	}
	if (texel == 0u && (reset || noise.changed || last_changed)) {
		atomicAdd(counters[5], 1u);
	}
	barrier();

	// This texel's rays. The picks never decrease with the thread index
	// (stratified u over a CDF), so a texel's rays are one run of threads:
	// two binary searches find it instead of a scan of all 64.
	uint first_ray = 0u;
	uint end_ray = 64u;
	{
		uint lo = 0u;
		uint hi = 64u;
		while (lo < hi) {
			uint mid = (lo + hi) >> 1u;
			if (shared_pick[mid] < texel) {
				lo = mid + 1u;
			} else {
				hi = mid;
			}
		}
		first_ray = lo;
		hi = 64u;
		while (lo < hi) {
			uint mid = (lo + hi) >> 1u;
			if (shared_pick[mid] <= texel) {
				lo = mid + 1u;
			} else {
				hi = mid;
			}
		}
		end_ray = lo;
	}
	vec3 texel_sum = vec3(0.0);
	float texel_distance = 0.0;
	for (uint k = first_ray; k < end_ray; k++) {
		texel_sum += shared_ray[k].rgb;
		texel_distance += shared_ray[k].w;
	}
	float texel_rays = float(end_ray - first_ray);
	// n rays weigh as n single-ray updates: 1 - (1 - w)^n.
	float single = 1.0 / min(count + 1.0, noise.history);
	float weight = texel_rays > 0.0 ? 1.0 - pow(1.0 - single, texel_rays) : 0.0;
	// On the first reset of a settled entry, a direction no guided ray took
	// this update keeps its stored value scaled to the new mean radiance
	// (not the old light). Only then: resets follow each other while a
	// change spreads (young entries), and noisy ratios multiplied over
	// several of them drift low (the image dipped 12% too dark).
	float reset_scale = normal_count.w >= 4.0 ? clamp(mean_now / max(mean_before, 1e-6), 0.0, 4.0) : 1.0;
	vec3 sampled = texel_rays > 0.0 ? texel_sum / texel_rays : (reset ? previous * reset_scale : previous);
	float sampled_distance = texel_rays > 0.0 ? texel_distance / texel_rays : previous_distance;
	vec3 blended = count > 0.0 ? mix(previous, sampled, weight) : sampled;
	if (any(isnan(blended)) || any(isinf(blended))) {
		blended = vec3(0.0);
	}
	float blended_distance = count > 0.0 ? mix(previous_distance, sampled_distance, weight) : sampled_distance;
	entry_radiance[entry * 64u + texel] = osc_pack_radiance(blended, min(blended_distance, 60000.0));

	// SH projection with the exact texel integrals (core/radiance_hemisphere.h).
	for (uint k = 0u; k < 9u; k++) {
		shared_sh[texel] = blended * hemisphere.mean_sh[texel * 3u + k / 4u][k % 4u] * OSC_TEXEL_SOLID_ANGLE;
		barrier();
		for (uint stride = 32u; stride > 0u; stride >>= 1u) {
			if (texel < stride) {
				shared_sh[texel] += shared_sh[texel + stride];
			}
			barrier();
		}
		if (texel == 0u) {
			// w of coefficients 0 and 1: the noise moments (OscNoise).
			entry_sh[entry * 9u + k] = vec4(shared_sh[0], k == 0u ? noise.mean : (k == 1u ? noise.square : (k == 2u ? mean_now : (k == 3u ? float((sequence + 1u) & 0xFFFFFFu) : 0.0))));
		}
		barrier();
	}
	if (texel == 0u) {
		entry_surface[entry * 2u + 1u].w = count + 1.0;
		entry_surface[entry * 2u].w = 0.0; // Wait for a new sample point.
	}
}
#endif

#if defined(MODE_FILTER)
void main() {
	uint entry = update_list[gl_WorkGroupID.x * 64u + gl_LocalInvocationID.x];
	if (gl_WorkGroupID.x * 64u + gl_LocalInvocationID.x >= dispatch_args[0]) {
		return;
	}
	vec4 normal_count = entry_surface[entry * 2u + 1u];
	if (normal_count.w <= 0.0) {
		return;
	}
	// The entry's place in its island, from its block's key.
	uint block = entry / 4u;
	uint local = entry % 4u;
	uvec2 key = block_meta[block].xy;
	ivec2 coord = ivec2(int((key.x & 255u) * 2u + (local & 1u)), int(((key.x >> 8u) & 255u) * 2u + (local >> 1u)));

	vec3 sum[9];
	for (uint k = 0u; k < 9u; k++) {
		sum[k] = entry_sh[entry * 9u + k].rgb;
	}
	float weight_sum = 1.0;
	// spatial_filter_radius, wider while the entry is young (as AMD's
	// denoisers and SVGF blur pixels with little history more): just seen
	// or just reset entries look smooth at once. Not by the entry's own
	// noise estimate: that would pull its bright outliers toward the
	// neighbors more than its dark ones (a bias, as with the history).
	int radius = int(params.options.x);
	if (normal_count.w < 4.0) {
		radius = min(radius + 2, 4);
	}
	for (int dy = -radius; dy <= radius; dy++) {
		for (int dx = -radius; dx <= radius; dx++) {
			ivec2 n = coord + ivec2(dx, dy);
			if ((dx == 0 && dy == 0) || any(lessThan(n, ivec2(0))) || any(greaterThan(n, ivec2(511)))) {
				continue;
			}
			uvec2 n_key = uvec2((key.x & 0xFFFF0000u) | (uint(n.y >> 1) << 8u) | uint(n.x >> 1), key.y);
			uint n_block = osc_table_find(n_key);
			if (n_block == OSC_INVALID) {
				continue;
			}
			uint n_entry = n_block * 4u + uint(n.y & 1) * 2u + uint(n.x & 1);
			vec4 n_normal_count = entry_surface[n_entry * 2u + 1u];
			// Same island, but curved islands turn: skip neighbors whose
			// frame differs much (their SH is in their own frame).
			if (n_normal_count.w <= 0.0 || dot(n_normal_count.xyz, normal_count.xyz) < 0.95) {
				continue;
			}
			float w = 1.0 / float(1 + max(abs(dx), abs(dy)));
			for (uint k = 0u; k < 9u; k++) {
				sum[k] += entry_sh[n_entry * 9u + k].rgb * w;
			}
			weight_sum += w;
		}
	}
	for (uint k = 0u; k < 9u; k++) {
		entry_sh_filtered[entry * 9u + k] = vec4(sum[k] / weight_sum, 0.0);
	}
}
#endif

#if defined(MODE_RESOLVE) || defined(MODE_REFLECT)
vec3 osc_entry_irradiance(uint p_entry, vec3 p_world_normal, out bool r_valid) {
	vec4 normal_count = entry_surface[p_entry * 2u + 1u];
	r_valid = normal_count.w > 0.0;
	if (!r_valid) {
		return vec3(0.0);
	}
	vec3 n = osc_to_local(p_world_normal, normal_count.xyz);
	float basis[9];
	osc_sh_basis(n, basis);
	vec3 e = entry_sh_filtered[p_entry * 9u].rgb * (OSC_PI * basis[0]);
	for (uint k = 1u; k < 4u; k++) {
		e += entry_sh_filtered[p_entry * 9u + k].rgb * ((OSC_TAU / 3.0) * basis[k]);
	}
	for (uint k = 4u; k < 9u; k++) {
		e += entry_sh_filtered[p_entry * 9u + k].rgb * ((OSC_PI / 4.0) * basis[k]);
	}
	return max(e, vec3(0.0));
}

// The pixel's indirect diffuse light for the scene shader's GI ambient
// buffer: rgb E / pi (the shader multiplies by the albedo), a coverage.
vec4 osc_resolve_ambient(
	ivec2 p_pixel,
	uvec4 p_entries,
	vec3 p_world_normal
) {
	if ((uint(params.options.z) & 1u) == 0u) {
		return vec4(0.0);
	}

	vec4 pixel_data = imageLoad(pixel_weight, p_pixel);

	vec2 f = clamp(pixel_data.xy, vec2(0.0), vec2(1.0));
	float surface_coverage = clamp(pixel_data.w, 0.0, 1.0);

	vec4 bilinear = vec4(
		(1.0 - f.x) * (1.0 - f.y),
		f.x * (1.0 - f.y),
		(1.0 - f.x) * f.y,
		f.x * f.y
	);

	vec3 surface_e = vec3(0.0);
	float surface_weight = 0.0;

	// Resolve surface-cache irradiance.
	for (uint k = 0u; k < 4u; k++) {
		if (p_entries[k] == 0u || bilinear[k] <= 0.0) {
			continue;
		}

		bool valid;

		vec3 entry_e = osc_entry_irradiance(
			p_entries[k] - 1u,
			p_world_normal,
			valid
		);

		if (valid) {
			surface_e += entry_e * bilinear[k];
			surface_weight += bilinear[k];
		}
	}

	vec4 surface = vec4(0.0);

	if (surface_weight > 0.0) {
		surface = vec4(
			surface_e / (surface_weight * OSC_PI),
			min(surface_weight * 2.0, 1.0)
		);
	}

	// Resolve indirect-only world-grid irradiance.
	vec4 world = vec4(0.0);

	if (params.grid.w != 0u &&
		pixel_data.z >= 1.0 &&
		pixel_data.z <= float(params.grid.x + 1u)) {

		uint cell = uint(pixel_data.z) - 1u;
		uint base = cell * OSC_GRID_STRIDE;

		vec4 irradiance = grid_data[base + 3u];

		if (irradiance.w > 0.0) {
			world = vec4(
				irradiance.rgb / OSC_PI,
				clamp(irradiance.w / 4.0, 0.0, 1.0)
			);
		}
	}

	// Blend the two caches according to distance and validity.
	float sw = surface.a * surface_coverage;
	float ww = world.a * (1.0 - sw);

	float total_weight = sw + ww;

	vec4 ambient = vec4(0.0);

	if (total_weight > 0.0) {
		ambient = vec4(
			(surface.rgb * sw + world.rgb * ww)
				/ total_weight,
			clamp(total_weight, 0.0, 1.0)
		);
	}

	if (any(isnan(ambient)) || any(isinf(ambient))) {
		return vec4(0.0);
	}

	return ambient;
}

// Alpha -1 (as DDGI): the scene shader scales the environment's specular
// light by this pixel's indirect light over the open environment's, so
// closed rooms do not reflect the open sky.
vec4 osc_reflection_marker(vec4 p_ambient) {
	return p_ambient.a > 0.0 ? vec4(0.0, 0.0, 0.0, -1.0) : vec4(0.0);
}
#endif

#if defined(MODE_RESOLVE)
// Without reflections; MODE_REFLECT resolves the ambient light too.
void main() {
	ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pixel, view.size))) {
		return;
	}
	uvec4 entries = imageLoad(pixel_entry, pixel);
	vec4 ambient = vec4(0.0);
	if (any(notEqual(entries, uvec4(0u))) || imageLoad(pixel_weight, pixel).z >= 1.0) {
		ivec2 nr_size = textureSize(sampler2D(normal_roughness_buffer, nearest_sampler), 0);
		ivec2 nr_pixel = min(ivec2((vec2(pixel) + 0.5) * vec2(nr_size) / vec2(view.size)), nr_size - 1);
		vec3 view_normal = texelFetch(sampler2D(normal_roughness_buffer, nearest_sampler), nr_pixel, 0).xyz * 2.0 - 1.0;
		vec3 world_normal = normalize(vec3(dot(view.view_to_world[0].xyz, view_normal), dot(view.view_to_world[1].xyz, view_normal), dot(view.view_to_world[2].xyz, view_normal)));
		ambient = osc_resolve_ambient(pixel, entries, world_normal);
	}
	imageStore(ambient_image, pixel, ambient);
	imageStore(reflection_image, pixel, osc_reflection_marker(ambient));
}
#endif

#if defined(MODE_REFLECT)
// GGX visible normal sample (Heitz, "Sampling the GGX Distribution of
// Visible Normals", JCGT 7(4), 2018), local frame with z the normal.
vec3 osc_sample_ggx_vndf(vec3 p_view, float p_alpha, vec2 p_u) {
	vec3 vh = normalize(vec3(p_alpha * p_view.x, p_alpha * p_view.y, p_view.z));
	float len_sq = vh.x * vh.x + vh.y * vh.y;
	vec3 t1 = len_sq > 0.0 ? vec3(-vh.y, vh.x, 0.0) * inversesqrt(len_sq) : vec3(1.0, 0.0, 0.0);
	vec3 t2 = cross(vh, t1);
	float r = sqrt(p_u.x);
	float phi = OSC_TAU * p_u.y;
	float a = r * cos(phi);
	float b = r * sin(phi);
	float s = 0.5 * (1.0 + vh.z);
	b = (1.0 - s) * sqrt(max(0.0, 1.0 - a * a)) + s * b;
	vec3 nh = a * t1 + b * t2 + sqrt(max(0.0, 1.0 - a * a - b * b)) * vh;
	return normalize(vec3(p_alpha * nh.x, p_alpha * nh.y, max(0.0, nh.z)));
}

void main() {
	ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pixel, view.size))) {
		return;
	}
	uvec4 entries = imageLoad(pixel_entry, pixel);
	if (all(equal(entries, uvec4(0u))) &&
		imageLoad(pixel_weight, pixel).z < 1.0) {
		imageStore(ambient_image, pixel, vec4(0.0));
		imageStore(reflection_image, pixel, vec4(0.0));
		return; // Not OSC-GI's pixel.
	}
	ivec2 tex_size = textureSize(sampler2D(depth_buffer, linear_sampler), 0);
	ivec2 tex_pixel = min(ivec2((vec2(pixel) + 0.5) * vec2(tex_size) / vec2(view.size)), tex_size - 1);
	vec4 normal_roughness = texelFetch(sampler2D(normal_roughness_buffer, linear_sampler), tex_pixel, 0);
	vec3 view_normal = normal_roughness.xyz * 2.0 - 1.0;
	float roughness = normal_roughness.w;
	vec3 n = normalize(vec3(dot(view.view_to_world[0].xyz, view_normal), dot(view.view_to_world[1].xyz, view_normal), dot(view.view_to_world[2].xyz, view_normal)));

	// The ambient light (as MODE_RESOLVE, one pass for both: the pixel's
	// entries, normal and roughness are read once).
	vec4 ambient = osc_resolve_ambient(pixel, entries, n);
	imageStore(ambient_image, pixel, ambient);
	imageStore(reflection_image, pixel, osc_reflection_marker(ambient));
	if (all(equal(entries, uvec4(0u))) || (roughness >= params.reflection.x && (params.reflection.y < 0.5 || roughness > 0.6))) {
		return; // World grid pixel, or no traced or glossy reflection: the marker stays.
	}
	float depth = texelFetch(sampler2D(depth_buffer, linear_sampler), tex_pixel, 0).r;
	vec4 view_pos = view.inv_projection * vec4((vec2(tex_pixel) + 0.5) / vec2(tex_size) * 2.0 - 1.0, depth, 1.0);
	view_pos.xyz /= view_pos.w;
	vec4 vp = vec4(view_pos.xyz, 1.0);
	vec3 world = vec3(dot(view.view_to_world[0], vp), dot(view.view_to_world[1], vp), dot(view.view_to_world[2], vp));
	vec3 camera = vec3(view.view_to_world[0].w, view.view_to_world[1].w, view.view_to_world[2].w);
	vec3 v = normalize(camera - world);
	float alpha = roughness * roughness;
	uint seed = osc_hash(uint(pixel.x) * 1973u + uint(pixel.y) * 9277u) ^ osc_hash(params.frame * 26699u);

	vec3 specular = vec3(0.0);
	bool written = false;
	if (roughness >= params.reflection.x) {
		if (params.reflection.y < 0.5) {
			return;
		}
		// Very rough surfaces keep the resolve's marker: the environment's
		// specular light scaled by OSC-GI's irradiance (as for DDGI). A lobe
		// that wide adds noise and nothing the irradiance does not hold.
		if (roughness > 0.6) {
			return;
		}
		// The four entries around the pixel, blended by their bilinear
		// weights (picking one at random per frame, the paper's stochastic
		// trilinear, flickered without a temporal filter after it).
		vec2 f = imageLoad(pixel_weight, pixel).xy;
		vec4 bilinear = vec4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y);
		vec3 reflected = reflect(-v, n);
		// The GGX lobe as a spherical Gaussian of sharpness 2 / alpha^2 is
		// applied to the entry's filtered SH: band l scaled by
		// exp(-l (l + 1) / (2 sharpness)). The filtered SH is smooth in space
		// and time, so the reflection does not flicker; per-texel radiance
		// (one ray per texel per update) did.
		float band1 = exp(-2.0 * alpha * alpha / 4.0);
		float band2 = exp(-6.0 * alpha * alpha / 4.0);
		vec3 sum = vec3(0.0);
		float weight_sum = 0.0;
		for (uint k = 0u; k < 4u; k++) {
			if (entries[k] == 0u || bilinear[k] <= 0.0) {
				continue;
			}
			uint entry = entries[k] - 1u;
			vec4 entry_normal_count = entry_surface[entry * 2u + 1u];
			if (entry_normal_count.w <= 0.0) {
				continue;
			}
			vec3 r = osc_to_local(reflected, entry_normal_count.xyz);
			r.z = max(r.z, 0.02);
			r = normalize(r);
			float basis[9];
			osc_sh_basis(r, basis);
			vec3 lobe = entry_sh_filtered[entry * 9u].rgb * basis[0];
			for (uint c = 1u; c < 4u; c++) {
				lobe += entry_sh_filtered[entry * 9u + c].rgb * (band1 * basis[c]);
			}
			for (uint c = 4u; c < 9u; c++) {
				lobe += entry_sh_filtered[entry * 9u + c].rgb * (band2 * basis[c]);
			}
			sum += max(lobe, vec3(0.0)) * bilinear[k];
			weight_sum += bilinear[k];
		}
		if (weight_sum <= 0.0) {
			return;
		}
		specular = sum / max(weight_sum, 1e-6);
		written = true;
	} else if (params.reflection.z > 0.5) {
		// One reflection ray around the GGX lobe; its hit reads the secondary cache.
		vec3 local_v = osc_to_local(v, n);
		// One ray per pixel: an R2 dither mask animated along R2 over
		// frames (close to spatiotemporal blue noise, no texture needed).
		vec3 h = osc_to_world(osc_sample_ggx_vndf(local_v, max(alpha, 0.001), osc_pixel_sequence(pixel, params.frame)), n);
		vec3 direction = reflect(-v, h);
		if (dot(direction, n) <= 0.0) {
			direction = reflect(-v, n);
		}
		OscHit hit = osc_trace(osc_offset_origin(world, n), direction, 0.0, 1e4);
		specular = hit.valid ? osc_secondary_radiance(hit, direction) : osc_sky(direction);
		if (hit.valid && osc_last_entry != OSC_INVALID) {
			// The entry holds the light at its own size, with the texture's
			// mean over it; the mirror sees the texture at the ray's
			// footprint (as the path tracer): reflected light scaled by the
			// fine over the entry's albedo, the fine emission in place.
			float footprint = (distance(world, params.camera_position.xyz) + hit.distance) * params.pixel_angle;
			OscSurface fine = osc_hit_surface(hit, footprint);
			vec3 coarse_albedo = entry_material[osc_last_entry * 2u].rgb;
			vec3 reflected = max(specular - entry_material[osc_last_entry * 2u + 1u].rgb, vec3(0.0));
			vec3 detail = mix(vec3(1.0), fine.albedo / max(coarse_albedo, vec3(1e-3)), greaterThan(coarse_albedo, vec3(1e-3)));
			specular = fine.emission + reflected * detail;
		}
		written = true;
	}
	if (written) {
		if (any(isnan(specular)) || any(isinf(specular))) {
			specular = vec3(0.0);
		}
		// Alpha 1: the scene shader takes this as the pixel's reflected light
		// (scaled by its specular BRDF), in place of probes and the sky.
		imageStore(reflection_image, pixel, vec4(specular, 1.0));
	}
}
#endif
