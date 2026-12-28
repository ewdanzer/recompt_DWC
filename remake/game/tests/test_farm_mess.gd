extends RefCounted
## What lies on the farm's ground (FarmMess): the food served and the waste, each in its cage, never one over another, and
## still where it was when something else is taken away.

const Layers := preload("res://tests/cage_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const CAGES := [{"id": "waiting_room", "name": "Waiting Room", "cells": 4, "waste": 3},
		{"id": "lot", "name": "Lot", "cells": 1, "waste": 0}]


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("farm mess: %s" % [what])
	return ok


func _on(mess: FarmMess, kind: String) -> Array:
	return Array(mess.shown()[kind])


func test_each_in_its_cage() -> bool:
	var plots := FarmPlots.new()
	var mess := FarmMess.new()
	var list := [{"home": "waiting_room", "portions": 2, "rotten": false}, {"home": "lot", "portions": 3, "rotten": true}]
	plots.apply(CAGES)
	mess.apply(CAGES, list, plots)
	var ok := _check(_on(mess, "waste").size() == 3 and _on(mess, "food").size() == 2 and _on(mess, "rotten").size() == 3, mess.shown())
	for p: Vector3 in _on(mess, "waste") + _on(mess, "food"):
		ok = _check(not plots.outside("waiting_room", [p]), p) and ok
	for p: Vector3 in _on(mess, "rotten"):
		ok = _check(not plots.outside("lot", [p]), p) and ok
	# as many drawn as told (without a window Godot does not keep where: remake_cage_shots shows it)
	for kind: String in mess.shown():
		var drawn: MultiMesh = (mess.get_node(kind) as MultiMeshInstance3D).multimesh
		ok = _check(drawn.visible_instance_count == _on(mess, kind).size(), kind) and ok
	# one portion eaten: the others stay where they were
	var before := mess.shown().duplicate(true)
	list[0]["portions"] = 1
	mess.apply(CAGES, list, plots)
	ok = _check(_on(mess, "waste") == Array(before["waste"]) and _on(mess, "food") == Array(before["food"]).slice(1), "moved") and ok
	mess.apply([], [], plots)
	ok = _check(_on(mess, "waste").is_empty() and _on(mess, "food").is_empty() and _on(mess, "rotten").is_empty(), "clean") and ok
	plots.free()
	mess.free()
	return ok


func test_a_full_cage() -> bool:
	var plots := FarmPlots.new()
	var mess := FarmMess.new()
	var cages := CAGES.duplicate(true)
	cages[1]["waste"] = 900
	plots.apply(cages)
	mess.apply(cages, [{"home": "lot", "portions": 5, "rotten": false}], plots)
	var all := _on(mess, "food") + _on(mess, "waste").slice(3)
	var ok := _check(_on(mess, "food").size() == 5 and all.size() == 15, all.size())
	for i in all.size():
		for k in i:
			ok = ok and all[i].distance_to(all[k]) >= 2.0 * FarmMess.REACH
	ok = _check(ok, "one over another") and ok
	for kind: String in mess.shown():
		for v: Vector3 in (mess.get_node(kind) as MultiMeshInstance3D).multimesh.mesh.get_faces():
			ok = ok and Vector2(v.x, v.z).length() <= FarmMess.REACH
	ok = _check(ok, "larger than its place") and ok
	plots.free()
	mess.free()
	return ok


## Two in one cage, one with good food and the other with food gone bad: eating, serving and spoiling move nothing.
func test_two_kinds_in_one_cage() -> bool:
	var plots := FarmPlots.new()
	var mess := FarmMess.new()
	plots.apply(CAGES)
	var list := [{"home": "lot", "portions": 2, "rotten": false}, {"home": "lot", "portions": 2, "rotten": true}]
	mess.apply(CAGES, list, plots)
	var good := _on(mess, "food")
	var bad := _on(mess, "rotten")
	list[0]["portions"] = 1
	mess.apply(CAGES, list, plots)
	# the one it began goes first, and it stays by it when more is served
	var ok := _check(_on(mess, "food") == good.slice(1) and mess.food_of(0) == good[1] and _on(mess, "rotten") == bad, "eaten")
	list[0]["portions"] = 3
	mess.apply(CAGES, list, plots)
	ok = _check(_on(mess, "food")[0] == good[1] and mess.food_of(0) == good[1] and _on(mess, "food").size() == 3 and _on(mess, "rotten") == bad, "served") and ok
	list[1]["portions"] = 0
	var after := _on(mess, "food")
	mess.apply(CAGES, list, plots)
	ok = _check(_on(mess, "food") == after and _on(mess, "rotten").is_empty(), "cleaned") and ok
	list[0]["rotten"] = true
	mess.apply(CAGES, list, plots)
	ok = _check(_on(mess, "rotten") == after and _on(mess, "food").is_empty(), "gone bad") and ok
	plots.free()
	mess.free()
	return ok


## A cage past the last cell (an edited save) has its things in the Waiting Room, over none of the room's; and the count of
## waste does not lay out the cages again.
func test_a_cage_that_does_not_fit() -> bool:
	var plots := FarmPlots.new()
	var mess := FarmMess.new()
	var cages := CAGES + [{"id": "huge", "name": "Huge", "cells": 16, "waste": 9}]
	plots.apply(cages)
	mess.apply(cages, [], plots)
	var all := _on(mess, "waste")
	var ok := _check(all.size() == 12 and not plots.outside("waiting_room", all), all.size())
	for i in all.size():
		ok = _check(all.count(all[i]) == 1, all[i]) and ok
	var drawn := plots.get_child(0)
	cages = cages.duplicate(true)
	cages[0]["waste"] = 1
	plots.apply(cages)
	ok = _check(plots.get_child(0) == drawn, "laid out again") and ok
	plots.free()
	mess.free()
	return ok


## The plot changes (a cage before it is sold): its mess goes with it.
func test_the_plot_changes() -> bool:
	var plots := FarmPlots.new()
	var mess := FarmMess.new()
	var cages := [{"id": "gym", "name": "Gym", "cells": 5, "waste": 0}, {"id": "lot", "name": "Lot", "cells": 1, "waste": 2}]
	plots.apply(cages)
	mess.apply(cages, [], plots)
	var ok := _check(not plots.outside("lot", _on(mess, "waste")), "before")
	cages.remove_at(0)
	plots.apply(cages)
	mess.apply(cages, [], plots)
	ok = _check(_on(mess, "waste").size() == 2 and not plots.outside("lot", _on(mess, "waste")), "after") and ok
	plots.free()
	mess.free()
	return ok


func test_the_farm_shows_it() -> bool:
	var tree := Engine.get_main_loop() as SceneTree
	var dir := Files._fresh("mess_farm")
	Layers.core_with(dir, 2, {'"waste": []':
		'"waste": [{"digimon": 0, "species": "koromon", "minutes": 1, "cage": "waiting_room"}]'}).free()
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	var on: FarmCore = farm.get_node("FarmCore")
	on.species_json = dir.path_join("layers/species.json")
	on.set_growth_json(dir.path_join("layers/evolutions.json"), dir.path_join("layers/facilities.json"),
		dir.path_join("layers/rules.json"))
	farm.source = "core"
	farm.save_dir = dir
	tree.root.add_child(farm)
	await tree.process_frame
	on.paused = true
	var mess: FarmMess = farm.get_node("Mess")
	var ok := _check(_on(mess, "waste").size() == 1 and _on(mess, "food").is_empty(), mess.shown())
	on.feed(1)
	farm.get_node("FarmDirector").apply_snapshot(on.snapshot())
	ok = _check(_on(mess, "food").size() == 1, mess.shown()) and ok
	on.clean(0)
	farm.get_node("FarmDirector").apply_snapshot(on.snapshot())
	ok = _check(_on(mess, "waste").is_empty() and _on(mess, "food").size() == 1, mess.shown()) and ok
	farm.queue_free()
	await tree.process_frame
	return ok


## A way from any point of a cage with a corner to any other never leaves it, and arrives.
func test_the_way_there() -> bool:
	var plots := FarmPlots.new()
	plots.apply([{"id": "waiting_room", "name": "Waiting Room", "cells": 4}, {"id": "gym", "name": "Gym", "cells": 7}])
	var rng := RandomNumberGenerator.new()
	rng.seed = 3
	var ok := true
	for i in 60:
		var at := plots.anywhere("gym", rng)
		var to := plots.anywhere("gym", rng)
		var steps := 0
		while at != to and steps < 8:
			var next: Vector3 = plots.way("gym", at, to)
			for k in 11:
				ok = ok and not plots.outside("gym", [at.lerp(next, k / 10.0)])
			at = next
			steps += 1
		ok = _check(ok and at == to, [i, at, to]) and ok
	plots.free()
	return ok


## Who eats goes to its food and stays by it, in its cage, and wanders again after the meal; who does not eat wanders on.
func test_it_goes_to_its_food() -> bool:
	var tree := Engine.get_main_loop() as SceneTree
	var dir := Files._fresh("mess_meal")
	Layers.core_with(dir, 2).free()
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	var on: FarmCore = farm.get_node("FarmCore")
	on.species_json = dir.path_join("layers/species.json")
	on.set_growth_json(dir.path_join("layers/evolutions.json"), dir.path_join("layers/facilities.json"),
		dir.path_join("layers/rules.json"))
	farm.source = "core"
	farm.save_dir = dir
	tree.root.add_child(farm)
	await tree.process_frame
	on.paused = true
	var director: FarmDirector = farm.get_node("FarmDirector")
	var mess: FarmMess = farm.get_node("Mess")
	var plots: FarmPlots = farm.get_node("Plots")
	var ok := true
	for who in 2:
		var s := on.snapshot()
		s["digimon"][who].merge({"portions": 2, "eating": true}, true)
		director.apply_snapshot(s)
		var sprite: DigimonSprite = director.pen_sprites()[who]
		for i in 200:
			director._process(0.1)
			ok = ok and not plots.outside("waiting_room", [sprite.position])
		var food: Vector3 = mess.food_of(who)
		var there := sprite.position
		ok = _check(ok and there.distance_to(food) < 0.6 and sprite.flip_h == (food.x > there.x), [who, there, food]) and ok
		for i in 50:
			director._process(0.1)
		ok = _check(sprite.position == there, "left its food") and ok
		# from the farthest corner it is there before the first bite, however fast the clock runs: 5 seconds after it is
		# served at 1x, 1.25 at 4x
		var far := there
		for cell in plots.area("waiting_room"):
			for corner: Vector2 in [cell.position, cell.end, Vector2(cell.position.x, cell.end.y), Vector2(cell.end.x, cell.position.y)]:
				var at := Vector3(corner.x, there.y, corner.y)
				far = at if at.distance_to(food) > far.distance_to(food) else far
		for pace: float in [0.5, 1.0, 2.0, 4.0]:
			on.time_scale = pace
			sprite.position = far
			for i in 60:
				director._process(5.0 / maxf(pace, 1.0) / 60.0)
			ok = _check(sprite.position.distance_to(food) < 0.6, [who, pace, far, sprite.position, food]) and ok
		on.time_scale = 1.0
		s["digimon"][who].merge({"portions": 0, "eating": false}, true)
		director.apply_snapshot(s)
		for i in 200:
			director._process(0.1)
			ok = ok and not plots.outside("waiting_room", [sprite.position])
		ok = _check(ok and sprite.position != there and mess.food_of(who) == Vector3.INF, "stayed") and ok
	farm.queue_free()
	await tree.process_frame
	return ok
