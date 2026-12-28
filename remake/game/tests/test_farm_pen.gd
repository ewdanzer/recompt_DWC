extends RefCounted
## The farm with several Digimon (docs/plano-remake-caca.md, task 10): each walks in the pen, the sheet goes from one
## to the next with L/R, and a click opens the one under the cursor. On battle_layers.gd's invented layers.

const Battle := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


## The new game's save in `dir` with its one Digimon record copied once per species of `species` (stage 2 each),
## edited as outside the game (the checksum left as it was).
func _write_farm(dir: String, species: Array) -> Dictionary:
	var paths := Battle.write(dir.path_join("layers"))
	var maker := Battle.core_on(paths)
	maker.start(dir)
	maker.save()
	maker.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	var list_at := text.find('"digimon": [')
	var open := text.find("{", list_at)
	var depth := 0
	var close := open
	for i in range(open, text.length()):
		if text[i] == "{":
			depth += 1
		elif text[i] == "}":
			depth -= 1
			if depth == 0:
				close = i
				break
	var record := text.substr(open, close - open + 1)
	var copies := PackedStringArray()
	for id: String in species:
		copies.append(record.replace('"species": "botamon"', '"species": "%s"' % id).replace('"stage": 1', '"stage": 2'))
	text = text.substr(0, open) + ", ".join(copies) + text.substr(close + 1)
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	return paths


## The farm scene on the core over those layers, loading and saving in a fresh folder whose farm has `species`.
func _farm(name: String, species: Array, edits := {}) -> Node:
	var dir := Files._fresh("pen_" + name)
	var paths := _write_farm(dir, species)
	if not edits.is_empty():
		var text := FileAccess.get_file_as_string(dir.path_join("farm.json"))
		for key: String in edits:
			text = text.replace(key, edits[key])
		var f := FileAccess.open(dir.path_join("farm.json"), FileAccess.WRITE)
		f.store_string(text)
		f.close()
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.get_node("OracleBridge").dwc_native_path = "/nonexistent/dwc-native"
	var core: FarmCore = farm.get_node("FarmCore")
	core.species_json = paths["species"]
	core.set_growth_json(paths["evolutions"], paths["facilities"], paths["rules"])
	core.set_battle_json(paths["battle"], paths["titles"])
	farm.save_dir = dir
	_tree().root.add_child(farm)
	await _tree().process_frame
	return farm


func _action(viewport: Viewport, action: String) -> void:
	var event := InputEventAction.new()
	event.action = action
	event.pressed = true
	viewport.push_input(event)


func _click(viewport: Viewport, at: Vector2) -> void:
	for pressed in [true, false]:
		var event := InputEventMouseButton.new()
		event.button_index = MOUSE_BUTTON_LEFT
		event.position = at
		event.global_position = at
		event.pressed = pressed
		viewport.push_input(event, true)


## Moves the mouse there: whether the cursor is a hand.
func _move(farm: Node, at: Vector2) -> bool:
	var event := InputEventMouseMotion.new()
	event.position = at
	event.global_position = at
	farm.get_viewport().push_input(event, true)
	farm._process(0.0)
	return farm.hand


func test_three_digimon_drawn() -> bool:
	var farm: Node = await _farm("three", ["koromon", "tokomon", "pagumon"])
	var director: FarmDirector = farm.get_node("FarmDirector")
	var sprites := director.pen_sprites()
	var ok := sprites.size() == 3 and sprites[0] == farm.get_node("Digimon")
	for i in 20:
		director._process(0.1)
	var places := {}
	for sprite in sprites:
		ok = ok and sprite.visible and sprite.sprite_frames != null
		places[sprite.position] = true
	ok = ok and places.size() == 3
	if not ok:
		print("pen: %d sprites at %s" % [sprites.size(), places.keys()])
	farm.free()
	return ok


func test_sheet_cycles() -> bool:
	TranslationServer.set_locale("pt")
	var farm: Node = await _farm("cycle", ["koromon", "tokomon", "pagumon"])
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	var viewport := farm.get_viewport()
	farm.open_status()
	var seen := [menu.digimon_index]
	for i in 3:
		_action(viewport, "sheet_next")
		seen.append(menu.digimon_index)
		if menu.digimon_index == 1:
			seen.append(menu.shown().get("count", ""))
	_action(viewport, "sheet_prev")
	seen.append(menu.digimon_index)
	var ok := seen == [0, 1, "2 de 3", 2, 0, 2] and menu.visible
	ok = ok and menu.shown()["name"] == "Pagumon"
	if not ok:
		print("sheet cycle: %s" % [seen])
	farm.free()
	return ok


func test_feed_goes_to_shown() -> bool:
	var farm: Node = await _farm("feed", ["koromon", "tokomon", "pagumon"])
	var core: FarmCore = farm.get_node("FarmCore")
	core.paused = true
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	farm.open_status(1)
	var food := int(core.snapshot()["stock"]["food"])
	(menu.get_node("%Feed") as Button).pressed.emit()
	var list: Array = core.snapshot()["digimon"]
	var ok: bool = menu.digimon_index == 1 and int(core.snapshot()["stock"]["food"]) < food
	ok = ok and int(list[1]["food_on_floor"]) > 0 and int(list[0]["food_on_floor"]) == 0
	ok = ok and int(list[2]["food_on_floor"]) == 0
	if not ok:
		print("feed the shown: %s" % [list.map(func(d: Dictionary) -> int: return d["food_on_floor"])])
	farm.free()
	return ok


func test_click_opens_that_one() -> bool:
	var farm: Node = await _farm("click", ["koromon", "tokomon", "pagumon"])
	var director: FarmDirector = farm.get_node("FarmDirector")
	var core: FarmCore = farm.get_node("FarmCore")
	core.paused = true
	director.wander = false
	var sprites := director.pen_sprites()
	sprites[0].position = Vector3(-6, 0, 0)
	sprites[1].position = Vector3(0, 0, 0)
	sprites[2].position = Vector3(6, 0, 0)
	var camera: Camera3D = farm.get_node("Camera")
	var at := camera.unproject_position(sprites[2].global_position + Vector3(0.4, 0.3, 0))
	var ok := director.sprite_at(at) == 2 and director.sprite_at(Vector2(5, 5)) == -1
	_click(farm.get_viewport(), at)
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	ok = ok and menu.visible and menu.digimon_index == 2
	if not ok:
		print("click: at %s hit %d, sheet %s %d" % [at, director.sprite_at(at), menu.visible, menu.digimon_index])
	farm.free()
	return ok


func test_one_digimon_unchanged() -> bool:
	TranslationServer.set_locale("pt")
	var farm: Node = await _farm("one", ["koromon"])
	var director: FarmDirector = farm.get_node("FarmDirector")
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	farm.open_status()
	_action(farm.get_viewport(), "sheet_next")
	var ok := director.pen_sprites().size() == 1 and menu.visible and menu.digimon_index == 0
	ok = ok and not menu.shown().has("count")
	farm.free()
	return ok


## Everyone on the farm looks where it walks (the sheets face left).
func test_they_look_where_they_walk() -> bool:
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	(Engine.get_main_loop() as SceneTree).root.add_child(farm)
	await (Engine.get_main_loop() as SceneTree).process_frame
	var director: FarmDirector = farm.get_node("FarmDirector")
	director.wander = true
	var s := director.last_snapshot.duplicate(true)
	s["digimon"].append(s["digimon"][0].duplicate(true))
	director.apply_snapshot(s)
	var ok := true
	var steps := 0
	for i in 600:
		var before := director.pen_sprites().map(func(d: DigimonSprite) -> float: return d.position.x)
		director._process(0.05)
		for k in 2:
			var sprite := director.pen_sprites()[k]
			if absf(sprite.position.x - before[k]) > 0.01:
				steps += 1
				ok = ok and sprite.flip_h == (sprite.position.x > before[k])
	farm.free()
	return ok and steps > 100


## What a click finds: the waste or the food gone bad, and its cage; not good food; a Digimon only when in front of it.
func test_what_is_under_the_mouse() -> bool:
	var farm: Node = await _farm("click_clean", ["koromon", "tokomon"])
	var director: FarmDirector = farm.get_node("FarmDirector")
	var mess: FarmMess = farm.get_node("Mess")
	(farm.get_node("FarmCore") as FarmCore).paused = true
	director.wander = false
	var s: Dictionary = farm.get_node("FarmCore").snapshot()
	s["cages"] = [{"id": "waiting_room", "name": "Waiting Room", "cells": 4, "waste": 1}, {"id": "lot", "name": "Lot", "cells": 1, "waste": 1}]
	s["digimon"][0].merge({"home": "waiting_room", "portions": 1, "rotten": false}, true)
	s["digimon"][1].merge({"home": "waiting_room", "portions": 1, "rotten": true}, true)
	director.apply_snapshot(s)
	for sprite in director.pen_sprites():
		sprite.position = Vector3(9, 0, 5)
	var camera: Camera3D = farm.get_node("Camera")
	var on := func(p: Vector3) -> Vector2: return camera.unproject_position(p + Vector3(0, 0.1, 0))
	var shown := mess.shown()
	var by_cage := {}
	for p: Vector3 in shown["waste"]:
		by_cage[director.under(on.call(p))[1]] = p
	var ok: bool = by_cage.size() == 2 and by_cage.has("waiting_room") and by_cage.has("lot")
	ok = ok and director.under(on.call(shown["rotten"][0])) == [-1, "waiting_room"]
	ok = ok and director.under(on.call(shown["food"][0])) == [-1, ""]
	if not ok:
		print("click clean: %s %s" % [by_cage, shown])
	# whoever is nearer the camera is the one clicked
	var at: Vector2 = on.call(by_cage["waiting_room"])
	var sprite := director.pen_sprites()[1]
	ok = ok and director.under(at) == [-1, "waiting_room"] and director.under(Vector2(5, 5)) == [-1, ""]
	sprite.position = by_cage["waiting_room"] + Vector3(0, 0, 0.1)
	ok = ok and director.under(at) == [1, ""]
	sprite.position = by_cage["waiting_room"] - Vector3(0, 0, 0.1)
	ok = ok and director.under(at) == [-1, "waiting_room"]
	if not ok:
		print("click clean: under %s" % [director.under(at)])
	farm.free()
	return ok


## The whole way, on a farm that is dirty: the click, the core, and the ground clean again.
func test_click_cleans_for_real() -> bool:
	var farm: Node = await _farm("click_real", ["koromon"], {'"waste": []':
		'"waste": [{"digimon": 0, "species": "koromon", "minutes": 1, "cage": "waiting_room"}]'})
	var director: FarmDirector = farm.get_node("FarmDirector")
	var mess: FarmMess = farm.get_node("Mess")
	(farm.get_node("FarmCore") as FarmCore).paused = true
	director.wander = false
	director.pen_sprites()[0].position = Vector3(9, 0, 5)
	var ok: bool = mess.shown()["waste"].size() == 1
	if ok:
		var at := (farm.get_node("Camera") as Camera3D).unproject_position(mess.shown()["waste"][0] + Vector3(0, 0.1, 0))
		ok = _move(farm, at) and not _move(farm, Vector2(5, 300)) and _move(farm, at)
		_click(farm.get_viewport(), at)
	ok = ok and mess.shown()["waste"].is_empty() and not farm.get_node("Hud/StatusMenu").visible
	farm._process(0.0)
	ok = ok and not farm.hand  # nothing is under the still mouse now
	var sprite := director.pen_sprites()[0]
	ok = ok and _move(farm, (farm.get_node("Camera") as Camera3D).unproject_position(sprite.position + Vector3(0, 0.2, 0)))
	farm.open_status(0)
	farm._process(0.0)
	ok = ok and not farm.hand  # over a menu it is an arrow
	if not ok:
		print("click cleans: %s" % [mess.shown()])
	farm.free()
	return ok
