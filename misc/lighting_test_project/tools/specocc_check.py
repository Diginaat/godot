#!/usr/bin/env python3
"""Compares `SO nv ao ratio` lines from the specocc view with the exact
specular occlusion of the cone visibility model (make_specular_occlusion_lut.py).
Usage: python3 specocc_check.py ROUGHNESS OUTPUT.txt [OUTPUT2.txt ...]
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_specular_occlusion_lut as lut  # noqa: E402


def main(argv):
    rough = float(argv[0])
    for path in argv[1:]:
        errs = []
        print("==", path)
        for line in open(path, encoding="utf-8"):
            if not line.startswith("SO "):
                continue
            _, nv, ao, ratio = line.split()
            nv, ao, ratio = float(nv), float(ao), float(ratio)
            nl, w = lut.lobe(nv, rough * rough)
            exact = lut.occlusion(nl, w, math.sqrt(1.0 - ao))
            errs.append(abs(ratio - exact))
            print("nv=%.2f ao=%.2f gpu=%.3f exact=%.3f" % (nv, ao, ratio, exact))
        print("mean abs err %.4f, max %.4f" % (sum(errs) / len(errs), max(errs)))


if __name__ == "__main__":
    main(sys.argv[1:])
