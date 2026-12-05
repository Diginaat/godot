## Gameplay script: finds the MissionCar node and stops it after a few
## seconds, while the background traffic keeps moving.
extends Node3D

## Seconds before the mission car stops.
@export var stop_after := 3.0

var _elapsed := 0.0
var _stopped := false


func _process(delta: float) -> void:
	_elapsed += delta
	if not _stopped and _elapsed >= stop_after:
		var car: ECSEntity3D = get_node("Traffic/MissionCar")
		car.set_value(&"speed", 0.0)
		_stopped = true
		print("MissionCar stopped at ", car.global_position)
