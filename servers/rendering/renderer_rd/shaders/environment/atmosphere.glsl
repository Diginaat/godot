#[compute]

#version 450

#VERSION_DEFINES

// Physically based atmosphere look-up tables (Hillaire 2020; see
// atmosphere_inc.glsl and docs/rendering/ATMOSPHERE.md):
//
// MODE_TRANSMITTANCE: transmittance to the top of the atmosphere, per (r, mu).
// MODE_MULTISCATTER: the isotropic multiple scattering term Psi_ms per
//   (r, light zenith cosine), for unit illuminance (Hillaire 2020, 5.5).
// MODE_SKY_VIEW: luminance of the sky (in-scattering and the lit ground) seen
//   from the camera, per direction.
// MODE_AERIAL_PERSPECTIVE: in-scattered luminance and transmittance (per
//   channel, unlike Hillaire's mean) from the camera to each cell of a 32^3
//   volume over the view frustum.

#include "atmosphere_data_inc.glsl"

layout(set = 0, binding = 0, std140) uniform AtmosphereBlock {
	AtmosphereData data;
}
atmosphere_block;

#define atmosphere atmosphere_block.data

#include "atmosphere_inc.glsl"

#if defined(MODE_TRANSMITTANCE)
layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;
#elif defined(MODE_MULTISCATTER)
layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;
#else
layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;
#endif

#ifndef MODE_TRANSMITTANCE
layout(set = 1, binding = 0) uniform sampler2D transmittance_lut;
#endif
#if defined(MODE_SKY_VIEW) || defined(MODE_AERIAL_PERSPECTIVE)
layout(set = 1, binding = 1) uniform sampler2D multiscatter_lut;
#endif

#ifdef MODE_AERIAL_PERSPECTIVE
layout(rgba16f, set = 2, binding = 0) uniform restrict writeonly image3D dest_luminance;
layout(rgba16f, set = 2, binding = 1) uniform restrict writeonly image3D dest_transmittance;
#else
layout(rgba16f, set = 2, binding = 0) uniform restrict writeonly image2D dest_image;
#endif

vec3 extinction_at(vec3 p_pos) {
	vec3 rayleigh, mie, extinction;
	atmosphere_medium(length(p_pos) - atmosphere.bottom_radius, rayleigh, mie, extinction);
	return extinction;
}

#ifndef MODE_TRANSMITTANCE

vec3 transmittance_to_top(float p_r, float p_mu) {
	return textureLod(transmittance_lut, atmosphere_transmittance_uv(p_r, p_mu), 0.0).rgb;
}

// Light from the direction p_light arriving at p_pos, for unit illuminance:
// zero in the planet's shadow.
vec3 light_transmittance(vec3 p_pos, vec3 p_light) {
	if (atmosphere_ray_hits_ground(p_pos, p_light)) {
		return vec3(0.0);
	}
	float r = length(p_pos);
	return transmittance_to_top(r, dot(p_pos, p_light) / r);
}

#endif

#ifdef MODE_MULTISCATTER
shared vec3 sum_second[64];
shared vec3 sum_transfer[64];
#endif

#if defined(MODE_SKY_VIEW) || defined(MODE_AERIAL_PERSPECTIVE)

// Luminance scattered toward the viewer (looking along p_dir) at p_pos.
vec3 scattered_luminance(vec3 p_pos, vec3 p_dir, vec3 p_rayleigh, vec3 p_mie) {
	float r = length(p_pos);
	vec3 up = p_pos / r;
	vec3 result = vec3(0.0);
	for (uint i = 0; i < atmosphere.light_count; i++) {
		vec3 l = atmosphere.light_direction[i].xyz;
		float cos_theta = dot(p_dir, l);
		vec3 single = (p_rayleigh * atmosphere_rayleigh_phase(cos_theta) + p_mie * atmosphere_mie_phase(cos_theta)) * light_transmittance(p_pos, l);
		vec3 multiple = (p_rayleigh + p_mie) * textureLod(multiscatter_lut, atmosphere_multiscatter_uv(r, dot(up, l)), 0.0).rgb;
		result += atmosphere.light_illuminance[i].rgb * (single + multiple);
	}
	return result;
}

// Adds the luminance and multiplies the transmittance of the segment
// [p_t0, p_t1] of p_origin + t * p_dir, in p_steps samples (each at its
// segment's midpoint, segment ends spaced quadratically from p_t0, and the
// in-scattering integrated exactly over each segment for constant medium:
// Hillaire, "Physically Based and Unified Volumetric Rendering in Frostbite",
// SIGGRAPH 2015).
void integrate(vec3 p_origin, vec3 p_dir, float p_t0, float p_t1, int p_steps, bool p_quadratic, inout vec3 r_luminance, inout vec3 r_transmittance) {
	float prev = 0.0;
	for (int i = 0; i < p_steps; i++) {
		float a = float(i + 1) / float(p_steps);
		float m = (float(i) + 0.5) / float(p_steps);
		if (p_quadratic) {
			a *= a;
			m *= m;
		}
		float dt = (a - prev) * (p_t1 - p_t0);
		prev = a;
		vec3 pos = p_origin + p_dir * (p_t0 + m * (p_t1 - p_t0));
		vec3 rayleigh, mie, extinction;
		atmosphere_medium(length(pos) - atmosphere.bottom_radius, rayleigh, mie, extinction);
		vec3 s = scattered_luminance(pos, p_dir, rayleigh, mie);
		vec3 segment = exp(-extinction * dt);
		r_luminance += r_transmittance * (s - s * segment) / max(extinction, vec3(1e-9));
		r_transmittance *= segment;
	}
}

#endif

void main() {
#if defined(MODE_TRANSMITTANCE)

	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pos, ivec2(ATMOSPHERE_TRANSMITTANCE_WIDTH, ATMOSPHERE_TRANSMITTANCE_HEIGHT)))) {
		return;
	}
	// Inverse of atmosphere_transmittance_uv() at the texel center.
	float x_mu = float(pos.x) / (ATMOSPHERE_TRANSMITTANCE_WIDTH - 1.0);
	float x_r = float(pos.y) / (ATMOSPHERE_TRANSMITTANCE_HEIGHT - 1.0);
	float bottom = atmosphere.bottom_radius;
	float top = atmosphere.top_radius;
	float h = sqrt((top - bottom) * (top + bottom));
	float rho = h * x_r;
	float r = sqrt(rho * rho + bottom * bottom);
	float d_min = top - r;
	float d_max = rho + h;
	float d = d_min + x_mu * (d_max - d_min);
	float mu = d == 0.0 ? 1.0 : clamp((h * h - rho * rho - d * d) / (2.0 * r * d), -1.0, 1.0);

	// d is the distance to the top along (r, mu).
	vec3 origin = vec3(0.0, r, 0.0);
	vec3 dir = vec3(sqrt(max(1.0 - mu * mu, 0.0)), mu, 0.0);
	const int steps = 40;
	vec3 depth = vec3(0.0);
	for (int i = 0; i < steps; i++) {
		float t = (float(i) + 0.5) / float(steps) * d;
		depth += extinction_at(origin + dir * t);
	}
	depth *= d / float(steps);
	imageStore(dest_image, pos, vec4(exp(-depth), 1.0));

#elif defined(MODE_MULTISCATTER)

	// One workgroup per texel; each thread follows one of 64 directions
	// spread uniformly over the sphere.
	ivec2 pos = ivec2(gl_WorkGroupID.xy);
	uint index = gl_LocalInvocationIndex;

	float x_mu = float(pos.x) / (ATMOSPHERE_MULTISCATTER_WIDTH - 1.0);
	float x_r = float(pos.y) / (ATMOSPHERE_MULTISCATTER_HEIGHT - 1.0);
	float mu_light = x_mu * 2.0 - 1.0;
	float r = mix(atmosphere.bottom_radius, atmosphere.top_radius, x_r);
	// Just inside the atmosphere, so the rays leave it.
	r = clamp(r, atmosphere.bottom_radius + 1e-4, atmosphere.top_radius - 1e-4);
	vec3 origin = vec3(0.0, r, 0.0);
	vec3 light = vec3(0.0, mu_light, sqrt(max(1.0 - mu_light * mu_light, 0.0)));

	// Stratified uniform sphere: 8 bands of equal area by 8 azimuths.
	float cos_t = 1.0 - 2.0 * (float(index / 8u) + 0.5) / 8.0;
	float phi = 2.0 * ATMOSPHERE_PI * (float(index % 8u) + 0.5) / 8.0;
	float sin_t = sqrt(max(1.0 - cos_t * cos_t, 0.0));
	vec3 dir = vec3(sin_t * cos(phi), cos_t, sin_t * sin(phi));

	vec3 second_order = vec3(0.0); // L_2nd order: one scattering event, isotropic phase.
	vec3 transfer = vec3(0.0); // f_ms: in-scattered fraction of a unit isotropic field.
	float t0, t1;
	bool ground;
	if (atmosphere_ray_range(origin, dir, t0, t1, ground)) {
		const int steps = 20;
		vec3 transmittance = vec3(1.0);
		float prev = 0.0;
		for (int i = 0; i < steps; i++) {
			float a = float(i + 1) / float(steps);
			float dt = (a - prev) * (t1 - t0);
			prev = a;
			vec3 p = origin + dir * (t0 + (float(i) + 0.5) / float(steps) * (t1 - t0));
			vec3 rayleigh, mie, extinction;
			atmosphere_medium(length(p) - atmosphere.bottom_radius, rayleigh, mie, extinction);
			vec3 scattering = rayleigh + mie;
			vec3 segment = exp(-extinction * dt);
			vec3 integral = transmittance * (1.0 - segment) / max(extinction, vec3(1e-9));
			second_order += integral * scattering * light_transmittance(p, light) * (1.0 / (4.0 * ATMOSPHERE_PI));
			transfer += integral * scattering;
			transmittance *= segment;
		}
		if (ground) {
			// Lambertian ground lit by the light.
			vec3 p = origin + dir * t1;
			vec3 n = normalize(p);
			second_order += transmittance * atmosphere.ground_albedo * (1.0 / ATMOSPHERE_PI) * max(dot(n, light), 0.0) * light_transmittance(p + n * 1e-4, light);
		}
	}

	// Mean over the sphere: the isotropic phase function times the solid angle of one direction is 1/64.
	sum_second[index] = second_order;
	sum_transfer[index] = transfer;
	barrier();
	for (uint stride = 32u; stride > 0u; stride >>= 1u) {
		if (index < stride) {
			sum_second[index] += sum_second[index + stride];
			sum_transfer[index] += sum_transfer[index + stride];
		}
		barrier();
	}
	if (index == 0u) {
		vec3 l2 = sum_second[0] / 64.0;
		vec3 f_ms = sum_transfer[0] / 64.0;
		// Infinite series of higher orders: 1 + f + f^2 + ... = 1 / (1 - f).
		imageStore(dest_image, pos, vec4(l2 / max(1.0 - f_ms, vec3(1e-4)), 1.0));
	}

#elif defined(MODE_SKY_VIEW)

	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pos, ivec2(ATMOSPHERE_SKY_VIEW_WIDTH, ATMOSPHERE_SKY_VIEW_HEIGHT)))) {
		return;
	}
	vec2 uv = (vec2(pos) + 0.5) / vec2(ATMOSPHERE_SKY_VIEW_WIDTH, ATMOSPHERE_SKY_VIEW_HEIGHT);
	vec3 origin = atmosphere.camera_position;
	float r = length(origin);

	// Inverse of atmosphere_sky_view_uv().
	float horizon = atmosphere_horizon_elevation(r);
	float elevation;
	if (uv.y >= 0.5) {
		float t = (uv.y - 0.5) * 2.0;
		elevation = horizon + t * t * (0.5 * ATMOSPHERE_PI - horizon);
	} else {
		float t = (0.5 - uv.y) * 2.0;
		elevation = horizon - t * t * (horizon + 0.5 * ATMOSPHERE_PI);
	}
	float azimuth = (uv.x - 0.5) * 2.0 * ATMOSPHERE_PI;
	vec3 dir = cos(elevation) * (cos(azimuth) * atmosphere.camera_east + sin(azimuth) * atmosphere.camera_north) + sin(elevation) * atmosphere.camera_up;

	vec3 luminance = vec3(0.0);
	vec3 transmittance = vec3(1.0);
	float t0, t1;
	bool ground;
	if (atmosphere_ray_range(origin, dir, t0, t1, ground)) {
		integrate(origin, dir, t0, t1, 32, true, luminance, transmittance);
		if (ground) {
			vec3 p = origin + dir * t1;
			vec3 n = normalize(p);
			vec3 ground_light = vec3(0.0);
			for (uint i = 0; i < atmosphere.light_count; i++) {
				vec3 l = atmosphere.light_direction[i].xyz;
				ground_light += atmosphere.light_illuminance[i].rgb * max(dot(n, l), 0.0) * light_transmittance(p + n * 1e-4, l);
			}
			luminance += transmittance * atmosphere.ground_albedo * (1.0 / ATMOSPHERE_PI) * ground_light;
		}
	}
	imageStore(dest_image, pos, vec4(luminance, 1.0));

#elif defined(MODE_AERIAL_PERSPECTIVE)

	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pos, ivec2(ATMOSPHERE_AP_SIZE)))) {
		return;
	}
	// The ray through the cell's screen position, from the scene's projection.
	vec2 ndc = (vec2(pos) + 0.5) / float(ATMOSPHERE_AP_SIZE) * 2.0 - 1.0;
	vec4 p_a = atmosphere.ap_inv_projection * vec4(ndc, 0.0, 1.0);
	vec4 p_b = atmosphere.ap_inv_projection * vec4(ndc, 1.0, 1.0);
	vec3 view_dir = normalize(p_b.xyz / p_b.w - p_a.xyz / p_a.w);
	if (view_dir.z > 0.0) {
		view_dir = -view_dir;
	}
	vec3 dir = normalize(mat3(atmosphere.ap_view_to_world) * view_dir);
	vec3 origin = atmosphere.camera_position;

	float t0, t1;
	bool ground;
	bool inside = atmosphere_ray_range(origin, dir, t0, t1, ground);

	vec3 luminance = vec3(0.0);
	vec3 transmittance = vec3(1.0);
	float prev_distance = 0.0;
	for (int k = 0; k < ATMOSPHERE_AP_SIZE; k++) {
		// Cell k holds the value at distance D * ((k + 1) / 32)^2.
		float w = float(k + 1) / float(ATMOSPHERE_AP_SIZE);
		float distance = atmosphere.ap_distance * w * w;
		float a = max(prev_distance, t0);
		float b = min(distance, t1);
		if (inside && b > a) {
			integrate(origin, dir, a, b, 2, false, luminance, transmittance);
		}
		prev_distance = distance;
		imageStore(dest_luminance, ivec3(pos, k), vec4(luminance, 1.0));
		imageStore(dest_transmittance, ivec3(pos, k), vec4(transmittance, 1.0));
	}

#endif
}
