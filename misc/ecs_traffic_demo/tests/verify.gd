## Headless acceptance check for the ECS traffic demo (milestone 1 journey).
## Run: godot --headless --fixed-fps 60 --path misc/ecs_traffic_demo -s tests/verify.gd
## Prints "ECS DEMO OK" and exits 0 when every check passes.
extends SceneTree

var _frame := 0
var _failures := 0
var _traffic: ECSPopulation3D
var _mission: ECSEntity3D
var _sample: PackedInt64Array
var _start_positions: Array[Vector3] = []
var _mission_stop_position := Vector3.ZERO


func _initialize() -> void:
	change_scene_to_file("res://main.tscn")


func _check(ok: bool, what: String) -> void:
	if ok:
		print("PASS ", what)
	else:
		_failures += 1
		printerr("FAIL ", what)


func _positions(entities: PackedInt64Array) -> Array[Vector3]:
	var world := _traffic.get_world()
	var out: Array[Vector3] = []
	for e in entities:
		out.append(world.get_entity_transform(e).origin)
	return out


func _process(_delta: float) -> bool:
	_frame += 1
	if _frame == 2:
		_traffic = current_scene.get_node("Traffic")
		_mission = current_scene.get_node("Traffic/MissionCar")
		_check(_traffic.entity_count == 2000, "population spawns its count (%d)" % _traffic.entity_count)
		_check(_traffic.get_world().get_entity_count() == 2001, "world holds traffic plus the mission car")
		_check(_mission.is_bound(), "MissionCar is bound to an entity")
		_check(is_equal_approx(_mission.get_value(&"speed"), 12.0), "entity speed defaults to the Inspector value")
		_check(get_node_count() < 20, "the scene tree stays small (%d nodes)" % get_node_count())
		_sample = _traffic.get_entities().slice(0, 16)
		_start_positions = _positions(_sample)
	elif _frame == 60:
		var now := _positions(_sample)
		var moved := 0
		for i in now.size():
			if now[i].distance_to(_start_positions[i]) > 1.0:
				moved += 1
		_check(moved == now.size(), "traffic moves (%d/%d sampled cars)" % [moved, now.size()])
	elif _frame == 200:
		# mission.gd stops the car after 3 s (180 frames at 60 FPS).
		_check(is_zero_approx(_mission.get_value(&"speed")), "the script stopped MissionCar")
		_mission_stop_position = _mission.global_position
		_start_positions = _positions(_sample)
	elif _frame == 260:
		_check(_mission.global_position.distance_to(_mission_stop_position) < 0.01, "MissionCar stays stopped")
		var now := _positions(_sample)
		_check(now[0].distance_to(_start_positions[0]) > 1.0, "traffic keeps moving after the stop")
		print("ECS DEMO OK" if _failures == 0 else "ECS DEMO FAILED (%d)" % _failures)
		quit(0 if _failures == 0 else 1)
	return false
