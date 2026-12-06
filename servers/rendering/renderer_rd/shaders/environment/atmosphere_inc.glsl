// Physically based atmosphere: shared data and look-up table mappings.
//
// Hillaire, "A Scalable and Production Ready Sky and Atmosphere Rendering
// Technique", EGSR 2020, with the transmittance table mapping of Bruneton
// and Neyret, "Precomputed Atmospheric Scattering", EGSR 2008. Written for
// this engine from the papers; see docs/rendering/ATMOSPHERE.md.
//
// Units: km, and 1/km for coefficients. Positions are planet centered; the
// planet's surface is at world y = 0. The includer includes
// atmosphere_data_inc.glsl, declares the data block and defines `atmosphere`
// to name it, then includes this file.

// Nearest intersection at t >= 0 with the sphere of p_radius, or -1.
// (r - R)(r + R) keeps the precision near the surface.
float atmosphere_ray_sphere(vec3 p_origin, vec3 p_dir, float p_radius) {
	float r = length(p_origin);
	float b = dot(p_origin, p_dir);
	float c = (r - p_radius) * (r + p_radius);
	float disc = b * b - c;
	if (disc < 0.0) {
		return -1.0;
	}
	float s = sqrt(disc);
	float t0 = -b - s;
	float t1 = -b + s;
	if (t0 >= 0.0) {
		return t0;
	}
	return t1 >= 0.0 ? t1 : -1.0;
}

// True when the ray reaches the ground before leaving the atmosphere.
bool atmosphere_ray_hits_ground(vec3 p_origin, vec3 p_dir) {
	float r = length(p_origin);
	float b = dot(p_origin, p_dir);
	float c = (r - atmosphere.bottom_radius) * (r + atmosphere.bottom_radius);
	return b < 0.0 && b * b - c >= 0.0;
}

// Ray segment inside the atmosphere, up to the ground. False when the ray
// misses the atmosphere.
bool atmosphere_ray_range(vec3 p_origin, vec3 p_dir, out float r_t0, out float r_t1, out bool r_ground) {
	float r = length(p_origin);
	float b = dot(p_origin, p_dir);
	float c = (r - atmosphere.top_radius) * (r + atmosphere.top_radius);
	float disc = b * b - c;
	r_ground = false;
	r_t0 = 0.0;
	r_t1 = 0.0;
	if (disc < 0.0) {
		return false;
	}
	float s = sqrt(disc);
	r_t1 = -b + s;
	r_t0 = max(-b - s, 0.0);
	if (r_t1 <= r_t0) {
		return false;
	}
	if (atmosphere_ray_hits_ground(p_origin, p_dir)) {
		float tg = atmosphere_ray_sphere(p_origin, p_dir, atmosphere.bottom_radius);
		if (tg >= 0.0 && tg < r_t1) {
			r_t1 = tg;
			r_ground = true;
		}
	}
	return true;
}

// Scattering (Rayleigh, Mie) and extinction coefficients at an altitude.
void atmosphere_medium(float p_altitude, out vec3 r_rayleigh, out vec3 r_mie, out vec3 r_extinction) {
	float h = max(p_altitude, 0.0);
	float rayleigh_density = exp(atmosphere.rayleigh_density_k * h);
	float mie_density = exp(atmosphere.mie_density_k * h);
	float ozone_density = max(0.0, 1.0 - abs(h - atmosphere.ozone_center) * atmosphere.ozone_inv_half_width);
	r_rayleigh = atmosphere.rayleigh_scattering * rayleigh_density;
	r_mie = atmosphere.mie_scattering * mie_density;
	r_extinction = r_rayleigh + atmosphere.mie_extinction * mie_density + atmosphere.ozone_absorption * ozone_density;
}

float atmosphere_rayleigh_phase(float p_cos_theta) {
	return (3.0 / (16.0 * ATMOSPHERE_PI)) * (1.0 + p_cos_theta * p_cos_theta);
}

// Cornette-Shanks.
float atmosphere_mie_phase(float p_cos_theta) {
	float g = atmosphere.mie_g;
	float g2 = g * g;
	float denom = max(1.0 + g2 - 2.0 * g * p_cos_theta, 1e-6);
	return (3.0 / (8.0 * ATMOSPHERE_PI)) * (1.0 - g2) * (1.0 + p_cos_theta * p_cos_theta) / ((2.0 + g2) * denom * sqrt(denom));
}

float atmosphere_texel_center(float p_x, float p_size) {
	return 0.5 / p_size + p_x * (1.0 - 1.0 / p_size);
}

// Transmittance table: (r, mu) of a ray that does not hit the ground, mapped
// so that the distance to the top of the atmosphere varies linearly in u.
vec2 atmosphere_transmittance_uv(float p_r, float p_mu) {
	float bottom = atmosphere.bottom_radius;
	float top = atmosphere.top_radius;
	float h = sqrt((top - bottom) * (top + bottom));
	float rho = sqrt(max((p_r - bottom) * (p_r + bottom), 0.0));
	float disc = (top - p_r) * (top + p_r) + p_r * p_r * p_mu * p_mu;
	float d = max(-p_r * p_mu + sqrt(max(disc, 0.0)), 0.0);
	float d_min = top - p_r;
	float d_max = rho + h;
	float x_mu = (d - d_min) / max(d_max - d_min, 1e-6);
	float x_r = rho / h;
	return vec2(atmosphere_texel_center(clamp(x_mu, 0.0, 1.0), ATMOSPHERE_TRANSMITTANCE_WIDTH), atmosphere_texel_center(clamp(x_r, 0.0, 1.0), ATMOSPHERE_TRANSMITTANCE_HEIGHT));
}

vec2 atmosphere_multiscatter_uv(float p_r, float p_mu_light) {
	float x_mu = p_mu_light * 0.5 + 0.5;
	float x_r = (p_r - atmosphere.bottom_radius) / (atmosphere.top_radius - atmosphere.bottom_radius);
	return vec2(atmosphere_texel_center(clamp(x_mu, 0.0, 1.0), ATMOSPHERE_MULTISCATTER_WIDTH), atmosphere_texel_center(clamp(x_r, 0.0, 1.0), ATMOSPHERE_MULTISCATTER_HEIGHT));
}

// Elevation of the geometric horizon seen from radius p_r (negative).
float atmosphere_horizon_elevation(float p_r) {
	float bottom = atmosphere.bottom_radius;
	float rho = sqrt(max((p_r - bottom) * (p_r + bottom), 0.0));
	// The tangent ray: sin(-elevation) = rho / r.
	return -asin(clamp(rho / p_r, 0.0, 1.0));
}

// Sky-view table: azimuth in the camera's local frame in u, elevation in v,
// with the horizon at v = 0.5 and more rows near it (Hillaire 2020, 5.3).
vec2 atmosphere_sky_view_uv(vec3 p_dir, float p_r) {
	float elevation = asin(clamp(dot(p_dir, atmosphere.camera_up), -1.0, 1.0));
	float horizon = atmosphere_horizon_elevation(p_r);
	float v;
	if (elevation >= horizon) {
		v = 0.5 + 0.5 * sqrt((elevation - horizon) / (0.5 * ATMOSPHERE_PI - horizon));
	} else {
		v = 0.5 - 0.5 * sqrt((horizon - elevation) / (horizon + 0.5 * ATMOSPHERE_PI));
	}
	float azimuth = atan(dot(p_dir, atmosphere.camera_north), dot(p_dir, atmosphere.camera_east));
	float u = azimuth * (0.5 / ATMOSPHERE_PI) + 0.5;
	// u wraps (repeat sampler); v is kept inside the first and last row.
	v = clamp(v, 0.5 / ATMOSPHERE_SKY_VIEW_HEIGHT, 1.0 - 0.5 / ATMOSPHERE_SKY_VIEW_HEIGHT);
	return vec2(u, v);
}
