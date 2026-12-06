"""Compare contact shadows with shadow-map shadows (lighting_test_project --view=contact).

usage: python contact_check.py PREFIX [multi]

Reads PREFIX_{bare,lit,ref,cs,cs_off}.raw (uint32 width, height, then RGBA
float32 rows). Per light (one channel per light
for `multi`, else luminance), on floor pixels (lit, not covered by a pillar):
  count      floor pixels the contact shadow darkens below half
  precision  share of them inside the pillars' shadow-map shadow
  recall     share of the shadow-map shadow they cover (contact shadows
             reach only a short way, so this measures reach, not error)
  off        contact-shadowed pixels with contact shadows disallowed (expect 0)
Prints `CS name count precision recall off`.
"""
import sys
import numpy as np


def load(path):
    data = open(path, "rb").read()
    w, h = np.frombuffer(data[:8], np.uint32)
    return np.frombuffer(data[8:], np.float32).reshape(h, w, 4)[..., :3]


prefix = sys.argv[1]
img = {k: load(f"{prefix}_{k}.raw") for k in ("bare", "lit", "ref", "cs", "cs_off")}
if len(sys.argv) > 2 and sys.argv[2] == "multi":
    lights = [("red_omni", 0), ("green_spot", 1), ("blue_directional", 2)]
    get = lambda k, c: img[k][..., c]
else:
    lights = [("light", None)]
    get = lambda k, c: img[k] @ np.array([0.2126, 0.7152, 0.0722])
for name, c in lights:
    bare, lit = get("bare", c), get("lit", c)
    floor = (bare > 0.02 * bare.max()) & (np.abs(lit - bare) <= 0.01 * bare)
    ref = floor & (get("ref", c) < 0.5 * lit)
    cs = floor & (get("cs", c) < 0.5 * lit)
    off = floor & (get("cs_off", c) < 0.5 * lit)
    n = int(cs.sum())
    print(f"CS {name} {n} ref={int(ref.sum())} {(cs & ref).sum() / max(n, 1):.4f} {(cs & ref).sum() / max(int(ref.sum()), 1):.4f} {int(off.sum())}")
