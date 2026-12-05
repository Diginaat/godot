## Drives cars forward at their own speed and wraps them around the
## population's spawn box, so the traffic never runs out.
##
## The exported values are per-car component fields: every car starts with
## the values set in the Inspector, and a script can change one car's value
## (MissionCar stops by setting its speed to 0).
class_name TrafficMovement
extends ECSComponent

## Driving speed of each car, in meters per second.
@export var speed := 12.0
## Direction each car drives in; set from its spawn rotation (stored per
## car, not shown in the Inspector).
@export_storage var heading := Vector3.ZERO


func _spawned(batch: ECSBatch) -> void:
	# Each car drives the way its front (-Z) points when it spawns.
	var headings := PackedVector3Array()
	headings.resize(batch.get_size())
	for i in batch.get_size():
		headings[i] = -batch.get_transform(i).basis.z
	batch.write(&"heading", headings)


func _update(batch: ECSBatch, delta: float) -> void:
	# One call per batch: the loop runs over packed arrays, not nodes.
	var positions := batch.get_positions()
	var speeds: PackedFloat64Array = batch.read(&"speed")
	var headings: PackedVector3Array = batch.read(&"heading")
	var box := AABB()
	var population: Node = batch.get_population()
	if population is ECSPopulation3D:
		box = population.get_spawn_aabb()
	var lo := box.position
	var hi := box.end
	var size := box.size
	for i in positions.size():
		var p := positions[i] + headings[i] * speeds[i] * delta
		# Wrap around the spawn box on the ground plane.
		if size.x > 0.0:
			if p.x > hi.x:
				p.x -= size.x
			elif p.x < lo.x:
				p.x += size.x
		if size.z > 0.0:
			if p.z > hi.z:
				p.z -= size.z
			elif p.z < lo.z:
				p.z += size.z
		positions[i] = p
	batch.set_positions(positions)
