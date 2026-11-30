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
// MODE_RESOLVE    per pixel: SH irradiance of the pixel's entry with the
//                 pixel's own normal, into the GI ambient buffer.

#if defined(MODE_VISIBILITY) || defined(MODE_SECONDARY) || defined(MODE_PRIMARY)
#define USES_RAYS
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#endif

#if defined(MODE_SECONDARY) || defined(MODE_PRIMARY)
layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;
#elif defined(MODE_VISIBILITY) || defined(MODE_RESOLVE)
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
	uint view_index;
	uint pad0;
}
params;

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

#if defined(MODE_PRIMARY) || defined(MODE_SECONDARY)
// RenderRaytracing's RT_MaterialData (96 bytes = 24 words per geometry).
layout(set = 0, binding = 8, std430) restrict readonly buffer MaterialData {
	uint material_words[];
};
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
// 4 table full, 5 rays traced.
layout(set = 0, binding = 12, std430) restrict coherent buffer Counters {
	uint counters[];
};
#endif

#if defined(MODE_EVICT) || defined(MODE_CLAMP) || defined(MODE_SECONDARY) || defined(MODE_COMMIT) || defined(MODE_PRIMARY)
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

#if defined(MODE_SECONDARY) || defined(MODE_COMMIT) || defined(MODE_PRIMARY)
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

#if defined(MODE_PRIMARY) || defined(MODE_RESOLVE)
// Per primary entry: 9 SH coefficients (rgb in xyz).
layout(set = 0, binding = 18, std430) restrict coherent buffer EntrySH {
	vec4 entry_sh[];
};
#endif

#if defined(MODE_PRIMARY) || defined(MODE_SECONDARY)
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

#if defined(MODE_SECONDARY)
// RT_LightData (80 bytes = 20 floats).
layout(set = 0, binding = 21, std430) restrict readonly buffer Lights {
	float light_words[];
};
#endif

#if defined(MODE_VISIBILITY)
layout(set = 0, binding = 0) uniform texture2D depth_buffer;
layout(set = 0, binding = 1) uniform sampler nearest_sampler;
#endif

#if defined(MODE_VISIBILITY) || defined(MODE_RESOLVE)
layout(r32ui, set = 0, binding = 23) uniform restrict uimage2D pixel_entry;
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
void osc_fetch_triangle(uint p_geometry, uint p_primitive, out vec3 r_p0, out vec3 r_p1, out vec3 r_p2) {
	uvec2 vertex_address = uvec2(osc_geometry_word(p_geometry, 0u), osc_geometry_word(p_geometry, 1u));
	uvec2 index_address = uvec2(osc_geometry_word(p_geometry, 4u), osc_geometry_word(p_geometry, 5u));
	uint position_stride = osc_geometry_word(p_geometry, 7u);
	uint index_format = osc_geometry_word(p_geometry, 15u);
	uint flags = osc_geometry_word(p_geometry, 17u);

	uvec3 index = uvec3(p_primitive * 3u) + uvec3(0u, 1u, 2u);
	if (index_format == 0u) {
		OscWords words = OscWords(index_address);
		uvec3 w = uvec3(words.v[index.x >> 1u], words.v[index.y >> 1u], words.v[index.z >> 1u]);
		index = (w >> ((index & 1u) * 16u)) & 0xFFFFu;
	} else if (index_format == 1u) {
		OscWords words = OscWords(index_address);
		index = uvec3(words.v[index.x], words.v[index.y], words.v[index.z]);
	}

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
};

OscHit osc_trace(vec3 p_origin, vec3 p_direction, float p_t_min, float p_t_max) {
	OscHit hit;
	hit.valid = false;
	rayQueryEXT query;
	rayQueryInitializeEXT(query, tlas, gl_RayFlagsOpaqueEXT, 0xFF, p_origin, p_t_min, p_direction, p_t_max);
	while (rayQueryProceedEXT(query)) {
	}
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
	n = n_length > 0.0 ? n / n_length : -p_direction;
	hit.back = dot(n, p_direction) > 0.0;
	hit.normal = hit.back ? -n : n;
	return hit;
}

// The cache key of a hit at a given entry size, or false when the surface
// has no islands (yet) or the triangle was rejected.
bool osc_hit_key(OscHit p_hit, bool p_secondary, float p_target_size, out uvec2 r_key, out uint r_entry_in_block) {
	if (p_hit.geometry >= params.geometry_count) {
		return false;
	}
	uvec4 map = geometry_map[p_hit.geometry];
	if (map.x == OSC_INVALID) {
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

#if defined(MODE_SECONDARY) || defined(MODE_PRIMARY)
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

	// Update new blocks now, the rest one frame in four (rotating), and
	// only blocks used in the last frame (visible, or hit by rays).
	bool fresh = (meta.w & OSC_BLOCK_NEW) != 0u;
	bool scheduled = fresh || ((block + params.frame) & 3u) == 0u;
	if (!scheduled || params.frame - meta.z > 1u) {
		return;
	}
	bool secondary = (meta.w & OSC_BLOCK_SECONDARY) != 0u;
	uint args_index = secondary ? 3u : 0u;
	uint limit = secondary ? params.max_secondary_updates : params.max_primary_updates;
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
	dispatch_args[0] = min(dispatch_args[0], params.max_primary_updates);
	dispatch_args[3] = min(dispatch_args[3], params.max_secondary_updates);
	dispatch_args[1] = 1u;
	dispatch_args[2] = 1u;
	dispatch_args[4] = 1u;
	dispatch_args[5] = 1u;
}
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
	uint pixel_value = 0u;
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
			uvec2 key;
			uint entry_in_block;
			if (osc_hit_key(hit, false, pixel_world * exp2(params.primary_mip_bias), key, entry_in_block)) {
				uint block = dist < params.camera_position.w ? osc_table_find_or_allocate(key, 0u) : osc_table_find(key);
				if (block != OSC_INVALID) {
					uint entry = block * 4u + entry_in_block;
					pixel_value = entry + 1u;
					if (block_meta[block].z != params.frame) {
						block_meta[block].z = params.frame;
					}
					// This frame's sample point: any pixel of the entry, so the
					// samples jitter over its visible surface (paper: jittered
					// sample positions), always on the rasterized surface.
					entry_surface[entry * 2u] = vec4(hit.position, 1.0);
					entry_surface[entry * 2u + 1u].xyz = hit.normal;
				}
				if (params.debug_mode == 1u) {
					debug = vec4(osc_debug_color(key.x >> 16u ^ key.y), 1.0);
				} else if (params.debug_mode == 2u) {
					debug = vec4(osc_debug_color(key.x ^ (key.y * 31u)) * (block == OSC_INVALID ? 0.25 : 1.0), 1.0);
				}
			} else {
				debug = vec4(1.0, 0.0, 1.0, 1.0);
			}
		}
	}
	imageStore(pixel_entry, pixel, uvec4(pixel_value));
	if (params.debug_mode != 0u) {
		imageStore(ambient_image, pixel, debug);
		imageStore(reflection_image, pixel, vec4(0.0));
	}
}
#endif

#if defined(MODE_SECONDARY) || defined(MODE_PRIMARY)
shared vec3 shared_light[64];
shared float shared_distance[64];

// Outgoing radiance of the secondary entry a ray hit, toward the ray's
// origin. Requests the entry when it does not exist yet (it is updated
// from the next frame on); until then the ray returns black.
vec3 osc_secondary_radiance(OscHit p_hit, vec3 p_direction) {
	uvec2 key;
	uint entry_in_block;
	if (!osc_hit_key(p_hit, true, params.secondary_size, key, entry_in_block)) {
		return vec3(0.0);
	}
	bool near = distance(p_hit.position, params.camera_position.xyz) < params.camera_position.w;
	uint block = near ? osc_table_find_or_allocate(key, OSC_BLOCK_SECONDARY) : osc_table_find(key);
	if (block == OSC_INVALID) {
		return vec3(0.0);
	}
	uint entry = block * 4u + entry_in_block;
	if (block_meta[block].z != params.frame) {
		block_meta[block].z = params.frame;
	}
	vec4 normal_count = entry_surface[entry * 2u + 1u];
	if (normal_count.w <= 0.0) {
		// Not updated yet: give it this hit as its surface point.
		if (entry_surface[entry * 2u].w == 0.0) {
			entry_surface[entry * 2u] = vec4(p_hit.position, 1.0);
			entry_surface[entry * 2u + 1u] = vec4(p_hit.normal, 0.0);
			uint m = p_hit.geometry * 24u;
			entry_material[entry * 2u] = vec4(uintBitsToFloat(material_words[m + 4u]), uintBitsToFloat(material_words[m + 5u]), uintBitsToFloat(material_words[m + 6u]), 0.0);
			float strength = uintBitsToFloat(material_words[m + 11u]);
			entry_material[entry * 2u + 1u] = vec4(uintBitsToFloat(material_words[m + 8u]), uintBitsToFloat(material_words[m + 9u]), uintBitsToFloat(material_words[m + 10u]), 0.0) * strength;
		}
		return vec3(0.0);
	}
	vec3 local = osc_to_local(-p_direction, normal_count.xyz);
	uint texel = osc_texel_from_direction(local);
	float d;
	return osc_unpack_radiance(entry_radiance[entry * 64u + texel], d);
}
#endif

#if defined(MODE_SECONDARY)
float osc_light_word(uint p_light, uint p_word) {
	return light_words[p_light * 20u + p_word];
}

// Direct irradiance from the scene's lights, with ray traced shadows.
vec3 osc_direct_irradiance(vec3 p_position, vec3 p_normal) {
	vec3 irradiance = vec3(0.0);
	vec3 origin = osc_offset_origin(p_position, p_normal);
	for (uint i = 0u; i < params.light_count; i++) {
		uint type = floatBitsToUint(osc_light_word(i, 3u));
		vec3 position = vec3(osc_light_word(i, 0u), osc_light_word(i, 1u), osc_light_word(i, 2u));
		vec3 emission = vec3(osc_light_word(i, 4u), osc_light_word(i, 5u), osc_light_word(i, 6u)) * osc_light_word(i, 12u);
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
			float inv_range = osc_light_word(i, 9u);
			attenuation = min(pow(max(dist, 1e-4), -osc_light_word(i, 8u)), 1.0);
			if (inv_range >= 0.0) {
				float nd = dist * inv_range;
				nd = max(1.0 - nd * nd * nd * nd, 0.0);
				attenuation *= nd * nd;
			}
			if (type == 3u) { // Spot.
				vec3 spot_direction = vec3(osc_light_word(i, 16u), osc_light_word(i, 17u), osc_light_word(i, 18u));
				float cos_spot = osc_light_word(i, 14u);
				float scos = dot(-to_light, spot_direction);
				if (scos <= cos_spot) {
					continue;
				}
				float rim = max(1e-4, (1.0 - scos) / (1.0 - cos_spot));
				attenuation *= 1.0 - pow(rim, osc_light_word(i, 13u));
			}
		}
		float cosine = dot(p_normal, to_light);
		if (cosine <= 0.0 || attenuation <= 0.0) {
			continue;
		}
		rayQueryEXT query;
		rayQueryInitializeEXT(query, tlas, gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 0xFF, origin, 0.0, to_light, max(dist - 0.01, 0.0));
		while (rayQueryProceedEXT(query)) {
		}
		if (rayQueryGetIntersectionTypeEXT(query, true) != gl_RayQueryCommittedIntersectionNoneEXT) {
			continue;
		}
		irradiance += emission * attenuation * cosine;
	}
	return irradiance;
}

void main() {
	uint list_slot = gl_WorkGroupID.x;
	uint entry = update_list[params.max_primary_updates + list_slot];
	uint texel = gl_LocalInvocationID.x;
	vec4 position = entry_surface[entry * 2u];
	vec4 normal_count = entry_surface[entry * 2u + 1u];
	bool valid = position.w > 0.0;
	vec3 normal = normal_count.xyz;

	// One cosine-weighted bounce ray per thread, up to secondary_rays.
	vec3 bounce = vec3(0.0);
	if (valid && texel < params.secondary_rays) {
		uint seed = osc_hash(entry * 64u + texel) ^ osc_hash(params.frame);
		vec2 u = vec2(osc_random(seed), osc_random(seed));
		vec3 direction = osc_to_world(osc_cosine_direction(u), normal);
		OscHit hit = osc_trace(osc_offset_origin(position.xyz, normal), direction, 0.0, 1e4);
		bounce = hit.valid ? osc_secondary_radiance(hit, direction) : osc_sky(direction);
	}
	shared_light[texel] = bounce;
	barrier();
	for (uint stride = 32u; stride > 0u; stride >>= 1u) {
		if (texel < stride) {
			shared_light[texel] += shared_light[texel + stride];
		}
		barrier();
	}
	if (!valid) {
		return;
	}
	// Lambertian: cos / pdf = pi for cosine sampling, so each ray adds
	// albedo * L / N; the direct term is albedo / pi * E.
	vec3 albedo = entry_material[entry * 2u].rgb;
	vec3 emission = entry_material[entry * 2u + 1u].rgb;
	vec3 indirect = shared_light[0] / float(max(params.secondary_rays, 1u));
	vec3 direct = texel == 0u ? osc_direct_irradiance(position.xyz, normal) : vec3(0.0);
	if (texel == 0u) {
		shared_light[0] = direct;
	}
	barrier();
	direct = shared_light[0];
	vec3 outgoing = emission + albedo * (direct / OSC_PI + indirect);

	// Temporal blend toward the new estimate (paper section 3.3).
	float count = normal_count.w;
	float weight = 1.0 / min(count + 1.0, params.diffuse_history);
	float d;
	vec3 previous = osc_unpack_radiance(entry_radiance[entry * 64u + texel], d);
	vec3 blended = count > 0.0 ? mix(previous, outgoing, weight) : outgoing;
	if (any(isnan(blended)) || any(isinf(blended))) {
		blended = vec3(0.0);
	}
	entry_scratch[list_slot * 64u + texel] = osc_pack_radiance(blended, 0.0);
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

void main() {
	uint entry = update_list[gl_WorkGroupID.x];
	uint texel = gl_LocalInvocationID.x;
	vec4 position = entry_surface[entry * 2u];
	vec4 normal_count = entry_surface[entry * 2u + 1u];
	if (position.w <= 0.0) {
		return; // Not seen since it was allocated.
	}
	vec3 normal = normal_count.xyz;

	// One ray per direction texel, jittered inside the texel.
	uint seed = osc_hash(entry * 64u + texel) ^ osc_hash(params.frame * 7u + 3u);
	vec2 jitter = vec2(osc_random(seed), osc_random(seed));
	vec3 direction = osc_to_world(osc_texel_direction(texel, jitter), normal);
	OscHit hit = osc_trace(osc_offset_origin(position.xyz, normal), direction, 0.0, 1e4);
	vec3 radiance = hit.valid ? osc_secondary_radiance(hit, direction) : osc_sky(direction);
	float hit_distance = hit.valid ? hit.distance : 1e4;

	float count = normal_count.w;
	float weight = 1.0 / min(count + 1.0, params.diffuse_history);
	float previous_distance;
	vec3 previous = osc_unpack_radiance(entry_radiance[entry * 64u + texel], previous_distance);
	vec3 blended = count > 0.0 ? mix(previous, radiance, weight) : radiance;
	if (any(isnan(blended)) || any(isinf(blended))) {
		blended = vec3(0.0);
	}
	float blended_distance = count > 0.0 ? mix(previous_distance, hit_distance, weight) : hit_distance;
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
			entry_sh[entry * 9u + k] = vec4(shared_sh[0], 0.0);
		}
		barrier();
	}
	if (texel == 0u) {
		entry_surface[entry * 2u + 1u].w = count + 1.0;
		entry_surface[entry * 2u].w = 0.0; // Wait for a new sample point.
	}
}
#endif

#if defined(MODE_RESOLVE)
void main() {
	ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pixel, view.size))) {
		return;
	}
	uint value = imageLoad(pixel_entry, pixel).x;
	vec4 ambient = vec4(0.0);
	if (value != 0u) {
		uint entry = value - 1u;
		vec4 normal_count = entry_surface[entry * 2u + 1u];
		if (normal_count.w > 0.0) {
			ivec2 nr_size = textureSize(sampler2D(normal_roughness_buffer, nearest_sampler), 0);
			ivec2 nr_pixel = min(ivec2((vec2(pixel) + 0.5) * vec2(nr_size) / vec2(view.size)), nr_size - 1);
			vec3 view_normal = texelFetch(sampler2D(normal_roughness_buffer, nearest_sampler), nr_pixel, 0).xyz * 2.0 - 1.0;
			vec3 world_normal = normalize(vec3(dot(view.view_to_world[0].xyz, view_normal), dot(view.view_to_world[1].xyz, view_normal), dot(view.view_to_world[2].xyz, view_normal)));
			vec3 n = osc_to_local(world_normal, normal_count.xyz);
			float basis[9];
			osc_sh_basis(n, basis);
			const float band[3] = float[](OSC_PI, OSC_TAU / 3.0, OSC_PI / 4.0);
			vec3 e = vec3(0.0);
			for (uint k = 0u; k < 9u; k++) {
				float factor = k == 0u ? band[0] : (k < 4u ? band[1] : band[2]);
				e += entry_sh[entry * 9u + k].rgb * factor * basis[k];
			}
			e = max(e, vec3(0.0));
			// The scene shader multiplies the ambient light by the albedo:
			// Lambertian outgoing radiance is albedo * E / pi.
			ambient = vec4(e / OSC_PI, min(normal_count.w / 2.0, 1.0));
			if (any(isnan(ambient)) || any(isinf(ambient))) {
				ambient = vec4(0.0);
			}
		}
	}
	imageStore(ambient_image, pixel, ambient);
	imageStore(reflection_image, pixel, vec4(0.0));
}
#endif
