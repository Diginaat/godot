#!/usr/bin/env python3
# Checks the ACES Reference tonemapper (TONE_MAPPER_ACES_REFERENCE).
#
# Contains an independent float64 implementation of the ACES 1.x Reference
# Rendering Transform and the Rec.709 100 nit dim-surround Output Device
# Transform, written from the published algorithm (no aces-dev code copied),
# and compares the output of the test project's tonemap view with it and, if
# PyOpenColorIO is installed, with OpenColorIO's built-in ACES transform.
#
# Usage:
#   godot --path misc/lighting_test_project -- --view=tonemap \
#       --tonemap=aces_reference > out.txt
#   python3 misc/lighting_test_project/tools/aces_check.py out.txt
#
# Requires numpy. PyOpenColorIO is optional (pip install opencolorio).
import numpy as np

def primaries_to_xyz(r, g, b, w):
    def xyz(c):
        x, y = c
        return np.array([x / y, 1.0, (1 - x - y) / y])
    m = np.stack([xyz(r), xyz(g), xyz(b)], axis=1)
    s = np.linalg.solve(m, xyz(w))
    return m * s

AP0 = ((0.7347, 0.2653), (0.0, 1.0), (0.0001, -0.0770), (0.32168, 0.33767))
AP1 = ((0.713, 0.293), (0.165, 0.830), (0.128, 0.044), (0.32168, 0.33767))
REC709 = ((0.64, 0.33), (0.30, 0.60), (0.15, 0.06), (0.3127, 0.3290))

AP0_TO_XYZ = primaries_to_xyz(*AP0)
AP1_TO_XYZ = primaries_to_xyz(*AP1)
REC709_TO_XYZ = primaries_to_xyz(*REC709)
AP0_TO_AP1 = np.linalg.inv(AP1_TO_XYZ) @ AP0_TO_XYZ
AP1_TO_AP0 = np.linalg.inv(AP0_TO_AP1)

def bradford(src_w, dst_w):
    mb = np.array([[0.8951, 0.2664, -0.1614], [-0.7502, 1.7135, 0.0367], [0.0389, -0.0685, 1.0296]])
    def xyz(c):
        x, y = c
        return np.array([x / y, 1.0, (1 - x - y) / y])
    s = mb @ xyz(src_w)
    d = mb @ xyz(dst_w)
    return np.linalg.inv(mb) @ np.diag(d / s) @ mb

D60 = AP0[3]
D65 = REC709[3]
D60_TO_D65 = bradford(D60, D65)
D65_TO_D60 = bradford(D65, D60)

AP1_Y = AP1_TO_XYZ[1]

def sat_matrix(sat, w):
    m = np.empty((3, 3))
    for i in range(3):
        m[i] = (1 - sat) * w
        m[i, i] += sat
    return m

RRT_SAT = sat_matrix(0.96, AP1_Y)
ODT_SAT = sat_matrix(0.93, AP1_Y)

M_SPLINE = np.array([[0.5, -1.0, 0.5], [-1.0, 1.0, 0.5], [0.5, 0.0, 0.0]])

C5_LOW = [-4.0, -4.0, -3.1573765773, -0.4852499958, 1.8477324706, 1.8477324706]
C5_HIGH = [-0.7185482425, 2.0810307172, 3.6681241237, 4.0, 4.0, 4.0]
C5_MIN = (0.18 * 2.0 ** -15, 0.0001)
C5_MID = (0.18, 4.8)
C5_MAX = (0.18 * 2.0 ** 18, 10000.0)

def spline_c5(x):
    x = max(x, 5.96046448e-08)  # HALF_MIN guard as in the reference
    lx = np.log10(x)
    lmin, lmid, lmax = np.log10(C5_MIN[0]), np.log10(C5_MID[0]), np.log10(C5_MAX[0])
    if lx <= lmin:
        return 10.0 ** np.log10(C5_MIN[1])  # slopeLow 0
    if lx < lmid:
        t = 3.0 * (lx - lmin) / (lmid - lmin)
        j = int(t); t -= j
        c = np.array([C5_LOW[j], C5_LOW[j + 1], C5_LOW[j + 2]])
        return 10.0 ** (np.array([t * t, t, 1.0]) @ (c @ M_SPLINE))
    if lx < lmax:
        t = 3.0 * (lx - lmid) / (lmax - lmid)
        j = int(t); t -= j
        c = np.array([C5_HIGH[j], C5_HIGH[j + 1], C5_HIGH[j + 2]])
        return 10.0 ** (np.array([t * t, t, 1.0]) @ (c @ M_SPLINE))
    return 10.0 ** np.log10(C5_MAX[1])  # slopeHigh 0

C9_LOW = [-1.6989700043, -1.6989700043, -1.4779, -1.2291, -0.8648, -0.448, 0.00518, 0.4511080334, 0.9113744414, 0.9113744414]
C9_HIGH = [0.5154386965, 0.8470437783, 1.1358, 1.3802, 1.5197, 1.5985, 1.6467, 1.6746091357, 1.6878733390, 1.6878733390]
C9_MIN = (spline_c5(0.18 * 2.0 ** -6.5), 0.02)
C9_MID = (spline_c5(0.18), 4.8)
C9_MAX = (spline_c5(0.18 * 2.0 ** 6.5), 48.0)
C9_SLOPE_HIGH = 0.04

def spline_c9(x):
    x = max(x, 5.96046448e-08)
    lx = np.log10(x)
    lmin, lmid, lmax = np.log10(C9_MIN[0]), np.log10(C9_MID[0]), np.log10(C9_MAX[0])
    if lx <= lmin:
        return 10.0 ** np.log10(C9_MIN[1])
    if lx < lmid:
        t = 7.0 * (lx - lmin) / (lmid - lmin)
        j = int(t); t -= j
        c = np.array(C9_LOW[j:j + 3])
        return 10.0 ** (np.array([t * t, t, 1.0]) @ (c @ M_SPLINE))
    if lx < lmax:
        t = 7.0 * (lx - lmid) / (lmax - lmid)
        j = int(t); t -= j
        c = np.array(C9_HIGH[j:j + 3])
        return 10.0 ** (np.array([t * t, t, 1.0]) @ (c @ M_SPLINE))
    return 10.0 ** (np.log10(C9_MAX[1]) + C9_SLOPE_HIGH * (lx - lmax))

def rgb_2_saturation(c):
    mx = max(c.max(), 1e-10)
    mn = max(c.min(), 1e-10)
    return (mx - mn) / max(c.max(), 1e-2)

def rgb_2_yc(c, radius_weight=1.75):
    r, g, b = c
    chroma = np.sqrt(b * (b - g) + g * (g - r) + r * (r - b))
    return (b + g + r + radius_weight * chroma) / 3.0

def rgb_2_hue(c):
    r, g, b = c
    if r == g == b:
        return 0.0
    h = np.degrees(np.arctan2(np.sqrt(3.0) * (g - b), 2.0 * r - g - b))
    return h + 360.0 if h < 0 else h

def sigmoid_shaper(x):
    t = max(1.0 - abs(x / 2.0), 0.0)
    y = 1.0 + np.sign(x) * (1.0 - t * t)
    return y / 2.0

def glow_fwd(yc_in, glow_gain, glow_mid):
    if yc_in <= 2.0 / 3.0 * glow_mid:
        return glow_gain
    if yc_in >= 2.0 * glow_mid:
        return 0.0
    return glow_gain * (glow_mid / yc_in - 0.5)

def cubic_basis_shaper(x, w):
    M = np.array([[-1, 3, -3, 1], [3, -6, 3, 0], [-3, 0, 3, 0], [1, 4, 1, 0]]) / 6.0
    knots = [-w / 2, -w / 4, 0.0, w / 4, w / 2]
    if x <= knots[0] or x >= knots[4]:
        return 0.0
    knot_coord = (x - knots[0]) * 4.0 / w
    j = int(knot_coord)
    t = knot_coord - j
    monomials = np.array([t ** 3, t ** 2, t, 1.0])
    # Column j counted from the right of M, as in the reference.
    return float(monomials @ M[:, 3 - j]) * 1.5

def center_hue(hue, center):
    h = hue - center
    if h < -180:
        h += 360
    elif h > 180:
        h -= 360
    return h

def rrt(aces):
    aces = np.array(aces, dtype=np.float64)
    sat = rgb_2_saturation(aces)
    yc = rgb_2_yc(aces)
    s = sigmoid_shaper((sat - 0.4) / 0.2)
    aces = aces * (1.0 + glow_fwd(yc, 0.05 * s, 0.08))
    hue = rgb_2_hue(aces)
    w = cubic_basis_shaper(center_hue(hue, 0.0), 135.0)
    aces[0] += w * sat * (0.03 - aces[0]) * (1.0 - 0.82)
    aces = np.maximum(aces, 0.0)
    rgb = np.clip(AP0_TO_AP1 @ aces, 0.0, 65504.0)
    rgb = RRT_SAT @ rgb
    rgb = np.array([spline_c5(v) for v in rgb])
    return AP1_TO_AP0 @ rgb

def dark_to_dim(rgb):
    xyz = AP1_TO_XYZ @ rgb
    s = xyz.sum()
    if s <= 0:
        return rgb
    x, y = xyz[0] / s, xyz[1] / s
    Y = max(xyz[1], 0.0) ** 0.9811
    X = x * Y / max(y, 1e-10)
    Z = (1 - x - y) * Y / max(y, 1e-10)
    return np.linalg.inv(AP1_TO_XYZ) @ np.array([X, Y, Z])

def odt_rec709_linear(oces):
    """Returns display-linear Rec.709 in [0, 1] (before the transfer function)."""
    rgb = AP0_TO_AP1 @ np.array(oces)
    rgb = np.array([spline_c9(v) for v in rgb])
    rgb = (rgb - 0.02) / (48.0 - 0.02)
    rgb = dark_to_dim(rgb)
    rgb = ODT_SAT @ rgb
    xyz = D60_TO_D65 @ (AP1_TO_XYZ @ rgb)
    return np.clip(np.linalg.inv(REC709_TO_XYZ) @ xyz, 0.0, 1.0), xyz

REC709_TO_AP0 = np.linalg.inv(AP0_TO_XYZ) @ D65_TO_D60 @ REC709_TO_XYZ

def full(rec709_linear):
    aces = REC709_TO_AP0 @ np.array(rec709_linear)
    return odt_rec709_linear(rrt(aces))


def main(paths):
    try:
        import PyOpenColorIO as OCIO
        cfg = OCIO.Config.CreateRaw()
        proc = cfg.getProcessor(OCIO.BuiltinTransform(
            'ACES-OUTPUT - ACES2065-1_to_CIE-XYZ-D65 - SDR-VIDEO_1.0')).getDefaultCPUProcessor()
    except ImportError:
        proc = None
        print("PyOpenColorIO not installed: comparing with the float64 reference only")
    xyz_to_rec709 = np.linalg.inv(REC709_TO_XYZ)
    for path in paths:
        rows = [line.split()[2:] for line in open(path) if line.startswith('PATCH')]
        d = np.array(rows, float)
        inp, out = d[:, :3], d[:, 3:]
        ref = np.array([full(c)[0] for c in inp])
        err = np.abs(out - ref)
        print("%s: %d patches, max |gpu - reference| %.2e, mean %.2e" % (path, len(d), err.max(), err.mean()))
        if proc is not None:
            ocio = np.array([np.clip(xyz_to_rec709 @ np.array(proc.applyRGB(list((REC709_TO_AP0 @ c).astype(np.float32))), float), 0, 1)
                             for c in inp])
            print("  max |gpu - OpenColorIO| %.2e, max |reference - OpenColorIO| %.2e" % (np.abs(out - ocio).max(), np.abs(ref - ocio).max()))


if __name__ == '__main__':
    import sys
    main(sys.argv[1:])
