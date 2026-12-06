"""Adds links to the Diginaat Engine documentation site to the class reference.

The editor's help shows each class's <tutorials> links. The fork's own classes, and the stock classes the
fork extended, get a link to the page of the documentation site that explains them. Running it twice
changes nothing: a link that is already there is skipped.

  python devtools/docs/link_class_docs.py          # add the links
  python devtools/docs/link_class_docs.py --check  # list classes missing a link, exit 1 if any

The site is built from the Markdown on the gh-pages branch. Add a class here when you add one to the fork.
"""
import glob
import os
import re
import subprocess
import sys

ROOT = subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip()
os.chdir(ROOT)

SITE = "https://diginaat.github.io/godot/wiki/"
PREFIX = "Diginaat Engine docs: "

# Page file name (without .html) and the title shown in the editor.
P = {
    "ddgi": ("DDGI-Global-Illumination", "DDGI Global Illumination"),
    "refl": ("Reflections", "Reflections"),
    "large": ("Large-Worlds-and-GPU-Rendering", "Large Worlds and GPU Rendering"),
    "pt": ("Path-Tracing-and-DLSS", "Path Tracing and DLSS"),
    "color": ("Color-and-Tonemapping", "Color and Tonemapping"),
    "atmo": ("Atmosphere-and-Sky", "Atmosphere and Sky"),
    "light": ("Lighting-and-Materials", "Lighting and Materials"),
    "weather": ("Weather-and-Wind", "Weather and Wind"),
    "stream": ("Level-Streaming", "Level Streaming"),
    "editor": ("Editor-Features", "Editor Features"),
    "debug": ("Debugging-and-Profiling", "Debugging and Profiling"),
    "osc": ("OSC-GI", "OSC-GI"),
    "px_setup": ("PhysX-Setup-and-Settings", "PhysX: Setup and Settings"),
    "px_fluid": ("PhysX-Fluids-and-Granular", "PhysX: Fluids and Granular Materials"),
    "px_flow": ("PhysX-Smoke-and-Fire", "PhysX: Smoke, Fire and Dust (Flow)"),
    "px_cloth": ("PhysX-Cloth-and-Hair", "PhysX: Cloth, Soft Bodies and Hair"),
    "px_destr": ("PhysX-Destruction-and-Debris", "PhysX: Destruction and Debris"),
    "px_veh": ("PhysX-Vehicles", "PhysX: Vehicles"),
    "px_water": ("PhysX-Water-and-Boats", "PhysX: Water and Boats"),
    "px_fx": ("PhysX-Visual-Effects", "PhysX: Camera, Sky and Lighting Effects"),
}

LINKS = {
    # Fork classes in the core
    "DDGIVolume": ["ddgi", "refl"], "DDGIProbeData": ["ddgi"], "PlanarReflector3D": ["refl"],
    "GrassField3D": ["large", "weather"], "VoxelField3D": ["large"], "VoxelFieldData": ["large"],
    "VoxelProxyBuilder": ["large"], "MeshClusterData": ["large"],
    "RTProceduralInstance3D": ["pt"], "Streamline": ["pt"],
    # Stock classes the fork extended
    "Environment": ["pt", "ddgi", "color", "atmo"], "CameraAttributes": ["color"], "Light3D": ["light"],
    "MeshInstance3D": ["large"], "MultiMesh": ["large"], "ArrayMesh": ["large"],
    "Viewport": ["pt", "debug"], "Performance": ["debug"], "EditorSettings": ["editor"], "EditorDock": ["editor"],
    # Weather and wind
    **{c: ["weather"] for c in (
        "Weather", "WeatherProfile", "WeatherLibrary", "WeatherEffect", "WeatherLightingEffect", "WeatherSkyEffect",
        "WeatherSkyMaterial", "WeatherRainEffect", "WeatherHazeEffect", "WeatherMotesEffect",
        "WeatherLightningEffect", "WeatherSoundEffect", "WindServer", "WindZone3D", "WindReceiver3D")},
    # Level streaming
    "LevelStreamer3D": ["stream"], "LevelStreamCell3D": ["stream"],
    # PhysX
    "PhysX": ["px_setup"], "PhysXShaderOptimizer": ["px_setup"],
    "PhysXParticleFluid3D": ["px_fluid"], "PhysXGranular3D": ["px_fluid"],
    "PhysXFlow3D": ["px_flow"], "PhysXFlowEmitter3D": ["px_flow"], "PhysXFlowPointEmitter3D": ["px_flow"],
    "PhysXFlowRenderEffect": ["px_flow"],
    "PhysXCloth3D": ["px_cloth"], "PhysXSkinnedCloth3D": ["px_cloth"], "PhysXGroom3D": ["px_cloth"], "PhysXGroom": ["px_cloth"],
    "PhysXDestructible3D": ["px_destr"], "PhysXBlastAsset": ["px_destr"], "PhysXBlastAuthoring": ["px_destr"],
    "PhysXBlastFractureTask": ["px_destr"], "PhysXChunkEmitter3D": ["px_destr"],
    "PhysXVehicle3D": ["px_veh"], "PhysXMotorcycle3D": ["px_veh"], "PhysXTank3D": ["px_veh"], "PhysXVehicleWheel3D": ["px_veh"],
    "PhysXWaterSurface3D": ["px_water"], "PhysXBuoyancy3D": ["px_water"], "PhysXBoat3D": ["px_water"],
    "PhysXWaterWake3D": ["px_water"], "PhysXWaterSpray3D": ["px_water"],
    "PhysXLensDirt3D": ["px_fx"], "PhysXLensFlare3D": ["px_fx"], "PhysXLensFlareSettings": ["px_fx"],
    "PhysXLightShafts3D": ["px_fx"], "PhysXSkyAtmosphere3D": ["px_fx"], "PhysXMirror3D": ["px_fx"],
    "PXTGI3D": ["px_fx"], "PXTGIEmissionMeter": ["px_fx"],
}


def link_lines(cls):
    return [f'\t\t<link title="{PREFIX}{P[k][1]}">{SITE}{P[k][0]}.html</link>\n' for k in LINKS[cls]]


def main():
    check = "--check" in sys.argv
    files = {}
    for p in glob.glob("doc/classes/*.xml") + glob.glob("modules/*/doc_classes/*.xml"):
        files[os.path.basename(p)[:-4]] = p.replace("\\", "/")
    missing, changed = [], 0
    for cls in sorted(LINKS):
        if cls not in files:
            missing.append(f"{cls}: no class reference file (renamed or removed?)")
            continue
        path = files[cls]
        text = open(path, encoding="utf-8", newline="").read()
        lines = [l for l in link_lines(cls) if l.split(">")[1].split("<")[0] not in text]
        if check:
            if lines: missing.append(f"{cls}: missing {len(lines)} link(s)")
            continue
        if not lines:
            continue
        nl = "\r\n" if "\r\n" in text else "\n"
        add = "".join(l.replace("\n", nl) for l in lines)
        if re.search(r"<tutorials\s*/>", text):
            new = re.sub(r"<tutorials\s*/>", f"<tutorials>{nl}{add}\t</tutorials>", text, count=1)
        elif "</tutorials>" in text:
            new = re.sub(r"([ \t]*)</tutorials>", lambda m: add + m.group(1) + "</tutorials>", text, count=1)
        else:
            print(f"{cls}: no <tutorials> element, skipped")
            continue
        open(path, "w", encoding="utf-8", newline="").write(new)
        changed += 1
    for m in missing:
        print(m)
    if not check:
        print(f"updated {changed} class reference files")
    sys.exit(1 if missing else 0)


if __name__ == "__main__":
    main()
