# PhysX: Ragdolls and Joints

## Active ragdolls

A **ragdoll** is a character that falls limp. An **active ragdoll** keeps its joints strong enough to follow an animation, so it can stumble, get hit and still try to
move. Godot's joint API has no room for the drives an active ragdoll needs, so the **`PhysX` singleton** adds them.

Each call takes a joint's RID (`Joint3D.get_rid()`, or `PhysX.physical_bone_get_joint(bone)` for a `PhysicalBone3D`) and works on pin, hinge, cone twist and
Generic6DOF joints.

| Call | What it does |
| --- | --- |
| `joint_set_slerp_drive(joint, enabled, stiffness, damping, torque_limit)` | One spring that turns a body toward the drive target's rotation, all three angles at once |
| `joint_set_drive_acceleration(joint, enabled)` | Gains are accelerations, so the same numbers drive a light and a heavy bone alike |
| `joint_set_linear_spring_force_limit(...)`, `joint_set_angular_spring_torque_limit(...)` | The most force or torque a spring may use, so a stiff spring cannot snap a body apart |
| `joint_set_drive_target(joint, target, delta)` | The pose the drives pull toward. Cheap enough for every bone every frame |
| `joint_set_drive_target_from_poses(joint, pose_a, pose_b, delta)` | The target that puts body A at `pose_a` and body B at `pose_b`, with no need to know the joint's frames |
| `physical_bone_get_joint(bone)` | The joint between a `PhysicalBone3D` and its parent |

### Make a ragdoll follow an animation

Drive each bone toward the pose of an animated copy of the skeleton:

```gdscript
func _physics_process(delta: float) -> void:
	for bone: PhysicalBone3D in bones:
		var joint := PhysX.physical_bone_get_joint(bone)
		if joint.is_valid():
			var parent: PhysicalBone3D = parent_of[bone]
			PhysX.joint_set_drive_target_from_poses(joint,
					animated.get_bone_global_pose(parent.get_bone_id()) * parent.body_offset,
					animated.get_bone_global_pose(bone.get_bone_id()) * bone.body_offset, delta)
```

Once at the start, call `PhysX.joint_set_slerp_drive(joint, true, 2000.0, 80.0)` and `PhysX.joint_set_drive_acceleration(joint, true)`.

### Tips

- A joint that carries more of the body (the spine holds the torso, arms and head) needs its stiffness scaled up by about the mass it carries, or it sags.
- The drives hold the limbs' shape. **Balance is up to your game**, as in other engines.
- A pose a joint cannot reach (past its limits) is held as close as it goes, and bones beyond it inherit the miss. Physical skeletons made for a limp ragdoll
  often have tighter limits than animations need.
- Give every bone between two physical bones a physical bone too (a clavicle, for example), or a retargeted rig's mesh can tear open there.
- Head and fingers can keep playing the animation.

## Joints in general

- Pin, hinge, cone twist, slider and Generic6DOF joints work. 6DOF **springs and motors** map onto PhysX drives. A motor's limit is a force or torque, as in Jolt.
- **Joint chains under constant force.** With the default `PGS` solver, three or more pin or 6DOF joints drift apart under a continuous force such as area wind.
  Switch `solver_type` to `TGS`, or add a 6DOF spring on each link.
- Bullet-era softness, bias and relaxation parameters are ignored (as on Jolt).
- `PhysicalBone3D` ragdolls simulate fully. Spring bones (`SpringBoneSimulator3D`) are engine-side and work on any backend.
- `SeparationRayShape3D` is cast as a ray. In `move_and_slide` it lifts a character onto stairs as on Godot Physics and Jolt.
