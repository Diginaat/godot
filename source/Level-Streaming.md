# Level Streaming (experimental)

> **Experimental.** Level streaming works, but it is new. Its nodes, properties and behavior may change, and it has had less testing
> than the core features. Try it on a copy of your project and report problems.

`modules/level_streaming` adds two nodes for loading and unloading parts of a 3D level around the player.
It is opt-in: a project without a `LevelStreamer3D` does no extra work.

- **`LevelStreamer3D`** streams the cells below it around a target node.
- **`LevelStreamCell3D`** is one streamed part of the level. It holds an ordinary `.tscn`, a box, preload and unload distances,
  an ID and its neighbors.

## When to use it

Open worlds, city blocks, and levels with interiors that do not fit in memory at once. For a small level, you do not need it.

## Setup in 4 steps

1. Make each part of the level a normal scene (a street block, a shop). Center it on its origin.
2. Add a `LevelStreamer3D`. Set **Target Path** to the player or vehicle. Empty means the current camera.
3. Under it, add a `LevelStreamCell3D` per part and set:
   - **Scene Path**: the part's `.tscn`.
   - **Size**: the part's box (the gizmo shows it).
   - **Preload Distance** and **Unload Distance**: load when the target is within preload distance of the box, unload past the
     unload distance. Keep unload larger.
   - **Neighbors**: cells that load whenever the target is inside this one. Great for the room behind a door.
   - **Cell ID**: set from the node name. Do not change it after saving, because saved state is keyed by it.
4. Run the game. In the editor, every cell's scene shows for layout, but the preview is never saved.

The editor warns about: a cell outside a streamer, missing or duplicate ID, missing scene, unload smaller than preload, empty box,
unknown neighbor and a missing target.

## Keep state when a cell unloads

A node in a cell keeps its state across unload and reload if it is in the group `level_stream_persistent` and defines two methods:

```gdscript
extends AnimatableBody3D

@export var open := false

func _save_stream_state() -> Variant:
	return {"open": open}

func _load_stream_state(state: Variant) -> void:
	open = state.get("open", false)
```

`_load_stream_state()` runs before the node enters the tree, so `_ready()` sees the restored state. For save games use
`get_cell_state_data()` and `set_cell_state_data()`.

## Teleporting safely

A cell is **active** when its content enters the tree and **ready** after `ready_physics_frames` physics frames (default 2),
when its bodies and navigation exist. To teleport without falling through the floor:

```gdscript
streamer.prefetch_position(destination)
await streamer.destination_ready
player.global_position = destination
streamer.clear_prefetch()
```

If a scene fails to load, `cell_failed` is emitted and it retries after `retry_delay`.

## Exporting

Cells' scenes are only named by path, so Godot would not normally include them when you export selected scenes. The fork adds a
hook, `EditorExportPlugin::get_runtime_dependencies()`, so they export anyway. They still load only when needed.
