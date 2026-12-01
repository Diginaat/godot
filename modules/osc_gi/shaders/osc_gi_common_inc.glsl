// Shared definitions of the OSC-GI shaders.
//
// The layouts here mirror C++: GPU_MEMORY_LAYOUT.md describes them, and
// rendering/osc_gi_cache.cpp static_asserts the C++ side. The hemisphere
// mapping is a line-by-line copy of core/radiance_hemisphere.h, which the
// unit tests pin.

#define OSC_INVALID 0xFFFFFFFFu
#define OSC_PI 3.14159265358979
#define OSC_TAU 6.28318530717959

#define OSC_HEMISPHERE_RESOLUTION 8u
#define OSC_HEMISPHERE_TEXELS 64u
#define OSC_TEXEL_SOLID_ANGLE (OSC_TAU / 64.0)
#define OSC_MAX_MIP 7u

// Block flags (BlockMeta.flags).
#define OSC_BLOCK_LIVE 1u
#define OSC_BLOCK_NEW 2u
#define OSC_BLOCK_SECONDARY 4u

// Smallest secondary entry, in pixels at its distance from the camera.
#define OSC_SECONDARY_MIN_PIXELS 32.0

// World grid (D5): smallest cell in pixels at its distance, probes per
// lookup, bounce rays per cell update, history length.
#define OSC_GRID_MIN_PIXELS 64.0
#define OSC_GRID_PROBES 8u
#define OSC_GRID_RAYS 4u
#define OSC_GRID_HISTORY 16.0

// Table values: 0 empty, block + 1, or a pending claim (high bit) tagged
// with bits of the key's hash, so a thread that finds its own key being
// inserted waits for the next frame instead of inserting a duplicate.
#define OSC_TABLE_EMPTY 0u
#define OSC_TABLE_PENDING 0x80000000u
#define OSC_TABLE_MAX_PROBES 32u

// --- Hemisphere mapping (core/radiance_hemisphere.h) ----------------------

vec2 osc_concentric_square_to_disk(vec2 p_square) {
	float a = 2.0 * p_square.x - 1.0;
	float b = 2.0 * p_square.y - 1.0;
	if (a == 0.0 && b == 0.0) {
		return vec2(0.0);
	}
	float r;
	float phi;
	if (abs(a) > abs(b)) {
		r = a;
		phi = (OSC_PI / 4.0) * (b / a);
	} else {
		r = b;
		phi = (OSC_PI / 2.0) - (OSC_PI / 4.0) * (a / b);
	}
	return vec2(r * cos(phi), r * sin(phi));
}

vec2 osc_concentric_disk_to_square(vec2 p_disk) {
	float r = length(p_disk);
	if (r == 0.0) {
		return vec2(0.5);
	}
	float quarter = OSC_PI / 4.0;
	float phi = atan(p_disk.y, p_disk.x);
	if (phi < -quarter) {
		phi += OSC_TAU;
	}
	float a;
	float b;
	if (phi < quarter) {
		a = r;
		b = phi * a / quarter;
	} else if (phi < 3.0 * quarter) {
		b = r;
		a = -(phi - OSC_PI / 2.0) * b / quarter;
	} else if (phi < 5.0 * quarter) {
		a = -r;
		b = (phi - OSC_PI) * a / quarter;
	} else {
		b = -r;
		a = -(phi - OSC_PI * 1.5) * b / quarter;
	}
	return vec2((a + 1.0) * 0.5, (b + 1.0) * 0.5);
}

vec3 osc_hemisphere_from_square(vec2 p_square) {
	vec2 d = osc_concentric_square_to_disk(p_square);
	float r2 = min(dot(d, d), 1.0);
	float s = sqrt(max(2.0 - r2, 0.0));
	return vec3(d * s, 1.0 - r2);
}

vec2 osc_square_from_hemisphere(vec3 p_direction) {
	float z = clamp(p_direction.z, 0.0, 1.0);
	float r2 = 1.0 - z;
	float xy_length = length(p_direction.xy);
	if (xy_length < 1e-12) {
		return vec2(0.5);
	}
	return osc_concentric_disk_to_square(p_direction.xy * (sqrt(r2) / xy_length));
}

uint osc_texel_from_direction(vec3 p_direction) {
	vec2 s = osc_square_from_hemisphere(p_direction);
	uvec2 t = min(uvec2(s * float(OSC_HEMISPHERE_RESOLUTION)), uvec2(OSC_HEMISPHERE_RESOLUTION - 1u));
	return t.y * OSC_HEMISPHERE_RESOLUTION + t.x;
}

vec3 osc_texel_direction(uint p_texel, vec2 p_offset) {
	vec2 t = vec2(float(p_texel % OSC_HEMISPHERE_RESOLUTION), float(p_texel / OSC_HEMISPHERE_RESOLUTION)) + p_offset;
	return osc_hemisphere_from_square(t / float(OSC_HEMISPHERE_RESOLUTION));
}

// Duff et al. 2017 (core/radiance_hemisphere.h tangent_frame()).
void osc_tangent_frame(vec3 p_normal, out vec3 r_tangent, out vec3 r_bitangent) {
	float s = p_normal.z >= 0.0 ? 1.0 : -1.0;
	float a = -1.0 / (s + p_normal.z);
	float b = p_normal.x * p_normal.y * a;
	r_tangent = vec3(1.0 + s * p_normal.x * p_normal.x * a, s * b, -s * p_normal.x);
	r_bitangent = vec3(b, s + p_normal.y * p_normal.y * a, -p_normal.y);
}

vec3 osc_to_local(vec3 p_world, vec3 p_normal) {
	vec3 t;
	vec3 b;
	osc_tangent_frame(p_normal, t, b);
	return vec3(dot(p_world, t), dot(p_world, b), dot(p_world, p_normal));
}

vec3 osc_to_world(vec3 p_local, vec3 p_normal) {
	vec3 t;
	vec3 b;
	osc_tangent_frame(p_normal, t, b);
	return t * p_local.x + b * p_local.y + p_normal * p_local.z;
}

void osc_sh_basis(vec3 d, out float r_basis[9]) {
	r_basis[0] = 0.282094792;
	r_basis[1] = 0.488602512 * d.y;
	r_basis[2] = 0.488602512 * d.z;
	r_basis[3] = 0.488602512 * d.x;
	r_basis[4] = 1.092548431 * d.x * d.y;
	r_basis[5] = 1.092548431 * d.y * d.z;
	r_basis[6] = 0.315391565 * (3.0 * d.z * d.z - 1.0);
	r_basis[7] = 1.092548431 * d.x * d.z;
	r_basis[8] = 0.546274215 * (d.x * d.x - d.y * d.y);
}

// Octahedral direction mapping of Godot's sky radiance maps (oct_inc.glsl).
vec2 osc_vec3_to_oct(vec3 p_direction) {
	vec3 e = p_direction / (abs(p_direction.x) + abs(p_direction.y) + abs(p_direction.z));
	vec2 oct = e.xy;
	if (e.z < 0.0) {
		vec2 sign_value = vec2(e.x >= 0.0 ? 1.0 : -1.0, e.y >= 0.0 ? 1.0 : -1.0);
		oct = (1.0 - abs(e.yx)) * sign_value;
	}
	return oct * 0.5 + 0.5;
}

// --- Random numbers -------------------------------------------------------

uint osc_hash(uint p_value) {
	uint h = p_value * 747796405u + 2891336453u;
	h = ((h >> ((h >> 28u) + 4u)) ^ h) * 277803737u;
	return (h >> 22u) ^ h;
}

float osc_random(inout uint r_state) {
	r_state = osc_hash(r_state);
	return float(r_state >> 8u) * (1.0 / 16777216.0);
}

// --- Low-discrepancy sequences --------------------------------------------
// White noise per frame converges as 1/sqrt(n) and flickers under a
// temporal blend. Sequences whose consecutive points fill the domain
// evenly converge faster and flicker less:
// - R1 (golden ratio, Weyl): x_n = frac(n / phi);
// - R2 (Roberts 2018, the 2D generalization): x_n = frac(n (1/g, 1/g^2)),
//   g = 1.3247 (the plastic number);
// with a Cranley-Patterson rotation (a random offset) per cache entry or
// pixel, so neighbors do not share a pattern. The multiples are exact in
// 32-bit fixed point (wrapping is the "frac"), so the index can grow for
// the whole run without losing precision.
const uint OSC_R1_ALPHA = 0x9E3779B9u; // 2^32 / phi.
const uvec2 OSC_R2_ALPHA = uvec2(0xC13FA9A9u, 0x91E10DA5u); // 2^32 (1/g, 1/g^2).

float osc_r1(uint p_index, uint p_offset) {
	return float((p_index * OSC_R1_ALPHA + p_offset) >> 8u) * (1.0 / 16777216.0);
}

vec2 osc_r2(uint p_index, uvec2 p_offset) {
	uvec2 x = uvec2(p_index) * OSC_R2_ALPHA + p_offset;
	return vec2(x >> 8u) * (1.0 / 16777216.0);
}

// A per-pixel 2D value that is close to blue noise in space (R2 dither
// mask, Roberts 2018) and moves along R2 over frames (golden-ratio-style
// temporal animation, as in NVIDIA's spatiotemporal blue noise
// comparisons): low error for one sample per pixel, and an even spread of
// a pixel's values over consecutive frames.
vec2 osc_pixel_sequence(ivec2 p_pixel, uint p_frame) {
	// Two R2 dither masks with the axes swapped, one per dimension.
	uvec2 offset = uvec2(uint(p_pixel.x) * OSC_R2_ALPHA.x + uint(p_pixel.y) * OSC_R2_ALPHA.y,
			uint(p_pixel.x) * OSC_R2_ALPHA.y + uint(p_pixel.y) * OSC_R2_ALPHA.x);
	return osc_r2(p_frame, offset);
}

vec3 osc_cosine_direction(vec2 p_u) {
	float r = sqrt(p_u.x);
	float phi = OSC_TAU * p_u.y;
	return vec3(r * cos(phi), r * sin(phi), sqrt(max(0.0, 1.0 - p_u.x)));
}

// Robust ray origin: a step along the geometric normal that grows with the
// position's magnitude (float spacing), as in Wachter and Binder, "A Fast
// and Robust Method for Avoiding Self-Intersection" (Ray Tracing Gems).
vec3 osc_offset_origin(vec3 p_position, vec3 p_normal) {
	float scale = 1e-3 + 4e-5 * max(max(abs(p_position.x), abs(p_position.y)), abs(p_position.z));
	return p_position + p_normal * scale;
}

// --- Cache keys -----------------------------------------------------------
//
// hi: slot (19 bits) << 13 | back side << 12 | secondary << 11 | mip << 7 | island bits 16..22
// lo: island bits 0..15 << 16 | block y << 8 | block x

uvec2 osc_make_key(uint p_slot, bool p_back, bool p_secondary, uint p_mip, uint p_island, uvec2 p_block) {
	uint hi = (p_slot << 13u) | (p_back ? (1u << 12u) : 0u) | (p_secondary ? (1u << 11u) : 0u) | ((p_mip & 15u) << 7u) | ((p_island >> 16u) & 127u);
	uint lo = ((p_island & 0xFFFFu) << 16u) | ((p_block.y & 255u) << 8u) | (p_block.x & 255u);
	return uvec2(lo, hi);
}

uint osc_key_hash(uvec2 p_key) {
	return osc_hash(p_key.x ^ osc_hash(p_key.y));
}
