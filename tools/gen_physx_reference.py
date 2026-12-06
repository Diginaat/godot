#!/usr/bin/env python3
"""Write the full PhysX class reference into the PhysX topic pages.

Reads the module's own class reference (modules/godot_physx/doc_classes/*.xml) from a git checkout and
rewrites the block between the physx-reference markers at the bottom of each PhysX page in source/.

Usage: python3 tools/gen_physx_reference.py --repo /path/to/godot --ref origin/godot-diginaat-main
Then run build.py and commit.
"""
import argparse, re, subprocess, sys
from pathlib import Path
import xml.etree.ElementTree as ET

START, END = "<!-- physx-reference:start -->", "<!-- physx-reference:end -->"

PAGES = {  # page file -> classes, in the order they are shown
 "PhysX-Setup-and-Settings.md": ["PhysX", "PhysXShaderOptimizer"],
 "PhysX-Fluids-and-Granular.md": ["PhysXParticleFluid3D", "PhysXGranular3D"],
 "PhysX-Smoke-and-Fire.md": ["PhysXFlow3D", "PhysXFlowEmitter3D", "PhysXFlowPointEmitter3D", "PhysXFlowRenderEffect"],
 "PhysX-Cloth-and-Hair.md": ["PhysXCloth3D", "PhysXSkinnedCloth3D", "PhysXGroom3D", "PhysXGroom"],
 "PhysX-Destruction-and-Debris.md": ["PhysXDestructible3D", "PhysXBlastAsset", "PhysXBlastAuthoring", "PhysXBlastFractureTask", "PhysXChunkEmitter3D"],
 "PhysX-Vehicles.md": ["PhysXVehicle3D", "PhysXMotorcycle3D", "PhysXTank3D", "PhysXVehicleWheel3D"],
 "PhysX-Water-and-Boats.md": ["PhysXWaterSurface3D", "PhysXBuoyancy3D", "PhysXBoat3D", "PhysXWaterWake3D", "PhysXWaterSpray3D"],
 "PhysX-Visual-Effects.md": ["PhysXLensDirt3D", "PhysXLensFlare3D", "PhysXLensFlareSettings", "PhysXLightShafts3D",
                              "PhysXSkyAtmosphere3D", "PhysXMirror3D", "PXTGI3D", "PXTGIEmissionMeter"],
}

def git(repo, *a):
    return subprocess.run(["git", "-C", repo, *a], capture_output=True, text=True, check=True).stdout

def clean(t):
    t = t or ""
    t = re.sub(r"\[codeblock[^\]]*\].*?\[/codeblock\]", "", t, flags=re.S)
    t = re.sub(r"\[url=[^\]]*\](.*?)\[/url\]", r"\1", t)
    t = re.sub(r"\[(?:member|method|signal|constant|enum|param|theme_item|annotation) ([^\]]+)\]", r"`\1`", t)
    t = re.sub(r"\[code\](.*?)\[/code\]", r"`\1`", t, flags=re.S)
    t = re.sub(r"\[/?b\]", "**", t)
    t = re.sub(r"\[/?i\]", "*", t)
    t = re.sub(r"\[/?(?:br|lb|rb)\]", " ", t)
    t = re.sub(r"\[([A-Za-z0-9_.]+)\]", r"`\1`", t)
    t = re.sub(r"\s+", " ", t).strip()
    return t.replace("|", "\\|")

def short(t, limit):
    t = clean(t)
    if len(t) <= limit: return t
    cut = t[:limit]
    m = max(cut.rfind(". "), cut.rfind("; "))
    return (cut[:m + 1] if m > limit * 0.5 else cut.rsplit(" ", 1)[0] + "...").strip()

def sig(m):
    ret = m.find("return"); rt = ret.get("type") if ret is not None else "void"
    ps = []
    for p in sorted(m.findall("param"), key=lambda p: int(p.get("index", 0))):
        s = f"{p.get('name')}: {p.get('type')}"
        if p.get("default") is not None: s += f" = {p.get('default')}"
        ps.append(s)
    q = "static " if "static" in (m.get("qualifiers") or "") else ""
    return f"`{q}{m.get('name')}({', '.join(ps)}) -> {rt}`".replace("|", "\\|")

def block(r):
    name = r.get("name"); inh = r.get("inherits")
    brief = short((r.find("brief_description").text if r.find("brief_description") is not None else ""), 300)
    desc_el = r.find("description"); desc = desc_el.text if desc_el is not None else ""
    exp = "experimental" in (clean(desc) + brief).lower() and "Experimental" in (desc or "")
    out = [f"### `{name}`" + (" (experimental)" if exp else ""), ""]
    meta = (f"Inherits `{inh}`. " if inh else "") + brief
    out += [meta.strip(), ""]
    d = short(desc, 900)
    if d and d != brief: out += [d, ""]
    members = list(r.iter("member"))
    if members:
        out += ["| Property | Type | Default | What it does |", "| --- | --- | --- | --- |"]
        for m in members:
            dv = m.get("default"); dv = f"`{dv}`" if dv not in (None, "") else ""
            ty = m.get("enum") or m.get("type") or ""
            out.append(f"| `{m.get('name')}` | `{ty}` | {dv.replace('|', chr(92) + '|')} | {short(m.text, 240)} |")
        out.append("")
    methods = list(r.iter("method"))
    if methods:
        out += ["| Method | What it does |", "| --- | --- |"]
        for m in methods:
            d = m.find("description")
            out.append(f"| {sig(m)} | {short(d.text if d is not None else '', 240)} |")
        out.append("")
    sigs = list(r.iter("signal"))
    if sigs:
        out += ["| Signal | When it fires |", "| --- | --- |"]
        for s in sigs:
            ps = ", ".join(f"{p.get('name')}: {p.get('type')}" for p in s.findall("param"))
            d = s.find("description")
            out.append(f"| `{s.get('name')}({ps})` | {short(d.text if d is not None else '', 200)} |")
        out.append("")
    consts = list(r.iter("constant"))
    if consts:
        out += ["| Constant | Value | Meaning |", "| --- | --- | --- |"]
        for c in consts:
            out.append(f"| `{c.get('name')}` | {c.get('value')} | {short(c.text, 200)} |")
        out.append("")
    return "\n".join(out)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", required=True); ap.add_argument("--ref", default="origin/godot-diginaat-main")
    ap.add_argument("--source", default=str(Path(__file__).resolve().parent.parent / "source"))
    a = ap.parse_args()
    files = git(a.repo, "ls-tree", "--name-only", a.ref, "modules/godot_physx/doc_classes/").split()
    classes = {}
    for f in files:
        if f.endswith(".xml"):
            r = ET.fromstring(git(a.repo, "show", f"{a.ref}:{f}")); classes[r.get("name")] = r
    used = set()
    for page, names in PAGES.items():
        parts = [START, "", "## Full reference", "",
                 "Every property, method, signal and constant of the classes on this page, condensed from the PhysX module's own class reference "
                 "(press F1 in the editor and search a class name for the complete text). The module and its class reference are by Wild Ox Studios (MIT license). "
                 "Defaults are shown as the editor shows them.", ""]
        for n in names:
            if n in classes: parts += [block(classes[n])]; used.add(n)
        parts += [END, ""]
        p = Path(a.source) / page; s = p.read_text()
        if START in s: s = s[:s.index(START)].rstrip() + "\n\n"
        else: s = s.rstrip() + "\n\n"
        p.write_text(s + "\n".join(parts))
    rest = sorted(n for n in classes if n not in used)
    print("covered", len(used), "classes; not placed (internal test helpers):", ", ".join(rest))

if __name__ == "__main__":
    main()
