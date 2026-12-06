#!/usr/bin/env python3
"""Reference for the atmosphere view (docs/rendering/ATMOSPHERE.md).

Computes the same model as the engine (Hillaire 2020: single scattering plus
the isotropic multiple scattering term Psi_ms = L2 / (1 - f_ms)) without its
look-up tables: transmittance by direct integration along each ray, a finer
Psi_ms table with more directions and steps, and finer ray marching. Then
compares with the `SKY`, `SUN` and `AP` lines of the atmosphere view.

Usage: python3 atmosphere_check.py OUTPUT.txt [sun_elev sun_az height sun_energy sun_size]
(defaults 20 0 2 1 0.5, as in main.gd). Needs numpy. Earth defaults only.
"""

import math
import sys

import numpy as np

# Earth defaults (Environment.atmosphere_*), km and 1/km.
R = 6360.0
TOP = R + 100.0
RAYLEIGH = np.array([5.802, 13.558, 33.1]) * 1e-3
RAYLEIGH_H = 8.0
MIE_S = np.array([3.996] * 3) * 1e-3
MIE_A = np.array([0.444] * 3) * 1e-3
MIE_H = 1.2
MIE_G = 0.8
OZONE = np.array([0.650, 1.881, 0.085]) * 1e-3
OZONE_CENTER, OZONE_HALF = 25.0, 15.0
ALBEDO = 0.3  # Linear (Color(0.584) in sRGB).


def medium(h):
    """Rayleigh and Mie scattering and extinction at altitudes h (..., ) -> (..., 3)."""
    h = np.maximum(h, 0.0)[..., None]
    rd = np.exp(-h / RAYLEIGH_H)
    md = np.exp(-h / MIE_H)
    od = np.maximum(0.0, 1.0 - np.abs(h - OZONE_CENTER) / OZONE_HALF)
    ray = RAYLEIGH * rd
    mie = MIE_S * md
    ext = ray + (MIE_S + MIE_A) * md + OZONE * od
    return ray, mie, ext


def hit_sphere(o, d, radius):
    """Far and near roots of |o + t d| = radius; nan when missed. o, d (..., 3)."""
    b = np.sum(o * d, axis=-1)
    r = np.linalg.norm(o, axis=-1)
    c = (r - radius) * (r + radius)
    disc = b * b - c
    s = np.sqrt(np.where(disc >= 0, disc, np.nan))
    return -b - s, -b + s


def hits_ground(o, d):
    near, _ = hit_sphere(o, d, R)
    return np.nan_to_num(near, nan=-1.0) > 0.0


def transmittance_to_top(o, d, steps=512):
    """Exact (high step count) transmittance to the top; 0 through the ground."""
    _, far = hit_sphere(o, d, TOP)
    far = np.nan_to_num(far, nan=0.0)
    far = np.maximum(far, 0.0)
    t = (np.arange(steps) + 0.5) / steps
    p = o[..., None, :] + d[..., None, :] * (t[:, None] * far[..., None, None])
    _, _, ext = medium(np.linalg.norm(p, axis=-1) - R)
    depth = ext.sum(axis=-2) * (far / steps)[..., None]
    tr = np.exp(-depth)
    return np.where(hits_ground(o, d)[..., None], 0.0, tr)


def fibonacci_sphere(n):
    i = np.arange(n) + 0.5
    z = 1.0 - 2.0 * i / n
    phi = math.pi * (1.0 + 5.0 ** 0.5) * i
    s = np.sqrt(1.0 - z * z)
    return np.stack([s * np.cos(phi), z, s * np.sin(phi)], axis=-1)


class TransmittanceTable:
    """Transmittance to the top on a fine (altitude, mu) grid, from direct
    integration; used only inside the Psi_ms integral, where it is averaged."""

    def __init__(self, nh=128, nmu=1024):
        self.x = np.linspace(0.0, 1.0, nh)  # altitude = 100 x^2
        self.mus = np.linspace(-1.0, 1.0, nmu)
        hh, mm = np.meshgrid(R + 100.0 * self.x ** 2, self.mus, indexing="ij")
        o = np.stack([np.zeros_like(hh), hh, np.zeros_like(hh)], axis=-1)
        d = np.stack([np.sqrt(np.maximum(1 - mm * mm, 0)), mm, np.zeros_like(mm)], axis=-1)
        self.table = np.concatenate([transmittance_to_top(o[i:i + 8], d[i:i + 8], 256) for i in range(0, nh, 8)])

    def __call__(self, p, light):
        r = np.linalg.norm(p, axis=-1)
        mu = np.sum(p * light, axis=-1) / r
        x = np.clip(np.sqrt(np.clip((r - R) / 100.0, 0, 1)), 0, 1) * (len(self.x) - 1)
        y = np.clip((mu + 1) / 2, 0, 1) * (len(self.mus) - 1)
        x0 = np.minimum(np.floor(x).astype(int), len(self.x) - 2)
        y0 = np.minimum(np.floor(y).astype(int), len(self.mus) - 2)
        fx = (x - x0)[..., None]
        fy = (y - y0)[..., None]
        t = self.table
        v = (t[x0, y0] * (1 - fx) + t[x0 + 1, y0] * fx) * (1 - fy) + (t[x0, y0 + 1] * (1 - fx) + t[x0 + 1, y0 + 1] * fx) * fy
        return np.where(hits_ground(p, np.broadcast_to(light, p.shape))[..., None], 0.0, v)


def psi_table(nr=32, nmu=192, ndir=512, steps=96):
    """Psi_ms(r, mu_light) for unit illuminance, as Hillaire 2020 section 5.5."""
    tt = TransmittanceTable()
    dirs = fibonacci_sphere(ndir)
    rs = np.linspace(R + 1e-4, TOP - 1e-4, nr)
    mus = np.linspace(-1.0, 1.0, nmu)
    table = np.zeros((nr, nmu, 3))
    for ir, r in enumerate(rs):
        o = np.array([0.0, r, 0.0])
        oo = np.broadcast_to(o, dirs.shape)
        near_g, _ = hit_sphere(oo, dirs, R)
        _, far_top = hit_sphere(oo, dirs, TOP)
        ground = np.nan_to_num(near_g, nan=-1.0) > 0
        tmax = np.where(ground, near_g, far_top)
        t = (np.arange(steps) + 0.5) / steps
        dt = tmax / steps
        p = o + dirs[:, None, :] * (t[None, :, None] * tmax[:, None, None])  # (ndir, steps, 3)
        ray, mie, ext = medium(np.linalg.norm(p, axis=-1) - R)
        scat = ray + mie
        seg = np.exp(-ext * dt[:, None, None])
        tr_before = np.cumprod(np.concatenate([np.ones((ndir, 1, 3)), seg[:, :-1]], axis=1), axis=1)
        integral = tr_before * (1.0 - seg) / ext
        tr_end = tr_before[:, -1] * seg[:, -1]
        f_ms = (integral * scat).sum(axis=1).mean(axis=0)
        pg = o + dirs * tmax[:, None]
        n = pg / np.linalg.norm(pg, axis=-1, keepdims=True)
        for im, mu in enumerate(mus):
            light = np.array([0.0, mu, math.sqrt(max(1.0 - mu * mu, 0.0))])
            l2 = (integral * scat * tt(p, light)).sum(axis=1) / (4.0 * math.pi)
            ndl = np.maximum(np.sum(n * light, axis=-1), 0.0)
            t_sun_g = tt(pg + n * 1e-4, light)
            l2 += np.where(ground[:, None], tr_end * ALBEDO / math.pi * ndl[:, None] * t_sun_g, 0.0)
            table[ir, im] = l2.mean(axis=0) / (1.0 - f_ms)
    return rs, mus, table


class Psi:
    def __init__(self):
        self.rs, self.mus, self.table = psi_table()

    def __call__(self, r, mu):
        x = np.clip((r - self.rs[0]) / (self.rs[-1] - self.rs[0]), 0, 1) * (len(self.rs) - 1)
        y = np.clip((mu + 1.0) / 2.0, 0, 1) * (len(self.mus) - 1)
        x0 = np.minimum(np.floor(x).astype(int), len(self.rs) - 2)
        y0 = np.minimum(np.floor(y).astype(int), len(self.mus) - 2)
        fx = (x - x0)[..., None]
        fy = (y - y0)[..., None]
        t = self.table
        return ((t[x0, y0] * (1 - fx) + t[x0 + 1, y0] * fx) * (1 - fy) + (t[x0, y0 + 1] * (1 - fx) + t[x0 + 1, y0 + 1] * fx) * fy)


def rayleigh_phase(c):
    return 3.0 / (16.0 * math.pi) * (1.0 + c * c)


def mie_phase(c):
    g = MIE_G
    return 3.0 / (8.0 * math.pi) * (1 - g * g) * (1 + c * c) / ((2 + g * g) * (1 + g * g - 2 * g * c) ** 1.5)


def march(o, d, t0, t1, light, illuminance, psi, steps=1024):
    """In-scattered luminance and transmittance over [t0, t1] (midpoint, uniform)."""
    dt = (t1 - t0) / steps
    t = t0 + (np.arange(steps) + 0.5) * dt
    p = o + d * t[:, None]
    r = np.linalg.norm(p, axis=-1)
    ray, mie, ext = medium(r - R)
    c = float(np.dot(d, light))
    t_sun = transmittance_to_top(p, np.broadcast_to(light, p.shape))
    up = p / r[:, None]
    ms = psi(r, up @ light)
    s = illuminance * ((ray * rayleigh_phase(c) + mie * mie_phase(c)) * t_sun + (ray + mie) * ms)
    seg = np.exp(-ext * dt)
    tr_before = np.cumprod(np.concatenate([np.ones((1, 3)), seg[:-1]]), axis=0)
    lum = (tr_before * (s - s * seg) / ext).sum(axis=0)
    return lum, tr_before[-1] * seg[-1]


def direction(elev, az):
    e, a = math.radians(elev), math.radians(az)
    return np.array([math.cos(e) * math.sin(a), math.sin(e), -math.cos(e) * math.cos(a)])


def sky(o, d, light, illuminance, psi):
    near_g, far_top = hit_sphere(o, d, TOP)
    ng, _ = hit_sphere(o, d, R)
    ground = ng > 0 if not math.isnan(ng) else False
    t1 = ng if ground else far_top
    lum, tr = march(o, d, 0.0, t1, light, illuminance, psi)
    if ground:
        pg = o + d * t1
        n = pg / np.linalg.norm(pg)
        t_sun = transmittance_to_top(pg + n * 1e-4, light)
        lum = lum + tr * ALBEDO / math.pi * illuminance * max(float(n @ light), 0.0) * t_sun
    return lum, (np.zeros(3) if ground else tr)


def main(argv):
    path = argv[0]
    sun_elev, sun_az, height, energy, size = ([float(v) for v in argv[1:6]] + [20, 0, 2, 1, 0.5][len(argv[1:6]):])
    light = direction(sun_elev, sun_az)
    illuminance = energy * math.pi  # Non-physical light units: energy * pi.
    o = np.array([0.0, R + height * 0.001, 0.0])
    psi = Psi()
    errs = []
    print("kind        args             engine rgb                       reference rgb                    rel err")
    for line in open(path):
        f = line.split()
        if not f or f[0] not in ("SKY", "SUN", "AP"):
            continue
        if f[0] == "SKY":
            e, a = float(f[1]), float(f[2])
            d = direction(e, a)
            if float(d @ light) > math.cos(math.radians(size * 0.5)):
                continue  # The sun's disk: see SUN.
            ref, _ = sky(o, d, light, illuminance, psi)
            eng = np.array([float(v) for v in f[3:6]])
            label = "SKY %6.1f %5.1f" % (e, a)
        elif f[0] == "SUN":
            ref, tr = sky(o, light, light, illuminance, psi)
            omega = 2 * math.pi * (1 - math.cos(math.radians(size * 0.5)))
            ref = ref + tr * illuminance / omega
            eng = np.array([float(v) for v in f[1:4]])
            label = "SUN"
        else:
            dist = float(f[1])
            d = direction(0.0, 180.0 + sun_az)
            lum, tr = march(o, d, 0.0, dist * 0.001, light, illuminance, psi, 512)
            black = np.array([float(v) for v in f[2:5]])
            white = np.array([float(v) for v in f[5:8]])
            for name, eng, ref in (("AP_L", black, lum), ("AP_T", white - black, tr)):
                rel = np.abs(eng - ref) / np.maximum(np.abs(ref), 1e-6)
                errs.append(rel.max())
                print("%-28s %-32s %-32s %.3f" % ("%s %8.0f m" % (name, dist), " ".join("%.4g" % v for v in eng), " ".join("%.4g" % v for v in ref), rel.max()))
            continue
        rel = np.abs(eng - ref) / np.maximum(np.abs(ref), 1e-6)
        errs.append(rel.max())
        print("%-28s %-32s %-32s %.3f" % (label, " ".join("%.4g" % v for v in eng), " ".join("%.4g" % v for v in ref), rel.max()))
    errs = np.array(errs)
    print("max rel err %.3f  median %.3f  (n=%d)" % (errs.max(), np.median(errs), len(errs)))


if __name__ == "__main__":
    main(sys.argv[1:])
