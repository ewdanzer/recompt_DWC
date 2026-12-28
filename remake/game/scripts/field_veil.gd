class_name FieldVeil
extends RefCounted
## The pieces of a FieldBuilder field that stand between the camera and what is to be seen grow thin, and whole again
## when they no longer do. By alpha hash: blended materials are lost under the post effect.

const THIN := 0.25
const SECONDS := 0.2  ## from whole to thin

var _pieces := []  ## {"box": the piece's AABB in the field, "materials", "alpha"}


func _init(field: Node3D) -> void:
	for piece: Node3D in field.get_node("Pieces").get_children():
		if piece.get_meta("kind") == "pool":
			continue  # it is flat
		var box := AABB()
		var materials: Array[StandardMaterial3D] = []
		for mesh: MeshInstance3D in piece.find_children("*", "MeshInstance3D", true, false):
			var part := piece.transform * mesh.transform * mesh.get_aabb()
			box = part if materials.is_empty() else box.merge(part)
			materials.append(mesh.material_override)
		_pieces.append({"box": box, "materials": materials, "alpha": 1.0})


## `subjects`: points of the field to be seen from `camera`.
func look(camera: Vector3, subjects: Array, delta: float) -> void:
	for piece: Dictionary in _pieces:
		var box: AABB = piece["box"]
		var before := false
		for at: Vector3 in subjects:
			if box.get_center().z > at.z and box.intersects_segment(camera, at):
				before = true
				break
		var was: float = piece["alpha"]
		var alpha := move_toward(was, THIN if before else 1.0, delta * (1.0 - THIN) / SECONDS)
		if alpha == was:
			continue
		piece["alpha"] = alpha
		for material: StandardMaterial3D in piece["materials"]:
			material.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_HASH if alpha < 1.0 else BaseMaterial3D.TRANSPARENCY_DISABLED
			material.albedo_color.a = alpha
