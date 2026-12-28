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
		var box := child.transform * child.get_aabb()
		ok = _check(corner.encloses(Rect2(box.position.x, box.position.z, box.size.x, box.size.z)) and box.position.x > FarmMachines.BARN_SIDE
			and box.position.y >= -0.001, [child.name, box]) and ok
	for i in before.size():
		for k in i:
			var a := (before[i] as MeshInstance3D)
			var b := (before[k] as MeshInstance3D)
			ok = _check(not (a.transform * a.get_aabb()).intersects(b.transform * b.get_aabb()), [a.name, b.name]) and ok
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
