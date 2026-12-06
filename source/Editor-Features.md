# Editor Features

![The editor with the Modern Compact theme: the game runs in the split panel and the 3D editor follows it with the Live Runtime view](images/editor/split_live_subway.jpg)

*Scene: the Godot 4 Overgrown Subway demo (ivy assets by Jaanus Jaggo, CC BY-NC).*

## Modern Compact theme

The default theme for new editor settings: neutral charcoal surfaces, blue for interactive states, one-pixel outlines, six-pixel
corners and rounded popups. The UI font is **Atkinson Hyperlegible Next** (made for readability), with Inter as the fallback for
other scripts. A gray variant, **Modern Compact Gray**, is under Editor Settings > Interface > Theme.

## Split workspace

Show **two main panels at once**, for example the running Game and the 3D editor.

**Open it**
- Right-click a main screen tab (say Game), open the **Dock Position** grid and click the **right cell of the top centre**.
- Or drag a main screen tab onto an edge of the main screen. Left or right gives side by side. Top or bottom gives stacked.

**Use it**
- Each panel has its own tabs, so one can be Game and the other 3D, 2D or Script.
- Right-click a split dock for **Vertical Split** and **Swap Panels**. Drag the divider to resize.
- Each panel has a **maximize** button to focus on one view. Press it again to restore.
- To close the split, move the docks back to the main screen, or choose **Close** in the split dock's menu.
- The layout is saved with your editor layout.

The Game keeps all its features in the split panel: play, pause, next frame, speed, input capture, camera override and sizing.
The game stays a separate process, so a game crash does not take down the editor.

## Live Runtime view

Press the **Live** toggle in the 2D or 3D toolbar. The editor viewport now shows the **running game**: moving, spawned and removed
objects, while your editor camera stays free to fly around. Your edited scene is never changed.

Best combined with the split workspace: game on one side, a free camera looking at the same live world on the other. Great for
checking why something behaves oddly during play.

**Settings** (Editor Settings > Run > Live Runtime): `max_nodes` is the most game nodes the view shows (the game does not send more), and `update_rate` is how many times per second the game sends changes. Only nodes that moved, appeared, disappeared or changed visibility are sent. Lower values reduce the cost in both the game and the editor.

Both features are also proposed upstream in [godotengine/godot#125218](https://github.com/godotengine/godot/pull/125218).

## Get NVIDIA DLSS...

A menu bar button after Help. It explains each step, asks you to accept NVIDIA's license and confirm the download, checks the
SHA-256, installs the DLLs and offers a restart. See [[Getting Started]].

## Fracture with Blast

Right-click a `MeshInstance3D` (or a mesh file) and choose **Fracture with Blast...** to break it into pieces for
`PhysXDestructible3D`. See [[PhysX Physics]].

## Bake DDGI

Select a `DDGIVolume` and press **Bake DDGI** in the 3D toolbar. See [[DDGI Global Illumination]].

## Back up before the first open

The first time this build opens a project, the project manager warns that the project **can break** (it may no longer open in
official Godot) and offers **Open Anyway** or **Cancel**. **No backup is made for you.** Copy the whole project folder first. Once the project has been opened and saved with this build, it may not open correctly in official Godot.
