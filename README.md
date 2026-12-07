# Godot fork Diginaat documentation site

This branch (`gh-pages`) is the published site at https://diginaat.github.io/godot/.

- `source/` holds the Markdown pages, `_Sidebar.md` and the images. Edit these.
- `build.py` turns `source/` into the site (`index.html`, `wiki/`, `images/`, `style.css`, `search.json`).

To update the site:

```
pip install markdown-it-py
python3 build.py
git add -A && git commit -m "Update the docs" && git push
```

`build.py` only replaces the files it generates. Your sources are never deleted.

## Refreshing the PhysX reference

The **Full reference** block at the bottom of each PhysX page is generated from the module's own class reference. After the PhysX module changes, run:

```
python3 tools/gen_physx_reference.py --repo /path/to/godot-checkout --ref origin/godot-diginaat-main
python3 build.py
```

Only the text between the `physx-reference` markers is rewritten. Everything above it is hand-written and is kept.
