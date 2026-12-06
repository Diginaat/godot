// Piecewise power curve tonemapper: Hable, "Filmic Tonemapping with
// Piecewise Power Curves", 2017. A power-curve toe, a linear section and a
// mirrored power-curve shoulder, joined with matching value and slope,
// applied per channel. The curve comes from Environment's toe and shoulder
// settings; RendererEnvironmentStorage solves it and folds the white point
// normalization into the eight values read here, so each segment evaluates
// on the scene value directly.
//
// a = (toe end, linear end, linear slope, linear offset)
// b = (shoulder end, value at the shoulder end, toe power, shoulder power)
//
// Input: scene-linear, after exposure. Output: display-linear in [0, 1].

float tonemap_piecewise_channel(float x, vec4 a, vec4 b) {
	if (x < a.x) {
		// Toe: y0 * (x / x0)^B, through the line's value at the toe end.
		return (a.z * a.x + a.w) * pow(x / a.x, b.z);
	} else if (x < a.y) {
		return a.z * x + a.w;
	} else if (x < b.x) {
		// Shoulder: the toe's form mirrored about (shoulder end, end value).
		float y1 = a.z * a.y + a.w;
		return b.y - (b.y - y1) * pow((b.x - x) / (b.x - a.y), b.w);
	}
	return b.y;
}

vec3 tonemap_piecewise(vec3 color, vec4 a, vec4 b) {
	vec3 result = vec3(tonemap_piecewise_channel(color.r, a, b), tonemap_piecewise_channel(color.g, a, b), tonemap_piecewise_channel(color.b, a, b));
	return min(result, vec3(1.0));
}
