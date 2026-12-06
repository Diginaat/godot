#!/usr/bin/env python3
# Checks the Piecewise tonemapper (TONE_MAPPER_PIECEWISE) against Hable's
# piecewise power curve ("Filmic Tonemapping with Piecewise Power Curves",
# 2017), evaluated here the way the reference code (johnhable/fw-public, CC0)
# does: user parameters -> direct parameters -> three segments in x / W,
# normalized so W maps to 1. Independent of the engine's folded form.
#
# Usage:
#   godot --path misc/lighting_test_project -- --view=tonemap --tonemap=piecewise \
#       [--toe_strength=0.5 --toe_length=0.5 --shoulder_strength=2 \
#        --shoulder_length=0.5 --shoulder_angle=0] > out.txt
#   python3 misc/lighting_test_project/tools/piecewise_check.py out.txt \
#       [toe_strength toe_length shoulder_strength shoulder_length shoulder_angle]
import math
import sys


def clamp01(x):
    return min(max(x, 0.0), 1.0)


def direct_params(toe_strength, toe_length, shoulder_strength, shoulder_length, shoulder_angle):
    toe_length = clamp01(toe_length) ** 2.2
    toe_strength = clamp01(toe_strength)
    shoulder_angle = clamp01(shoulder_angle)
    shoulder_length = max(1e-5, clamp01(shoulder_length))
    shoulder_strength = max(0.0, shoulder_strength)
    x0 = toe_length * 0.5
    y0 = (1.0 - toe_strength) * x0
    remaining_y = 1.0 - y0
    y1_offset = (1.0 - shoulder_length) * remaining_y
    w = x0 + remaining_y + 2.0 ** shoulder_strength - 1.0
    return dict(x0=x0, y0=y0, x1=x0 + y1_offset, y1=y0 + y1_offset, w=w,
                overshoot_x=w * 2.0 * shoulder_angle * shoulder_strength,
                overshoot_y=0.5 * shoulder_angle * shoulder_strength)


def power_through(x, y, slope):
    """ln A and B of y = A x^B through (x, y) with the given slope."""
    b = slope * x / y
    return math.log(y) - b * math.log(x), b


def make_curve(p):
    w = p['w']
    x0, x1 = p['x0'] / w, p['x1'] / w
    ox = p['overshoot_x'] / w
    oy = p['overshoot_y']
    slope = (p['y1'] - p['y0']) / (x1 - x0) if x1 != x0 else 1.0
    offset = p['y0'] - x0 * slope
    y0 = max(1e-5, p['y0'])
    y1 = max(1e-5, p['y1'])
    # Segment: (offset_x, offset_y, scale_x, scale_y, ln_a, b).
    toe = (0.0, 0.0, 1.0, 1.0) + (power_through(x0, y0, slope) if x0 > 0 else (0.0, 0.0))
    mid = (-offset / slope, 0.0, 1.0, 1.0, math.log(slope), 1.0)
    shoulder = (1.0 + ox, 1.0 + oy, -1.0, -1.0) + power_through(1.0 + ox - x1, 1.0 + oy - y1, slope)

    def segment(s, x):
        t = (x - s[0]) * s[2]
        return (math.exp(s[4] + s[5] * math.log(t)) if t > 0 else 0.0) * s[3] + s[1]

    inv_scale = 1.0 / segment(shoulder, 1.0)

    def curve(x):
        u = x / w
        s = toe if u < x0 else (mid if u < x1 else shoulder)
        return min(max(segment(s, u) * inv_scale, 0.0), 1.0)
    return curve


def main(argv):
    path = argv[0]
    params = [float(v) for v in argv[1:6]] or [0.5, 0.5, 2.0, 0.5, 0.0]
    curve = make_curve(direct_params(*params))
    errors = []
    for line in open(path):
        if not line.startswith('PATCH'):
            continue
        v = [float(t) for t in line.split()[2:]]
        for c in range(3):
            errors.append(abs(v[3 + c] - curve(v[c])))
    errors.sort()
    print('params %s: %d channels, mean %.5f, 95%% %.5f, max %.5f' % (
        params, len(errors), sum(errors) / len(errors), errors[int(0.95 * len(errors))], errors[-1]))


if __name__ == '__main__':
    main(sys.argv[1:])
