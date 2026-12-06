// Physically based atmosphere: the data block layout shared by the look-up
// table passes, the sky shader and the C++ side (SkyRD::AtmosphereUBO).
// Include before declaring the block; atmosphere_inc.glsl has the functions.

#define ATMOSPHERE_TRANSMITTANCE_WIDTH 256.0
#define ATMOSPHERE_TRANSMITTANCE_HEIGHT 64.0
// Multiple scattering: light zenith cosine in x (fine: the term changes fast
// with the sun near the horizon, twilight), altitude in y.
#define ATMOSPHERE_MULTISCATTER_WIDTH 128.0
#define ATMOSPHERE_MULTISCATTER_HEIGHT 32.0
#define ATMOSPHERE_SKY_VIEW_WIDTH 256.0
#define ATMOSPHERE_SKY_VIEW_HEIGHT 128.0
#define ATMOSPHERE_AP_SIZE 32
#define ATMOSPHERE_MAX_LIGHTS 4

#define ATMOSPHERE_PI 3.14159265359

struct AtmosphereData {
	vec3 rayleigh_scattering;
	float bottom_radius;

	vec3 mie_scattering;
	float top_radius;

	vec3 mie_extinction;
	float rayleigh_density_k; // -1 / scale height.

	vec3 ozone_absorption;
	float mie_density_k;

	vec3 ground_albedo;
	float mie_g;

	vec3 camera_position;
	float ap_distance; // Depth of the aerial perspective volume.

	vec3 camera_up; // Local frame at the camera, for the sky-view table.
	uint light_count;

	vec3 camera_east;
	float ozone_center;

	vec3 camera_north;
	float ozone_inv_half_width;

	vec4 light_direction[ATMOSPHERE_MAX_LIGHTS]; // xyz: toward the light. w: cosine of the disk's angular radius (2 = no disk).
	vec4 light_illuminance[ATMOSPHERE_MAX_LIGHTS]; // rgb: illuminance above the atmosphere. w: 1 / disk solid angle.

	mat4 ap_inv_projection; // The scene's inverse projection, for the aerial perspective volume.
	mat4 ap_view_to_world; // Camera rotation.
	mat4 sky_to_world; // The environment's sky orientation: sky shader directions to world.
};
