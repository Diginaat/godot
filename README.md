# Diginaat Engine site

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
