#!/usr/bin/env python3
"""Build the Diginaat Engine site from the Markdown in source/.

Usage: pip install markdown-it-py; python3 build.py
Edit the pages in source/, run this, then commit. Only the generated files listed in GENERATED are replaced.
"""
import json, re, shutil, html
from pathlib import Path
from markdown_it import MarkdownIt

HERE = Path(__file__).resolve().parent
SRC = HERE / "source"   # Markdown pages, _Sidebar.md and images/
OUT = HERE            # the site is written next to the sources, ready to serve
IMG = SRC / "images"
GENERATED = ["wiki", "images", "index.html", "style.css", "search.json", ".nojekyll"]
NAME = "Diginaat Engine"
REPO = "https://github.com/Diginaat/godot"

md = MarkdownIt("commonmark").enable("table")

def slug(title): return title.strip().replace(" ", "-")

def wikilinks(text):
    def r(m):
        target, _, label = m.group(1).partition("|")
        return f"[{label or target}]({slug(target)}.html)"
    return re.sub(r"\[\[([^\]]+)\]\]", r, text)

CSS = """
:root{--bg:#0f1218;--panel:#161b24;--line:#262d3a;--text:#d9dee8;--dim:#8d97a8;--acc:#5aa2ff;--acc2:#7ee0c3}
@media(prefers-color-scheme:light){:root{--bg:#f7f8fa;--panel:#fff;--line:#e1e5ec;--text:#1d2430;--dim:#5b6676;--acc:#1b63d6;--acc2:#0f8a6a}}
*{box-sizing:border-box}html{scroll-behavior:smooth}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.65 system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
a{color:var(--acc);text-decoration:none}a:hover{text-decoration:underline}
header.top{position:sticky;top:0;z-index:5;display:flex;gap:16px;align-items:center;padding:10px 20px;background:var(--panel);border-bottom:1px solid var(--line)}
header.top .brand{display:flex;align-items:center;gap:10px;font-weight:700;color:var(--text);font-size:17px}header.top .brand b{color:var(--acc)}
header.top nav{margin-left:auto;display:flex;gap:16px;font-size:14px}
#q{background:var(--bg);color:var(--text);border:1px solid var(--line);border-radius:8px;padding:7px 11px;width:230px;font-size:14px}
#res{position:absolute;top:50px;left:140px;width:420px;max-height:60vh;overflow:auto;background:var(--panel);border:1px solid var(--line);border-radius:10px;display:none;box-shadow:0 12px 40px #0006}
#res a{display:block;padding:9px 14px;border-bottom:1px solid var(--line);color:var(--text)}#res small{color:var(--dim);display:block}
.warn{background:#e8a33d22;border-bottom:1px solid #e8a33d66;color:var(--text);text-align:center;padding:9px 16px;font-size:14px}.warn a{margin-left:6px}
.layout{display:flex;max-width:1200px;margin:0 auto}
aside{width:250px;flex:none;padding:24px 16px;position:sticky;top:51px;height:calc(100vh - 51px);overflow:auto;font-size:14.5px}
aside p{margin:14px 0 4px;color:var(--dim);font-size:12px;text-transform:uppercase;letter-spacing:.06em}
aside a{display:block;padding:3px 8px;border-radius:6px;color:var(--text)}aside a:hover{background:var(--panel);text-decoration:none}
aside a.on{background:var(--panel);color:var(--acc);font-weight:600}
main{flex:1;min-width:0;padding:28px 36px 80px}
main h1{font-size:2rem;margin-top:0}main h2{margin-top:2.2em;border-bottom:1px solid var(--line);padding-bottom:6px}
main blockquote{margin:1em 0;padding:.6em 1.1em;border-left:4px solid var(--acc);background:var(--panel);border-radius:0 8px 8px 0}
table{border-collapse:collapse;display:block;overflow:auto;margin:1em 0}th,td{border:1px solid var(--line);padding:7px 12px;text-align:left;vertical-align:top}th{background:var(--panel)}
code{background:var(--panel);padding:2px 6px;border-radius:5px;font-size:.9em}
pre{background:var(--panel);border:1px solid var(--line);padding:14px;border-radius:10px;overflow:auto}pre code{background:none;padding:0}
footer{border-top:1px solid var(--line);padding:22px;text-align:center;color:var(--dim);font-size:13px}
@media(max-width:800px){aside{display:none}main{padding:20px}#res{left:10px;width:calc(100% - 20px)}}
/* landing */
.hero{max-width:980px;margin:0 auto;padding:90px 24px 50px;text-align:center}
.hero .logo{width:min(560px,100%);height:auto;border-radius:18px;box-shadow:0 14px 44px #0008;margin-bottom:22px}
.brand img{height:34px;width:auto}
@media(prefers-color-scheme:light){.brand img{filter:invert(1)}}
.sr{position:absolute;width:1px;height:1px;overflow:hidden;clip:rect(0 0 0 0)}
.hero h1{font-size:clamp(2.4rem,6vw,4rem);margin:0;letter-spacing:-.02em}
.hero h1 span{background:linear-gradient(90deg,var(--acc),var(--acc2));-webkit-background-clip:text;background-clip:text;color:transparent}
.hero p{font-size:1.2rem;color:var(--dim);max-width:680px;margin:18px auto}
.hero .made{font-size:.82rem;color:var(--dim);margin:-6px auto 22px;max-width:640px;line-height:1.5}
.btn{display:inline-block;margin:6px;padding:11px 22px;border-radius:10px;font-weight:600;border:1px solid var(--line);color:var(--text)}
.btn.p{background:var(--acc);color:#fff;border-color:var(--acc)}.btn:hover{text-decoration:none;filter:brightness(1.1)}
.grid{max-width:1080px;margin:10px auto 40px;padding:0 24px;display:grid;grid-template-columns:repeat(auto-fit,minmax(290px,1fr));gap:16px}
.card{background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:20px}.card h3{margin:0 0 6px}.card p{margin:0;color:var(--dim);font-size:.95rem}
.card a.more{display:inline-block;margin-top:10px;font-size:.9rem}
.tag{font-size:11px;background:#e8a33d33;color:#e8a33d;padding:2px 8px;border-radius:99px;margin-left:6px;vertical-align:middle}
.shot{max-width:1080px;margin:0 auto 50px;padding:0 24px}.shot img{width:100%;border-radius:14px;border:1px solid var(--line);box-shadow:0 20px 60px #0007}.shot figcaption{color:var(--dim);font-size:.85rem;text-align:center;margin-top:10px}
.pair{max-width:1080px;margin:0 auto 20px;padding:0 24px;display:grid;grid-template-columns:1fr 1fr;gap:14px}.pair figure{margin:0;position:relative}.pair img{width:100%;border-radius:12px;border:1px solid var(--line);display:block}.pair b{position:absolute;left:12px;top:10px;background:#000a;color:#fff;font-size:12px;padding:3px 10px;border-radius:99px}
.credit{max-width:900px;margin:0 auto 50px;padding:0 24px}.credit .card{display:flex;gap:20px;align-items:center}.credit img{width:96px;height:96px;border-radius:14px;flex:none}.credit .mono{width:96px;height:96px;border-radius:14px;flex:none;display:flex;align-items:center;justify-content:center;background:var(--bg);border:1px solid var(--line);font-size:1.9rem;font-weight:700;letter-spacing:.04em;color:var(--acc)}
.credit h3{margin:0 0 6px}.credit p{margin:0 0 8px;color:var(--text)}.credit .attr{font-size:.78rem;color:var(--dim);margin:6px 0 0}.credit .attr a{margin:0}
.credit .links a{margin-right:14px;font-size:.92rem}
@media(max-width:600px){.credit .card{flex-direction:column;text-align:center}}
.stats{max-width:900px;margin:0 auto 40px;display:flex;flex-wrap:wrap;justify-content:center;gap:34px;padding:0 24px}
.stats div{text-align:center}.stats b{display:block;font-size:2rem;color:var(--acc)}.stats span{color:var(--dim);font-size:.9rem}
h2.c{text-align:center;margin:50px 0 20px;font-size:1.7rem}
"""

SEARCH_JS = """
const idx=[];fetch(ROOT+'search.json').then(r=>r.json()).then(d=>{idx.push(...d)});
const q=document.getElementById('q'),res=document.getElementById('res');
q.addEventListener('input',()=>{const s=q.value.trim().toLowerCase();if(s.length<2){res.style.display='none';return}
const hits=idx.map(p=>({p,i:p.text.toLowerCase().indexOf(s),t:p.title.toLowerCase().includes(s)})).filter(x=>x.i>=0||x.t)
.sort((a,b)=>b.t-a.t).slice(0,8);
res.innerHTML=hits.map(h=>`<a href="${ROOT}wiki/${h.p.url}"><b>${h.p.title}</b><small>${h.i>=0?'…'+h.p.text.slice(Math.max(0,h.i-40),h.i+90).replace(/</g,'&lt;')+'…':''}</small></a>`).join('')||'<a>No results</a>';
res.style.display='block'});
document.addEventListener('click',e=>{if(!res.contains(e.target)&&e.target!==q)res.style.display='none'});
"""

def head(title, root):
    return f"""<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>{html.escape(title)}</title><meta name="description" content="{NAME}: a community fork of Godot Engine with DDGI, a path tracer, DLSS, PhysX 5, GPU-driven rendering and weather.">
<link rel="icon" type="image/png" href="{root}images/logo/favicon.png"><link rel="stylesheet" href="{root}style.css"></head><body>
<header class="top"><a class="brand" href="{root}index.html"><img src="{root}images/logo/diginaat-engine-logo-white-transparent.png" alt="Diginaat Engine"></a>
<input id="q" placeholder="Search the docs…" autocomplete="off"><div id="res"></div>
<nav><a href="{root}wiki/Home.html">Docs</a><a href="{root}wiki/Getting-Started.html">Get started</a><a href="{REPO}/releases">Download</a><a href="{REPO}/blob/godot-diginaat-main/THIRD_PARTY_LICENSES.md">Licenses</a><a href="{REPO}">GitHub</a></nav></header>
<div class="warn"><b>Back up your project first.</b> Opening a project with this engine can break it, and it may not work in official Godot afterwards. <a href="{root}wiki/Getting-Started.html">Read more</a></div>"""

def foot(root):
    return f"""<footer>{NAME} is an independent community fork of Godot Engine, meant as a base to fork and build on. Not affiliated with or endorsed by the Godot Foundation or NVIDIA.
"Godot" is a trademark of the Godot Foundation. "NVIDIA", "DLSS", "RTX" and "PhysX" are trademarks of NVIDIA Corporation, used only to describe compatibility.
Code is MIT licensed; see <a href="{REPO}/blob/godot-diginaat-main/THIRD_PARTY_LICENSES.md">third-party licenses</a>.</footer>
<script>const ROOT="{root}";{SEARCH_JS}</script></body></html>"""

def sidebar(current):
    text = wikilinks((SRC / "_Sidebar.md").read_text())
    out, cur = [], f"{current}.html"
    for line in text.splitlines():
        if m := re.match(r"\*\*(.+)\*\*$", line):
            t = m.group(1)
            if t.startswith("["):
                out.append(md.renderInline(t).replace("<a ", "<a class=\"home\" ", 1))
            else:
                out.append(f"<p>{t}</p>")
        elif m := re.match(r"- (\[.+?\]\(.+?\))(.*)", line):
            a = md.renderInline(m.group(1))
            extra = m.group(2)
            if f'href="{cur}"' in a: a = a.replace("<a ", '<a class="on" ', 1)
            if "experimental" in extra: a = a.replace("</a>", ' <span class="tag">exp</span></a>')
            out.append(a)
    return "<aside>" + "\n".join(out) + "</aside>"

def build():
    for name in GENERATED:
        p = OUT / name
        if p.is_dir(): shutil.rmtree(p)
        elif p.exists(): p.unlink()
    (OUT / "wiki").mkdir(parents=True)
    (OUT / "style.css").write_text(CSS)
    (OUT / ".nojekyll").write_text("")
    shutil.copytree(IMG, OUT / "images")
    index = []
    for f in sorted(SRC.glob("*.md")):
        if f.name.startswith("_"): continue
        raw = f.read_text()
        title = re.search(r"^# (.+)$", raw, re.M).group(1)
        body = md.render(wikilinks(raw).replace("](images/", "](../images/").replace('src="images/', 'src="../images/'))
        plain = re.sub(r"[#>*`|\[\]()_-]+", " ", raw)
        index.append({"title": title, "url": f.stem + ".html", "text": re.sub(r"\s+", " ", plain)})
        page = head(f"{title} · {NAME}", "../") + f'<div class="layout">{sidebar(f.stem)}<main>{body}</main></div>' + foot("../")
        (OUT / "wiki" / f"{f.stem}.html").write_text(page)
    (OUT / "search.json").write_text(json.dumps(index))
    (OUT / "index.html").write_text(landing())
    print(f"built {len(index)} pages -> {OUT}")

CARDS = [
 ("Ray traced lighting","DDGI gives games ray traced bounce light. A path tracer with DLSS Ray Reconstruction gives reference-quality images.","DDGI-Global-Illumination","Learn DDGI",""),
 ("Mirrors and reflections","Exact planar reflections, a live mirror pass, and automatic reflections when you add a DDGI volume.","Reflections","Learn reflections",""),
 ("Physical lighting","Sized lights, energy-correct materials, contact shadows from every light, ACES and piecewise tonemappers.","Lighting-and-Materials","Learn lighting",""),
 ("Sky and atmosphere","A planet-scale atmosphere with sunsets, aerial haze and histogram auto exposure.","Atmosphere-and-Sky","Learn the sky",""),
 ("Huge worlds, fast","GPU-driven instances, GPU culling and a faster scene tree. Up to 6x faster frames in big scenes.","Large-Worlds-and-GPU-Rendering","Learn big worlds",""),
 ("Weather and wind","One world wind plus a weather node: sky, rain, wet surfaces, fog, lightning and sound.","Weather-and-Wind","Learn weather",""),
 ("PhysX 5 physics","GPU rigid bodies, fluids, cloth, destruction, vehicles and water.","PhysX-Physics","Learn PhysX",""),
 ("A better editor","Modern theme, split workspace, and a Live view that follows your running game.","Editor-Features","Learn the editor",""),
 ("Level streaming","Load and unload parts of a level around the player, with state that survives. Still new.","Level-Streaming","Learn streaming","Experimental"),
 ("OSC-GI","A probe-free global illumination stored on surfaces. Still in development.","OSC-GI","Read more","Experimental"),
]

def landing():
    cards = "".join(f'<div class="card"><h3>{t}{f"<span class=tag>{tag}</span>" if tag else ""}</h3><p>{d}</p><a class="more" href="wiki/{p}.html">{l} →</a></div>' for t,d,p,l,tag in CARDS)
    return head(f"{NAME}: ray traced, GPU-driven, physics-rich", "") + f"""
<section class="hero"><img class="logo" src="images/logo/diginaat-engine-logo-black.png" alt="Diginaat Engine logo"><h1 class="sr">Diginaat Engine</h1>
<p>A community fork of Godot Engine with DDGI, a path tracer, NVIDIA DLSS, PhysX 5, a GPU-driven renderer for big worlds, native weather and a sharper editor.</p>
<p class="made">Disclaimer: made in Vibe Code Paradise. I cannot support everyone, so I want developers to fork this, use it as a base to start from, and fix bugs and keep developing it themselves.</p>
<a class="btn p" href="{REPO}/releases">Download</a><a class="btn" href="wiki/Getting-Started.html">Get started</a><a class="btn" href="wiki/What-Is-Different.html">What is different?</a></section>
<figure class="shot"><img src="images/editor/split_live_subway.jpg" alt="The Diginaat Engine editor: the game runs in the split panel while the 3D editor follows it with the Live Runtime view"><figcaption>The editor: the Modern Compact theme, the game in the split workspace, and the 3D editor following it with the Live Runtime view. Scene: the Godot 4 Overgrown Subway demo (ivy assets by Jaanus Jaggo, CC BY-NC).</figcaption></figure>
<div class="stats"><div><b>6x</b><span>faster frames in a 200k-node city</span></div><div><b>10.7x</b><span>faster scene instancing</span></div><div><b>86%</b><span>fewer shader variants (120-material test)</span></div><div><b>MIT</b><span>licensed code</span></div></div>
<h2 class="c">See the difference</h2>
<div class="pair"><figure><img src="images/ddgi/station_off.jpg" alt="Train station without global illumination"><b>No GI</b></figure><figure><img src="images/ddgi/station_ddgi.jpg" alt="Train station with DDGI"><b>DDGI</b></figure></div>
<div class="pair"><figure><img src="images/ddgi/interior_off.jpg" alt="House lit through one window, no GI"><b>No GI</b></figure><figure><img src="images/ddgi/interior_ddgi.jpg" alt="House lit through one window, DDGI"><b>DDGI</b></figure></div>
<figure class="shot"><img src="images/benchmarks/stock-compare.png" alt="Stock Godot against Diginaat Engine benchmark chart"><figcaption>Stock Godot 4.7.2 against this fork, same scenes, RTX 5070, 1280x720.</figcaption></figure>
<h2 class="c">What you get</h2><div class="grid">{cards}</div>
<h2 class="c">Built on great work</h2>
<div class="credit"><div class="card"><img src="images/credits/godot-icon.svg" alt="Godot Engine logo"><div><h3>Godot Engine</h3><p>Diginaat Engine is a fork of Godot Engine, the free and open source game engine made by the Godot Foundation and hundreds of contributors. The engine itself, its renderer, editor and tools are theirs, and this fork keeps merging their latest work.</p>
<div class="links"><a href="https://godotengine.org">godotengine.org</a><a href="https://github.com/godotengine/godot">Source on GitHub</a><a href="https://docs.godotengine.org">Documentation</a></div>
<p class="attr">Godot logo &copy; 2017 Andrea Calabr&oacute;, <a href="https://creativecommons.org/licenses/by/4.0/">CC BY 4.0</a>. "Godot" is a trademark of the Godot Foundation.</p><div></div></div></div>
<div class="card" style="margin-top:16px"><img src="images/credits/wild-ox-studios.jpg" alt="Wild Ox Studios logo"><div><h3>PhysX module by Wild Ox Studios</h3><p>The PhysX 5 module is made by Wild Ox Studios (uno1982 on GitHub). This fork only vendors and adapts it. All the PhysX work is theirs.</p>
<div class="links"><a href="https://www.youtube.com/@WildOxStudios">YouTube</a><a href="https://github.com/uno1982/godot/tree/feature/physx5-module">Module source</a><a href="https://github.com/uno1982/godot-physx-example">Example project</a><a href="https://github.com/uno1982">uno1982</a></div></div></div>
<div class="card" style="margin-top:16px"><div class="mono" style="color:#76b900">RTX</div><div><h3>NVIDIA RTX branch: DLSS and the path tracer</h3><p>The real-time <b>path tracer</b>, <b>DLSS</b> Super Resolution and <b>Ray Reconstruction</b>, NVIDIA Reflex and Nsight Aftermath crash dumps come from NVIDIA's RTX fork of Godot (<code>nvidia-pt-dlss</code>), built on the NVIDIA Streamline SDK. This fork merges it and adds to the path tracer.</p>
<div class="links"><a href="https://github.com/NVIDIA-RTX/godot">NVIDIA-RTX/godot</a><a href="https://github.com/NVIDIA-RTX/godot/tree/nvidia-pt-dlss">nvidia-pt-dlss branch</a><a href="https://github.com/NVIDIA-RTX/Streamline">Streamline SDK</a><a href="https://developer.nvidia.com/rtx/streamline">Streamline page</a></div></div></div>
<div class="card" style="margin-top:16px"><div class="mono">SM</div><div><h3>Snesmocha</h3><p>Thank you to Snesmocha (mocha) for all the help with the core optimization of this fork, including the GPU and core engine improvements.</p><div class="links"><a href="https://github.com/Snesmocha">GitHub: Snesmocha</a></div></div></div></div>
<h2 class="c">Fork it and make it yours</h2><div class="grid" style="grid-template-columns:1fr"><div class="card" style="border-color:#5aa2ff88"><h3>A base for you to build on</h3><p>I will not be able to support all the people who use this, so I want developers to <b>fork it and take it as their own base</b>. It is a good place to start from: ray traced lighting, a path tracer, GPU-driven rendering, PhysX and weather already work together on top of a recent Godot. Fix the bugs you find, add what you need, and keep developing it yourself. Bug reports and pull requests are welcome, but I cannot promise answers or fixes.</p><p style="margin-top:10px"><a class="more" href="{REPO}/fork">Fork it on GitHub →</a> <a class="more" href="wiki/Maintainers-Guide.html" style="margin-left:14px">How to keep a fork up to date →</a></p></div></div>
<h2 class="c">Before you start</h2><div class="grid" style="grid-template-columns:1fr"></div>
<h2 class="c">Start in one minute</h2><div class="grid" style="grid-template-columns:1fr"><div class="card"><p>Download the editor from the releases page, create a project (it uses <b>Vulkan</b> by default), add a <code>WorldEnvironment</code> and a <code>DDGIVolume</code>, and your room has ray traced bounce light. Then explore the docs to turn on the rest.</p></div></div>
""" + foot("")

if __name__ == "__main__": build()
