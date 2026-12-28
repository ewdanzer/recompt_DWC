extends RefCounted
## The routine's machines in the field (docs/desenho-remake-rotina.md, "No campo"), on the invented layers of
## hunt_layers.gd.

const Layers := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("farm machines: %s" % [what])
	return ok


## The lamps lit of the machine `id`, as drawn: boxes of 36 corners on a surface of their own.
func _lit(machines: FarmMachines, id: String) -> int:
	var mesh: ArrayMesh = (machines.get_node(id) as MeshInstance3D).mesh
	return mesh.surface_get_array_len(1) / 36 if mesh.get_surface_count() > 1 else 0


## What `machine` takes in the field, with its moving piece.
func _box(machine: MeshInstance3D) -> AABB:
	var piece: MeshInstance3D = machine.get_node("Piece")
	return machine.transform * machine.get_aabb().merge(piece.transform * piece.get_aabb())


func test_the_farm_scene_has_them() -> bool:
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	var director: FarmDirector = farm.get_node("FarmDirector")
	var ok := _check(director.machines != null and director.machines == farm.get_node("Machines"), director.machines)
	farm.free()
	return ok


func test_what_stands_by_the_barn() -> bool:
	var machines := FarmMachines.new()
	var row := func(id: String, level: int, on: bool) -> Dictionary: return {"id": id, "level": level, "on": on}
	machines.apply([row.call("feeder", 0, false), row.call("cleaner", 0, false), row.call("trainer", 0, false)])
	var ok := _check(machines.shown() == {} and machines.get_child_count() == 0, machines.shown())
	machines.apply([row.call("feeder", 2, true), row.call("cleaner", 0, false), row.call("trainer", 3, false)])
	ok = _check(machines.shown() == {"feeder": {"level": 2, "on": true}, "trainer": {"level": 3, "on": false}}, machines.shown()) and ok
	ok = _check(_lit(machines, "feeder") == 2 and _lit(machines, "trainer") == 0, "lamps") and ok
	machines.apply([row.call("feeder", 2, true), row.call("cleaner", 3, true), row.call("trainer", 3, false)])
	ok = _check(_lit(machines, "cleaner") == 3, "lamps of the cleaner") and ok
	var before := machines.get_children()
	ok = _check(before.size() == 3, before) and ok
	machines.apply([row.call("feeder", 2, true), row.call("cleaner", 3, true), row.call("trainer", 3, false)])
	ok = _check(machines.get_children() == before, "drawn again for nothing") and ok
	# in the Waiting Room's corner beside the barn, where no Digimon walks
	var corner := FarmPlots._rect(Vector2i(1, 0))
	for child: MeshInstance3D in before:
		var box := _box(child)
		ok = _check(corner.encloses(Rect2(box.position.x, box.position.z, box.size.x, box.size.z)) and box.position.x > FarmMachines.BARN_SIDE
			and box.position.y >= -0.001, [child.name, box]) and ok
	for i in before.size():
		for k in i:
			ok = _check(not _box(before[i]).intersects(_box(before[k])), [before[i].name, before[k].name]) and ok
	machines.free()
	return ok


func test_the_farm_draws_what_it_bought() -> bool:
	var core := Layers.core_as(Files._fresh("machines"), "koromon", 2)
	var director := FarmDirector.new()
	director.machines = FarmMachines.new()
	director.add_child(director.machines)
	director.connect_core(core)
	var ok := _check(director.machines.shown() == {}, director.machines.shown())
	core.improve_routine("cleaner")
	ok = _check(director.machines.shown() == {"cleaner": {"level": 1, "on": true}}, director.machines.shown()) and ok
	core.turn_routine("cleaner", false)
	ok = _check(director.machines.shown() == {"cleaner": {"level": 1, "on": false}}, director.machines.shown()) and ok
	director.free()
	core.free()
	return ok


## A machine moves when the clock passes one of its rounds, and comes to rest where it was; not when it is paused, nor
## for a round that was missed long ago (a battle, a night).
func test_they_move_at_their_rounds() -> bool:
	var row := func(id: String, on: bool) -> Dictionary: return {"id": id, "level": 2, "on": on, "now": PackedInt32Array([480, 1080])}
	var routine := [row.call("feeder", true), row.call("cleaner", true), row.call("trainer", false)]
	var machines := FarmMachines.new()
	machines.apply(routine, 1440 + 470)
	var ok := _check(machines.working() == [], "before")
	machines.apply(routine, 1440 + 479)
	ok = _check(machines.working() == [], "a minute before") and ok
	machines.apply(routine, 1440 + 480)
	ok = _check(machines.working() == ["feeder", "cleaner"], machines.working()) and ok
	var piece: Node3D = machines.get_node("cleaner/Piece")
	var moved := false
	for i in 8:
		machines._process(FarmMachines.WORK / 16.0)
		moved = moved or not piece.transform.is_equal_approx(Transform3D.IDENTITY)
	ok = _check(moved, "the broom") and ok
	machines.apply(routine, 1440 + 482)  # the farm goes on meanwhile
	ok = _check(machines.working() == ["feeder", "cleaner"], "stopped halfway") and ok
	machines._process(FarmMachines.WORK)
	ok = _check(machines.working() == [] and piece.transform == Transform3D.IDENTITY, piece.transform) and ok
	machines.apply(routine, 1440 + 1100)
	ok = _check(machines.working() == [], "missed long ago") and ok
	machines.apply(routine, 1440 + 470)  # another farm, or its older save
	ok = _check(machines.working() == [], "back in time") and ok
	machines.apply(routine, 1440 + 500)  # a fast clock: many minutes in a frame
	ok = _check(machines.working() == ["feeder", "cleaner"], "a fast clock") and ok
	machines.free()
	return ok


## The room each box of `id` takes in the field over a whole round.
func _swept(id: String) -> Array[AABB]:
	var out: Array[AABB] = []
	var boxes: Array = FarmMachines.SHAPES[id]
	for i in boxes.size():
		var box := AABB(boxes[i][0] - boxes[i][1] / 2.0, boxes[i][1])
		var room := box
		if i >= FarmMachines.PIECES[id][0] and i <= FarmMachines.PIECES[id][1]:
			for step in 81:
				room = room.merge(FarmMachines.piece_at(id, step / 80.0) * box)
		room.position += Vector3(FarmMachines.PLACES[id], 0, FarmMachines.Z)
		out.append(room)
	return out


## The moving pieces stay by their place, and none touches the machine beside it, wherever each one is.
func test_their_pieces_are_free() -> bool:
	var ok := true
	var corner := FarmPlots._rect(Vector2i(1, 0))
	for id: String in FarmMachines.SHAPES:
		for room in _swept(id):  # not into the ground, nor where the Digimon walk
			ok = _check(room.position.y > -0.05 and corner.encloses(Rect2(room.position.x, room.position.z, room.size.x, room.size.z)),
				[id, room]) and ok
		ok = _check(FarmMachines.piece_at(id, 0.0).is_equal_approx(Transform3D.IDENTITY)
			and FarmMachines.piece_at(id, 1.0).is_equal_approx(Transform3D.IDENTITY), id) and ok
	var ids := FarmMachines.SHAPES.keys()
	for k in range(1, ids.size()):
		for a in _swept(ids[k - 1]):
			for b in _swept(ids[k]):
				ok = _check(not a.intersects(b), "%s touches %s: %s %s" % [ids[k - 1], ids[k], a, b]) and ok
	return ok


func test_the_farm_knows_their_rounds() -> bool:
	var core := Layers.core_as(Files._fresh("machine_rounds"), "koromon", 1)
	var of := func() -> PackedInt32Array: return core.routine().filter(func(m: Dictionary) -> bool: return m["id"] == "cleaner")[0]["now"]
	var ok := _check(of.call() == PackedInt32Array(), of.call())
	core.improve_routine("cleaner")
	ok = _check(of.call() == PackedInt32Array([480]), of.call()) and ok
	core.free()
	return ok
