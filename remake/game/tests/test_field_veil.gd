extends RefCounted
## FieldVeil: what stands before the camera's subjects can be seen through (docs/desenho-remake-caca.md).


static func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("field veil: %s" % [what])
	return ok


## A field of two pillars, at `a` and `b`.
static func _field(a: Vector3, b: Vector3) -> Node3D:
	var field := Node3D.new()
	var pieces := Node3D.new()
	pieces.name = "Pieces"
	field.add_child(pieces)
	for at: Vector3 in [a, b]:
		var piece := FieldBuilder._piece("pillar", Color.GRAY, 1.0)
		piece.position = at
		pieces.add_child(piece)
	return field


static func _alpha(field: Node3D, i: int) -> float:
	var mesh: MeshInstance3D = field.get_node("Pieces").get_child(i).get_child(0)
	return (mesh.material_override as StandardMaterial3D).albedo_color.a


func test_what_stands_before_is_thin() -> bool:
	var field := _field(Vector3(0, 0, 2), Vector3(3.3, 0, 2))  # the second on the slanting line to (4, 0)
	var veil := FieldVeil.new(field)
	var camera := Vector3(0, 8, 11)
	veil.look(camera, [Vector3(0, 0.3, 0)], 10.0)
	var ok := _check(is_equal_approx(_alpha(field, 0), FieldVeil.THIN), "the one before the subject")
	ok = _check(_alpha(field, 1) == 1.0, "the one beside stays whole") and ok
	veil.look(camera, [Vector3(4, 0.3, 0), Vector3(0, 0.3, 4)], 10.0)
	ok = _check(is_equal_approx(_alpha(field, 1), FieldVeil.THIN), "any of the subjects") and ok
	ok = _check(_alpha(field, 0) == 1.0, "one behind its subject is whole again") and ok
	var mesh: MeshInstance3D = field.get_node("Pieces").get_child(0).get_child(0)
	ok = _check((mesh.material_override as StandardMaterial3D).transparency == BaseMaterial3D.TRANSPARENCY_DISABLED,
			"and costs nothing more") and ok
	field.free()
	return ok


func test_it_fades_little_by_little() -> bool:
	var field := _field(Vector3(0, 0, 2), Vector3(4, 0, 2))
	var veil := FieldVeil.new(field)
	veil.look(Vector3(0, 8, 11), [Vector3(0, 0.3, 0)], 1.0 / 60.0)
	var ok := _check(_alpha(field, 0) < 1.0 and _alpha(field, 0) > 0.8, _alpha(field, 0))
	field.free()
	return ok
