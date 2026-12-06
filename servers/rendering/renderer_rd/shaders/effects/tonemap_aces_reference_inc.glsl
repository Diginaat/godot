// ACES 1.x reference output transform: the Reference Rendering Transform
// (RRT) followed by the Output Device Transform for Rec.709 primaries,
// 100 nit, dim surround (the ODT behind ACES sRGB and Rec.709 output; the
// sRGB transfer function is applied later by the tonemap pass).
//
// Written for this engine from the published ACES 1.x algorithm (Academy
// of Motion Picture Arts and Sciences, aces-dev RRT and ODT CTL); no code
// was copied. The spline coefficients and chromaticities are the published
// constants. Validated against OpenColorIO's built-in
// "ACES2065-1_to_CIE-XYZ-D65 - SDR-VIDEO_1.0" transform, see
// docs/rendering/COLOR_SCIENCE.md.
//
// Exact simplifications against the reference:
// - The RRT ends in AP1 -> AP0 and the ODT starts with AP0 -> AP1; both are
//   skipped.
// - The dim surround step changes Y and keeps the xy chromaticity, which is
//   a uniform scale of AP1 RGB by Y^(0.9811 - 1).
// - ODT desaturation, AP1 -> XYZ, Bradford D60 -> D65 and XYZ -> Rec.709
//   are one matrix.
//
// Input: scene-linear Rec.709 (D65), 0.18 = middle gray. Output: display-
// linear Rec.709 in [0, 1].

// Linear Rec.709 -> ACES2065-1 (AP0), Bradford D65 -> D60.
const mat3 aces_rec709_to_ap0 = mat3(
		vec3(0.439632982f, 0.089776443f, 0.017541170f),
		vec3(0.382988698f, 0.813439429f, 0.111546553f),
		vec3(0.177378320f, 0.096784128f, 0.870912276f));

const mat3 aces_ap0_to_ap1 = mat3(
		vec3(1.451439316f, -0.076553773f, 0.008316148f),
		vec3(-0.236510747f, 1.176229700f, -0.006032450f),
		vec3(-0.214928569f, -0.099675926f, 0.997716301f));

// RRT global desaturation (0.96) around AP1 luminance.
const mat3 aces_rrt_saturation = mat3(
		vec3(0.970889149f, 0.010889149f, 0.010889149f),
		vec3(0.026963271f, 0.986963271f, 0.026963271f),
		vec3(0.002147581f, 0.002147581f, 0.962147581f));

// ODT desaturation (0.93), AP1 -> XYZ, Bradford D60 -> D65, XYZ -> Rec.709.
const mat3 aces_odt_to_rec709 = mat3(
		vec3(1.604753433f, -0.102082458f, -0.003267112f),
		vec3(-0.531080949f, 1.108134129f, -0.072755424f),
		vec3(-0.073672485f, -0.006051671f, 1.076022536f));

const vec3 aces_ap1_luminance = vec3(0.272228717f, 0.674081766f, 0.053689517f);

const float ACES_LOG2_10 = 3.321928095f;
const float ACES_LOG10_2 = 0.301029996f;

// Uniform quadratic B-spline through three log10 coefficients.
float aces_spline_segment(float c0, float c1, float c2, float t) {
	return t * t * (0.5f * c0 - c1 + 0.5f * c2) + t * (c1 - c0) + 0.5f * (c0 + c1);
}

// RRT tone scale (segmented spline, 5 knots per half), log10 in and out.
float aces_rrt_tonescale(float x) {
	const float coefs_low[6] = float[6](-4.0f, -4.0f, -3.1573765773f, -0.4852499958f, 1.8477324706f, 1.8477324706f);
	const float coefs_high[6] = float[6](-0.7185482425f, 2.0810307172f, 3.6681241237f, 4.0f, 4.0f, 4.0f);
	const float log_min = -5.260177430f; // log10(0.18 * 2^-15)
	const float log_mid = -0.744727495f; // log10(0.18)
	const float log_max = 4.673812427f; // log10(0.18 * 2^18)

	float log_x = log2(max(x, 5.96046448e-8f)) * ACES_LOG10_2;
	float log_y;
	if (log_x <= log_min) {
		log_y = -4.0f; // log10(0.0001), slope 0
	} else if (log_x < log_mid) {
		float knot = 3.0f * (log_x - log_min) / (log_mid - log_min);
		int j = int(knot);
		log_y = aces_spline_segment(coefs_low[j], coefs_low[j + 1], coefs_low[j + 2], knot - float(j));
	} else if (log_x < log_max) {
		float knot = 3.0f * (log_x - log_mid) / (log_max - log_mid);
		int j = int(knot);
		log_y = aces_spline_segment(coefs_high[j], coefs_high[j + 1], coefs_high[j + 2], knot - float(j));
	} else {
		log_y = 4.0f; // log10(10000), slope 0
	}
	return exp2(log_y * ACES_LOG2_10);
}

// ODT tone scale for 48 nit cinema white (segmented spline, 9 knots per
// half), in nits. The knot positions are the RRT tone scale of
// 0.18 * 2^-6.5, 0.18 and 0.18 * 2^6.5.
float aces_odt_tonescale(float x) {
	const float coefs_low[10] = float[10](-1.6989700043f, -1.6989700043f, -1.4779f, -1.2291f, -0.8648f, -0.448f, 0.00518f, 0.4511080334f, 0.9113744414f, 0.9113744414f);
	const float coefs_high[10] = float[10](0.5154386965f, 0.8470437783f, 1.1358f, 1.3802f, 1.5197f, 1.5985f, 1.6467f, 1.6746091357f, 1.6878733390f, 1.6878733390f);
	const float log_min = -2.540623619f;
	const float log_mid = 0.681241237f;
	const float log_max = 3.002476810f;
	const float log_y_max = 1.681241237f; // log10(48)
	const float slope_high = 0.04f;

	float log_x = log2(max(x, 5.96046448e-8f)) * ACES_LOG10_2;
	float log_y;
	if (log_x <= log_min) {
		log_y = -1.6989700043f; // log10(0.02), slope 0
	} else if (log_x < log_mid) {
		float knot = 7.0f * (log_x - log_min) / (log_mid - log_min);
		int j = int(knot);
		log_y = aces_spline_segment(coefs_low[j], coefs_low[j + 1], coefs_low[j + 2], knot - float(j));
	} else if (log_x < log_max) {
		float knot = 7.0f * (log_x - log_mid) / (log_max - log_mid);
		int j = int(knot);
		log_y = aces_spline_segment(coefs_high[j], coefs_high[j + 1], coefs_high[j + 2], knot - float(j));
	} else {
		log_y = log_y_max + slope_high * (log_x - log_max);
	}
	return exp2(log_y * ACES_LOG2_10);
}

// Cubic B-spline bump of width 135 degrees, peak 1, used by the RRT's red
// modifier.
float aces_hue_weight(float centered_hue) {
	if (abs(centered_hue) >= 67.5f) {
		return 0.0f;
	}
	float knot = (centered_hue + 67.5f) * (4.0f / 135.0f);
	int j = int(knot);
	float t = knot - float(j);
	float t2 = t * t;
	float t3 = t2 * t;
	float y;
	if (j == 3) {
		y = -t3 + 3.0f * t2 - 3.0f * t + 1.0f;
	} else if (j == 2) {
		y = 3.0f * t3 - 6.0f * t2 + 4.0f;
	} else if (j == 1) {
		y = -3.0f * t3 + 3.0f * t2 + 3.0f * t + 1.0f;
	} else {
		y = t3;
	}
	return y * (1.5f / 6.0f);
}

vec3 tonemap_aces_reference(vec3 color) {
	vec3 aces = aces_rec709_to_ap0 * color;

	// RRT glow: lifts dark, saturated colors slightly.
	float max_c = max(aces.r, max(aces.g, aces.b));
	float min_c = min(aces.r, min(aces.g, aces.b));
	float saturation = (max(max_c, 1e-10f) - max(min_c, 1e-10f)) / max(max_c, 1e-2f);
	float chroma = sqrt(max(aces.b * (aces.b - aces.g) + aces.g * (aces.g - aces.r) + aces.r * (aces.r - aces.b), 0.0f));
	float yc = (aces.r + aces.g + aces.b + 1.75f * chroma) * (1.0f / 3.0f);
	float s = (saturation - 0.4f) * 5.0f;
	float shaper_t = max(1.0f - abs(s * 0.5f), 0.0f);
	float sigmoid = 0.5f * (1.0f + sign(s) * (1.0f - shaper_t * shaper_t));
	float glow_gain = 0.05f * sigmoid;
	float glow;
	if (yc <= 0.08f * (2.0f / 3.0f)) {
		glow = glow_gain;
	} else if (yc >= 0.16f) {
		glow = 0.0f;
	} else {
		glow = glow_gain * (0.08f / yc - 0.5f);
	}
	aces *= 1.0f + glow;

	// RRT red modifier: pulls saturated reds toward a lower value so they
	// do not clip to orange.
	float hue_y = 1.732050808f * (aces.g - aces.b);
	float hue_x = 2.0f * aces.r - aces.g - aces.b;
	float centered_hue = (hue_x == 0.0f && hue_y == 0.0f) ? 0.0f : degrees(atan(hue_y, hue_x));
	aces.r += aces_hue_weight(centered_hue) * saturation * (0.03f - aces.r) * (1.0f - 0.82f);

	// RRT tone scale in AP1, then the ODT tone scale (AP1 -> AP0 -> AP1 skipped).
	vec3 rgb = clamp(aces_ap0_to_ap1 * max(aces, vec3(0.0f)), vec3(0.0f), vec3(65504.0f));
	rgb = aces_rrt_saturation * rgb;
	rgb = vec3(aces_rrt_tonescale(rgb.r), aces_rrt_tonescale(rgb.g), aces_rrt_tonescale(rgb.b));
	rgb = vec3(aces_odt_tonescale(rgb.r), aces_odt_tonescale(rgb.g), aces_odt_tonescale(rgb.b));

	// Cinema black 0.02 nit and white 48 nit to [0, 1].
	rgb = (rgb - 0.02f) * (1.0f / 47.98f);

	// Dark to dim surround: Y^0.9811 at constant chromaticity.
	float luminance = max(dot(aces_ap1_luminance, rgb), 1e-10f);
	rgb *= pow(luminance, 0.9811f - 1.0f);

	return clamp(aces_odt_to_rec709 * rgb, vec3(0.0f), vec3(1.0f));
}
