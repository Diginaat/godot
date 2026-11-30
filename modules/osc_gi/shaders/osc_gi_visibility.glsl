#[compute]

#version 460

#VERSION_DEFINES

#extension GL_EXT_ray_query : require

// OSC-GI visibility: which surface, triangle and island each pixel shows.
//
// A ray query from the camera to the depth buffer's point identifies the
// surface (TLAS instance custom index = RenderRaytracing geometry index),
// the triangle (primitive index) and the barycentric weights, without
// changing the Forward+ prepass (DESIGN_DECISIONS.md D6). The ray only
// searches a short segment around the depth, so it hits the rasterized
// surface, not something in front of it.
//
// MODE_DEBUG writes a debug view into the GI ambient buffer: island colors,
// mip 0 entries, or triangles; magenta where the surface has no islands,
// red where the ray found nothing (raster and BLAS disagree).

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

#define INVALID 0xFFFFFFFFu

#define DEBUG_ISLANDS 1u
#define DEBUG_ENTRIES 2u
#define DEBUG_TRIANGLES 3u

layout(set = 0, binding = 0) uniform texture2D depth_buffer;
layout(set = 0, binding = 1) uniform sampler nearest_sampler;
layout(set = 0, binding = 2) uniform accelerationStructureEXT tlas;

// RenderRaytracing geometry index -> surface record, or INVALID.
layout(set = 0, binding = 3, std430) restrict readonly buffer GeometryMap {
	uint geometry_surface[];
};

// Must match OSCGIGPUScene::SurfaceRecord.
struct SurfaceRecord {
	uint first_triangle;
	uint triangle_count;
	uint first_island;
	uint island_count;
};
layout(set = 0, binding = 4, std430) restrict readonly buffer Surfaces {
	SurfaceRecord surfaces[];
};

// Must match OSCGIGPUScene::TriangleRecord: the island of a triangle and
// its corners in island coordinates (mip 0 entries).
struct TriangleRecord {
	uint island; // Local to the surface; INVALID for rejected triangles.
	uint pad;
	vec2 corner0;
	vec2 corner1;
	vec2 corner2;
};
layout(set = 0, binding = 5, std430) restrict readonly buffer Triangles {
	TriangleRecord triangles[];
};

layout(rgba16f, set = 0, binding = 6) uniform restrict writeonly image2D ambient_image;
layout(rgba16f, set = 0, binding = 7) uniform restrict writeonly image2D reflection_image;

layout(push_constant, std430) uniform Params {
	mat4 inv_projection; // Includes the depth correction of the depth buffer.
	vec4 view_to_world[3]; // Rows of the camera transform (3x4).
	ivec2 gi_size;
	uint mode;
	float pad;
}
params;

vec3 hash_color(uint p_value) {
	uint h = p_value * 747796405u + 2891336453u;
	h = ((h >> ((h >> 28u) + 4u)) ^ h) * 277803737u;
	h = (h >> 22u) ^ h;
	return vec3(float(h & 255u), float((h >> 8u) & 255u), float((h >> 16u) & 255u)) / 255.0 * 0.8 + 0.2;
}

void main() {
	ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pixel, params.gi_size))) {
		return;
	}
	ivec2 depth_size = textureSize(sampler2D(depth_buffer, nearest_sampler), 0);
	ivec2 depth_pixel = min(ivec2((vec2(pixel) + 0.5) * vec2(depth_size) / vec2(params.gi_size)), depth_size - 1);
	float depth = texelFetch(sampler2D(depth_buffer, nearest_sampler), depth_pixel, 0).r;

	vec3 color = vec3(0.0);
	float coverage = 0.0;
	// Reverse Z: the far plane (sky) is at depth 0.
	if (depth > 0.0) {
		vec4 view_pos = params.inv_projection * vec4((vec2(depth_pixel) + 0.5) / vec2(depth_size) * 2.0 - 1.0, depth, 1.0);
		view_pos.xyz /= view_pos.w;
		vec3 world = vec3(dot(params.view_to_world[0], vec4(view_pos.xyz, 1.0)), dot(params.view_to_world[1], vec4(view_pos.xyz, 1.0)), dot(params.view_to_world[2], vec4(view_pos.xyz, 1.0)));
		vec3 camera = vec3(params.view_to_world[0].w, params.view_to_world[1].w, params.view_to_world[2].w);
		vec3 to_point = world - camera;
		float dist = length(to_point);
		vec3 dir = to_point / max(dist, 1e-6);
		// Depth precision falls with distance; the segment grows with it.
		float margin = 0.01 + dist * 0.01;

		rayQueryEXT query;
		rayQueryInitializeEXT(query, tlas, gl_RayFlagsOpaqueEXT, 0xFF, camera, max(dist - margin, 0.0), dir, dist + margin);
		while (rayQueryProceedEXT(query)) {
		}
		coverage = 1.0;
		if (rayQueryGetIntersectionTypeEXT(query, true) == gl_RayQueryCommittedIntersectionNoneEXT) {
			color = vec3(1.0, 0.0, 0.0);
		} else {
			uint geometry = rayQueryGetIntersectionInstanceCustomIndexEXT(query, true);
			uint primitive = rayQueryGetIntersectionPrimitiveIndexEXT(query, true);
			vec2 b = rayQueryGetIntersectionBarycentricsEXT(query, true);
			uint surface = geometry < uint(geometry_surface.length()) ? geometry_surface[geometry] : INVALID;
			if (surface == INVALID || primitive >= surfaces[surface].triangle_count) {
				color = vec3(1.0, 0.0, 1.0);
			} else {
				TriangleRecord triangle = triangles[surfaces[surface].first_triangle + primitive];
				if (triangle.island == INVALID) {
					color = vec3(1.0, 1.0, 0.0); // Rejected (degenerate) triangle.
				} else {
					vec2 coord = triangle.corner0 * (1.0 - b.x - b.y) + triangle.corner1 * b.x + triangle.corner2 * b.y;
					uint island = surfaces[surface].first_island + triangle.island;
					if (params.mode == DEBUG_ISLANDS) {
						color = hash_color(island);
					} else if (params.mode == DEBUG_ENTRIES) {
						ivec2 entry = ivec2(floor(coord));
						color = hash_color(island) * (((entry.x + entry.y) & 1) == 0 ? 1.0 : 0.45);
					} else {
						color = hash_color(surfaces[surface].first_triangle + primitive);
					}
				}
			}
		}
	}
	imageStore(ambient_image, pixel, vec4(color, coverage));
	imageStore(reflection_image, pixel, vec4(0.0));
}
