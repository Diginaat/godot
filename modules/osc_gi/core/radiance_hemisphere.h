/**************************************************************************/
/*  radiance_hemisphere.h                                                 */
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

#pragma once

#include "osc_gi_types.h"

#include "core/math/math_funcs.h"
#include "core/math/vector2.h"
#include "core/math/vector3.h"

// The directional layout of one cache entry: 8 x 8 texels over the
// hemisphere around the surface normal.
//
// Mapping: equal-area concentric hemisphere mapping. The unit square goes
// to the unit disk with Shirley and Chiu's concentric map ("A Low
// Distortion Map Between Disk and Square", JGT 1997), and the disk is
// lifted to the hemisphere with Lambert's equal-area projection, as in
// Clarberg, "Fast Equal-Area Mapping of the (Hemi)Sphere using SIMD"
// (JGT 2008). Every texel then covers the same solid angle, 2 pi / 64 sr.
// That keeps the integrals simple and unbiased: irradiance is a plain sum
// of radiance times cosine times TEXEL_SOLID_ANGLE, and picking a texel
// with probability p gives a direction pdf of p / TEXEL_SOLID_ANGLE. An
// octahedral hemisphere map was the alternative; its texels vary in solid
// angle by about 2x, which every integral would have to weigh.
//
// Frame: local z is the surface normal; x and y come from tangent_frame(),
// which depends only on the normal, so two entries with the same normal
// share a frame and the spatial filter can compare their texels directly.
//
// The GLSL side (shaders/common/osc_hemisphere_inc.glsl, Phase 3) must be
// a line-by-line copy of this file; the unit tests pin its results.
namespace OSCGI {

inline constexpr float TEXEL_SOLID_ANGLE = float(Math::TAU) / float(HEMISPHERE_TEXELS);

// Unit square [0, 1]^2 to unit disk, concentric (area preserving up to a
// constant, continuous, low distortion).
inline Vector2 concentric_square_to_disk(const Vector2 &p_square) {
	const float a = 2.0f * p_square.x - 1.0f;
	const float b = 2.0f * p_square.y - 1.0f;
	if (a == 0.0f && b == 0.0f) {
		return Vector2();
	}
	float r;
	float phi;
	if (Math::abs(a) > Math::abs(b)) {
		r = a;
		phi = float(Math::PI / 4.0) * (b / a);
	} else {
		r = b;
		phi = float(Math::PI / 2.0) - float(Math::PI / 4.0) * (a / b);
	}
	return Vector2(r * Math::cos(phi), r * Math::sin(phi));
}

// Inverse of concentric_square_to_disk().
inline Vector2 concentric_disk_to_square(const Vector2 &p_disk) {
	const float r = p_disk.length();
	if (r == 0.0f) {
		return Vector2(0.5f, 0.5f);
	}
	const float quarter = float(Math::PI / 4.0);
	float phi = Math::atan2(p_disk.y, p_disk.x);
	if (phi < -quarter) {
		phi += float(Math::TAU);
	}
	float a;
	float b;
	if (phi < quarter) {
		a = r;
		b = phi * a / quarter;
	} else if (phi < 3.0f * quarter) {
		b = r;
		a = -(phi - float(Math::PI / 2.0)) * b / quarter;
	} else if (phi < 5.0f * quarter) {
		a = -r;
		b = (phi - float(Math::PI)) * a / quarter;
	} else {
		b = -r;
		a = -(phi - float(Math::PI * 1.5)) * b / quarter;
	}
	return Vector2((a + 1.0f) * 0.5f, (b + 1.0f) * 0.5f);
}

// Unit square to a direction on the upper hemisphere (z >= 0), equal area.
inline Vector3 hemisphere_from_square(const Vector2 &p_square) {
	const Vector2 d = concentric_square_to_disk(p_square);
	const float r2 = MIN(d.length_squared(), 1.0f);
	const float s = Math::sqrt(MAX(2.0f - r2, 0.0f));
	return Vector3(d.x * s, d.y * s, 1.0f - r2);
}

// Direction (unit length, z >= 0; z below 0 is clamped to the horizon) to
// the unit square.
inline Vector2 square_from_hemisphere(const Vector3 &p_direction) {
	const float z = CLAMP(p_direction.z, 0.0f, 1.0f);
	const float r2 = 1.0f - z; // Disk radius squared.
	const float xy_length = Math::sqrt(p_direction.x * p_direction.x + p_direction.y * p_direction.y);
	if (xy_length < 1e-12f) {
		return Vector2(0.5f, 0.5f);
	}
	const float r = Math::sqrt(r2);
	return concentric_disk_to_square(Vector2(p_direction.x, p_direction.y) * (r / xy_length));
}

// Texel index (row major, 0 .. 63) of a local direction.
inline uint32_t texel_from_direction(const Vector3 &p_direction) {
	const Vector2 s = square_from_hemisphere(p_direction);
	const uint32_t x = MIN(uint32_t(s.x * float(HEMISPHERE_RESOLUTION)), HEMISPHERE_RESOLUTION - 1);
	const uint32_t y = MIN(uint32_t(s.y * float(HEMISPHERE_RESOLUTION)), HEMISPHERE_RESOLUTION - 1);
	return y * HEMISPHERE_RESOLUTION + x;
}

// Direction through a point of a texel; p_offset in [0, 1]^2 inside the
// texel, 0.5 for its center (use a random offset to jitter rays).
inline Vector3 texel_direction(uint32_t p_texel, const Vector2 &p_offset = Vector2(0.5f, 0.5f)) {
	const float x = float(p_texel % HEMISPHERE_RESOLUTION) + p_offset.x;
	const float y = float(p_texel / HEMISPHERE_RESOLUTION) + p_offset.y;
	return hemisphere_from_square(Vector2(x, y) / float(HEMISPHERE_RESOLUTION));
}

// Orthonormal tangent frame of a unit normal (Duff et al., "Building an
// Orthonormal Basis, Revisited", JCGT 6(1), 2017): continuous except where
// the normal's z changes sign, branch free on the GPU.
inline void tangent_frame(const Vector3 &p_normal, Vector3 &r_tangent, Vector3 &r_bitangent) {
	const float sign = p_normal.z >= 0.0f ? 1.0f : -1.0f;
	const float a = -1.0f / (sign + p_normal.z);
	const float b = p_normal.x * p_normal.y * a;
	r_tangent = Vector3(1.0f + sign * p_normal.x * p_normal.x * a, sign * b, -sign * p_normal.x);
	r_bitangent = Vector3(b, sign + p_normal.y * p_normal.y * a, -p_normal.y);
}

inline Vector3 world_to_local(const Vector3 &p_world, const Vector3 &p_normal) {
	Vector3 t;
	Vector3 b;
	tangent_frame(p_normal, t, b);
	return Vector3(p_world.dot(t), p_world.dot(b), p_world.dot(p_normal));
}

inline Vector3 local_to_world(const Vector3 &p_local, const Vector3 &p_normal) {
	Vector3 t;
	Vector3 b;
	tangent_frame(p_normal, t, b);
	return t * p_local.x + b * p_local.y + p_normal * p_local.z;
}

// Second-order (9 coefficient) real spherical harmonics, for the diffuse
// resolve. The paper stores these per primary entry (54 bytes: 9 x RGB
// half floats). Coefficient order: l = 0; l = 1 (m = -1, 0, 1);
// l = 2 (m = -2 .. 2).
inline constexpr uint32_t SH_COEFFICIENTS = 9;

inline void sh_basis(const Vector3 &p_direction, float r_basis[SH_COEFFICIENTS]) {
	const float x = p_direction.x;
	const float y = p_direction.y;
	const float z = p_direction.z;
	r_basis[0] = 0.282094792f;
	r_basis[1] = 0.488602512f * y;
	r_basis[2] = 0.488602512f * z;
	r_basis[3] = 0.488602512f * x;
	r_basis[4] = 1.092548431f * x * y;
	r_basis[5] = 1.092548431f * y * z;
	r_basis[6] = 0.315391565f * (3.0f * z * z - 1.0f);
	r_basis[7] = 1.092548431f * x * z;
	r_basis[8] = 0.546274215f * (x * x - y * y);
}

// Integrals over each texel, for exact sums of piecewise constant radiance.
//
// A texel holds one radiance value for a whole patch of directions.
// Evaluating the cosine or the SH basis at the texel center instead of
// integrating it over the patch overestimates irradiance by about 3% at
// 8 x 8 (measured by the unit test: 3.24 instead of pi for uniform light),
// and every bounce would add that light again. With these integrals the
// sums are exact for piecewise constant radiance: n . mean_direction is
// the exact mean cosine of a texel wholly above the horizon of n, because
// the cosine is linear in the direction.
//
// Computed once (thread-safe static initialization) by averaging 32 x 32
// sub-samples per texel; equal area means uniform samples in the texel's
// square are uniform in solid angle. The GPU gets the same 64-entry
// tables as constants.
struct HemisphereTexelIntegrals {
	static constexpr uint32_t SUBSAMPLES_PER_SIDE = 32;

	Vector3 mean_direction[HEMISPHERE_TEXELS]; // (1 / dw) * integral of w dw; length below 1.
	float mean_sh[HEMISPHERE_TEXELS][SH_COEFFICIENTS]; // (1 / dw) * integral of Y_k(w) dw.

	HemisphereTexelIntegrals() {
		const float inv = 1.0f / float(SUBSAMPLES_PER_SIDE);
		const float weight = inv * inv;
		float basis[SH_COEFFICIENTS];
		for (uint32_t texel = 0; texel < HEMISPHERE_TEXELS; texel++) {
			Vector3 direction_sum;
			float sh_sum[SH_COEFFICIENTS] = {};
			for (uint32_t sy = 0; sy < SUBSAMPLES_PER_SIDE; sy++) {
				for (uint32_t sx = 0; sx < SUBSAMPLES_PER_SIDE; sx++) {
					const Vector3 w = texel_direction(texel, Vector2((sx + 0.5f) * inv, (sy + 0.5f) * inv));
					direction_sum += w;
					sh_basis(w, basis);
					for (uint32_t k = 0; k < SH_COEFFICIENTS; k++) {
						sh_sum[k] += basis[k];
					}
				}
			}
			mean_direction[texel] = direction_sum * weight;
			for (uint32_t k = 0; k < SH_COEFFICIENTS; k++) {
				mean_sh[texel][k] = sh_sum[k] * weight;
			}
		}
	}
};

inline const HemisphereTexelIntegrals &hemisphere_texel_integrals() {
	static const HemisphereTexelIntegrals integrals;
	return integrals;
}

// Projects an entry's 64 radiance texels (local frame) onto SH, exactly for
// piecewise constant radiance.
inline void sh_project_hemisphere(const Vector3 p_radiance[HEMISPHERE_TEXELS], Vector3 r_coefficients[SH_COEFFICIENTS]) {
	for (uint32_t i = 0; i < SH_COEFFICIENTS; i++) {
		r_coefficients[i] = Vector3();
	}
	const HemisphereTexelIntegrals &integrals = hemisphere_texel_integrals();
	for (uint32_t texel = 0; texel < HEMISPHERE_TEXELS; texel++) {
		for (uint32_t i = 0; i < SH_COEFFICIENTS; i++) {
			r_coefficients[i] += p_radiance[texel] * (integrals.mean_sh[texel][i] * TEXEL_SOLID_ANGLE);
		}
	}
}

// Irradiance E(n) = integral of L(w) max(0, n.w) dw from SH radiance, with
// the clamped-cosine convolution of Ramamoorthi and Hanrahan ("An
// Efficient Representation for Irradiance Environment Maps", 2001):
// band factors pi, 2 pi / 3 and pi / 4. p_normal is in the entry's local
// frame. Lambertian outgoing radiance is albedo / pi times this.
inline Vector3 sh_irradiance(const Vector3 p_coefficients[SH_COEFFICIENTS], const Vector3 &p_normal) {
	float basis[SH_COEFFICIENTS];
	sh_basis(p_normal, basis);
	const float band[3] = { float(Math::PI), float(Math::TAU / 3.0), float(Math::PI / 4.0) };
	Vector3 e = p_coefficients[0] * (band[0] * basis[0]);
	for (uint32_t i = 1; i < 4; i++) {
		e += p_coefficients[i] * (band[1] * basis[i]);
	}
	for (uint32_t i = 4; i < SH_COEFFICIENTS; i++) {
		e += p_coefficients[i] * (band[2] * basis[i]);
	}
	return Vector3(MAX(e.x, 0.0f), MAX(e.y, 0.0f), MAX(e.z, 0.0f));
}

// Irradiance straight from the texels: sum of L * max(0, n . m) * dw with
// m the texel's mean direction. Exact for p_normal = +z (every texel above
// the horizon); for other normals, texels cut by the horizon of n are
// approximated by clamping their mean cosine.
inline Vector3 hemisphere_irradiance(const Vector3 p_radiance[HEMISPHERE_TEXELS], const Vector3 &p_normal) {
	const HemisphereTexelIntegrals &integrals = hemisphere_texel_integrals();
	Vector3 e;
	for (uint32_t texel = 0; texel < HEMISPHERE_TEXELS; texel++) {
		const float cosine = MAX(p_normal.dot(integrals.mean_direction[texel]), 0.0f);
		e += p_radiance[texel] * (cosine * TEXEL_SOLID_ANGLE);
	}
	return e;
}

} // namespace OSCGI
