#[compute]

#version 450

#VERSION_DEFINES

// Auto exposure from a log2 luminance histogram (histogram metering mode).
//
// BUILD_HISTOGRAM: one thread per pixel bins log2 of the Rec.709 luminance
// into HISTOGRAM_BINS bins over [LOG2_MIN, LOG2_MAX]. Each bin also sums the
// pixel's position inside the bin, rounded to 1/64 steps, so the resolve pass can
// average log2 luminance more finely than the bin width.
//
// RESOLVE_HISTOGRAM: one workgroup averages log2 luminance over the pixels
// between the low and high percentiles (trimmed log average, as in
// histogram metering with percentiles: Lagarde and de Rousiers, "Moving
// Frostbite to Physically Based Rendering", SIGGRAPH 2014), clamps it to
// the auto exposure range, and moves the previous value toward it in log2
// space by 1 - exp(-speed * dt), with separate speeds for a brighter and a
// darker scene. It also clears the histogram for the next frame.
//
// The result is the adapted scene luminance in the same 1x1 texture the
// average mode writes, so its consumers do not change.

#define HISTOGRAM_BINS 128
#define LOG2_MIN -16.0
#define LOG2_MAX 16.0
#define FRACTION_STEPS 64.0

layout(set = 0, binding = 0, std430) restrict buffer Histogram {
	// [0, HISTOGRAM_BINS): pixel count per bin.
	// [HISTOGRAM_BINS, 2 * HISTOGRAM_BINS): sum of in-bin positions, in 1/64 steps.
	uint data[];
}
histogram;

#ifdef BUILD_HISTOGRAM

layout(local_size_x = 16, local_size_y = 16, local_size_z = 1) in;

layout(set = 1, binding = 0) uniform sampler2D source_texture;

layout(push_constant, std430) uniform Params {
	ivec2 source_size;
	ivec2 pad;
}
params;

shared uint bin_count[HISTOGRAM_BINS];
shared uint bin_fraction[HISTOGRAM_BINS];

void main() {
	uint t = gl_LocalInvocationIndex;
	if (t < HISTOGRAM_BINS) {
		bin_count[t] = 0;
		bin_fraction[t] = 0;
	}
	barrier();

	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	if (all(lessThan(pos, params.source_size))) {
		vec3 color = texelFetch(source_texture, pos, 0).rgb;
		float luminance = max(dot(color, vec3(0.2126, 0.7152, 0.0722)), 0.0);
		// log2(0) is -inf; clamping keeps black pixels in bin 0.
		float bin_pos = (log2(max(luminance, 1e-30)) - LOG2_MIN) * (float(HISTOGRAM_BINS) / (LOG2_MAX - LOG2_MIN));
		bin_pos = clamp(bin_pos, 0.0, float(HISTOGRAM_BINS) - 0.001);
		uint bin = uint(bin_pos);
		atomicAdd(bin_count[bin], 1u);
		// Rounded, so the stored positions have no bias. At most 64 per pixel:
		// a 2^25 pixel frame stays below 2^32.
		atomicAdd(bin_fraction[bin], uint((bin_pos - float(bin)) * FRACTION_STEPS + 0.5));
	}
	barrier();

	if (t < HISTOGRAM_BINS && bin_count[t] > 0) {
		atomicAdd(histogram.data[t], bin_count[t]);
		atomicAdd(histogram.data[HISTOGRAM_BINS + t], bin_fraction[t]);
	}
}

#endif // BUILD_HISTOGRAM

#ifdef RESOLVE_HISTOGRAM

layout(local_size_x = HISTOGRAM_BINS, local_size_y = 1, local_size_z = 1) in;

layout(set = 1, binding = 0) uniform sampler2D prev_luminance;
layout(r32f, set = 2, binding = 0) uniform restrict writeonly image2D dest_luminance;

layout(push_constant, std430) uniform Params {
	float low_fraction; // Percentiles as fractions of the pixel count.
	float high_fraction;
	float min_luminance;
	float max_luminance;
	float adapt_brighter; // 1 - exp(-speed * dt) toward a brighter scene.
	float adapt_darker; // The same toward a darker scene.
	uint set_immediate; // First frame or new settings: no adaptation.
	uint pad;
}
params;

shared uint bin_count[HISTOGRAM_BINS];
shared uint bin_fraction[HISTOGRAM_BINS];

void main() {
	uint t = gl_LocalInvocationIndex;
	bin_count[t] = histogram.data[t];
	bin_fraction[t] = histogram.data[HISTOGRAM_BINS + t];
	histogram.data[t] = 0;
	histogram.data[HISTOGRAM_BINS + t] = 0;
	barrier();

	if (t != 0) {
		return;
	}

	float total = 0.0;
	for (uint i = 0; i < HISTOGRAM_BINS; i++) {
		total += float(bin_count[i]);
	}

	float prev = texelFetch(prev_luminance, ivec2(0, 0), 0).r;
	float result = prev;
	if (total > 0.0) {
		float low = total * params.low_fraction;
		float high = total * params.high_fraction;
		float below = 0.0; // Pixels in the bins before this one.
		float weighted_sum = 0.0;
		float weight = 0.0;
		for (uint i = 0; i < HISTOGRAM_BINS; i++) {
			float count = float(bin_count[i]);
			if (count > 0.0) {
				// Pixels of this bin that lie between the two percentiles.
				float w = max(min(below + count, high) - max(below, low), 0.0);
				// Mean position of the bin's pixels.
				float in_bin = float(bin_fraction[i]) / (count * FRACTION_STEPS);
				float log2_luminance = LOG2_MIN + (float(i) + in_bin) * ((LOG2_MAX - LOG2_MIN) / float(HISTOGRAM_BINS));
				weighted_sum += w * log2_luminance;
				weight += w;
				below += count;
			}
		}
		// With high <= low (or rounding at the ends) fall back to the bin at the low percentile.
		float target = weight > 0.0 ? weighted_sum / weight : LOG2_MIN;
		if (weight <= 0.0) {
			below = 0.0;
			for (uint i = 0; i < HISTOGRAM_BINS; i++) {
				below += float(bin_count[i]);
				if (below >= low) {
					target = LOG2_MIN + (float(i) + 0.5) * ((LOG2_MAX - LOG2_MIN) / float(HISTOGRAM_BINS));
					break;
				}
			}
		}
		target = clamp(target, log2(params.min_luminance), log2(params.max_luminance));

		if (params.set_immediate != 0 || !(prev > 0.0)) {
			result = exp2(target);
		} else {
			float prev_log2 = log2(prev);
			float rate = target > prev_log2 ? params.adapt_brighter : params.adapt_darker;
			result = exp2(prev_log2 + (target - prev_log2) * rate);
		}
	}
	imageStore(dest_luminance, ivec2(0, 0), vec4(result));
}

#endif // RESOLVE_HISTOGRAM
