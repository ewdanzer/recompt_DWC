extends RefCounted
## The cages in the field: where each one is, and each Digimon walking only in its own (docs/plano-remake-fazenda.md,
## task 5).

const Layers := preload("res://tests/cage_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const FARM := [{"id": "waiting_room", "name": "Waiting Room", "cells": 4}, {"id": "gym", "name": "Gym", "cells": 5},
		{"id": "lot", "name": "Lot", "cells": 1}]


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("farm plots: %s" % [what])
	return ok


func test_the_path_is_whole() -> bool:
	var seen := {}
	for cell in FarmPlots.ROOM_CELLS + FarmPlots.PATH:
		seen[cell] = true
	var ok := _check(seen.size() == 20, seen)
	for i in range(1, FarmPlots.PATH.size()):
		var step := (FarmPlots.PATH[i] - FarmPlots.PATH[i - 1]).abs()
		ok = _check(step.x + step.y == 1, FarmPlots.PATH[i]) and ok
	return ok


func test_layout() -> bool:
	var plots := FarmPlots.new()
	var ok := _check(plots.area("lot").is_empty() and not plots.outside("lot", [Vector3.ZERO]), "no cages")
	plots.apply(FARM)
	ok = _check(plots.area("gym").size() == 5 and plots.area("lot").size() == 1 and plots.get_child_count() == 9,
		plots.get_children()) and ok
	for a in plots.area("gym"):
		ok = _check(not a.intersects(plots.area("lot")[0]) and not plots.area("waiting_room").any(func(b: Rect2) -> bool:
			return a.intersects(b)), a) and ok
	# more than the field holds (an edited save): the ones that do not fit are not drawn, and who lives there waits
	plots.apply(FARM + [{"id": "huge", "name": "Huge", "cells": 12}, {"id": "small", "name": "Small", "cells": 2}])
	ok = _check(plots.area("huge") == plots.area("waiting_room") and plots.area("small").size() == 2, "past the last") and ok
	plots.apply([])
	ok = _check(plots.get_child_count() == 0 and plots.area("gym").is_empty(), "none again") and ok
	plots.free()
	return ok


## A long walk in a cage of 5 cells round a corner never leaves it, not even between two points.
func test_a_walk_stays_inside() -> bool:
	var plots := FarmPlots.new()
	plots.apply(FARM)
	var rng := RandomNumberGenerator.new()
	rng.seed = 7
	var at := plots.anywhere("gym", rng)
	var cells := {}
	var ok := true
	for i in 400:
		var to := plots.point("gym", rng, at)
		for k in 11:
			ok = ok and not plots.outside("gym", [at.lerp(to, k / 10.0)])
		at = to
		cells[Vector2i(((Vector2(at.x, at.z) - FarmPlots.ORIGIN) / FarmPlots.CELL).floor())] = true
	ok = _check(ok and cells.size() == 5, cells) and ok
	plots.free()
	return ok


func test_each_digimon_in_its_cage() -> bool:
	var dir := Files._fresh("plots_farm")
	var core := Layers.core_with(dir, 3)
	core.move_home(1, "playground")
	core.move_home(2, "empty_lot")
	core.free()
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	var on: FarmCore = farm.get_node("FarmCore")
	on.species_json = dir.path_join("layers/species.json")
	on.set_growth_json(dir.path_join("layers/evolutions.json"), dir.path_join("layers/facilities.json"),
		dir.path_join("layers/rules.json"))
	farm.source = "core"
	farm.save_dir = dir
	_tree().root.add_child(farm)
	await _tree().process_frame
	on.paused = true
	var director: FarmDirector = farm.get_node("FarmDirector")
	var plots: FarmPlots = farm.get_node("Plots")
	var homes := ["waiting_room", "playground", "empty_lot"]
	var ok := true
	var walk := func(what: String, cages: Array) -> bool:
		for i in 600:
			director._process(0.1)
			for k in 3:
				if plots.outside(cages[k], [director.pen_sprites()[k].position]):
					return _check(false, [what, k, director.pen_sprites()[k].position])
		return true
	ok = walk.call("at home", homes) and ok
	on.move_home(0, "empty_lot")
	on.move_home(2, "waiting_room")
	homes = ["empty_lot", "playground", "waiting_room"]
	ok = walk.call("moved", homes) and ok
	on.store_cage("playground")  # the plots close the gap and the Digimon go to the Waiting Room
	homes = ["empty_lot", "waiting_room", "waiting_room"]
	ok = walk.call("stored", homes) and ok
	# the whole field is in the picture, and its cages' colours and signs are in the opaque pass: the tilt-shift draws
	# over the transparent one
	var camera: Camera3D = farm.get_node("Camera")
	for corner: Vector3 in [Vector3(-10, 0, -6), Vector3(10, 0, -6), Vector3(-10, 0, 6), Vector3(10, 0, 6)]:
		ok = _check(camera.is_position_in_frustum(corner), ["out of the picture", corner]) and ok
	for node: Node in plots.get_children():
		if node is Label3D:
			ok = _check(node.alpha_cut == Label3D.ALPHA_CUT_DISCARD, node.name) and ok
		else:
			ok = _check(node.material_override.transparency == BaseMaterial3D.TRANSPARENCY_DISABLED, node.name) and ok
	farm.free()
	return ok


## For pictures the Digimon stands where it was, whatever cage it is in.
func test_standing_still() -> bool:
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	_tree().root.add_child(farm)
	await _tree().process_frame
	var ok := _check((farm.get_node("Digimon") as Node3D).position == Vector3.ZERO and
		farm.get_node("Plots").get_child_count() > 0, farm.get_node("Digimon").position)
	farm.free()
	return ok
