extends SceneTree
## The hunt end to end (docs/plano-remake-caca.md, tasks 14 and 19), driven by remake/tests/hunt_acceptance.py: Godot
## with a window, from the title screen, on the invented layers of tests/battle_layers.gd and tests/hunt_layers.gd (set
## on the farm's FarmCore as it enters the tree), with a test art pack in the work folder (never the player's
## user://packs).
##   --run first: the new game's save is made in --save-dir and edited as outside the game: its Botamon becomes a strong
##     Koromon (hunt_layers.gd's STRONG), 08:40 of the first day. Then: Continue (A); the gates (the controller's Back),
##     Enter on the Meadow (A) with the Koromon as partner; in the field the player's moves, one per physics step, given
##     as the scene's input_override (walk to the nearest wild one that does not run, A on it); the fight: A on Skip,
##     A on the result's Continue; A on the wild one down (the scan) and its second of light; then Start, left and A
##     (End the hunt? Yes), down and A (Back). The farm is read, and the window is closed (the farm saves).
##   --run second: Continue; the farm is read again.
## Writes <run>.json in the folder given.
##     godot --path remake/game -s res://tests/hunt_acceptance.gd -- --render-1080p --save-dir DIR --run first|second
##         --out DIR

const Battle := preload("res://tests/battle_layers.gd")
const Hunt := preload("res://tests/hunt_layers.gd")
const PACK_SPECIES := ["digitama", "botamon", "koromon", "tokomon", "pagumon", "numemon", "monzaemon", "andromon"]
const MAX_STEPS := 60 * 90  ## a minute and a half of physics steps for the capture
const ACT_FROM_M := 3.0
const CYCLE_WITHIN_M := 6.0

var _layers := {}


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var run := _arg(args, "--run")
	var out := _arg(args, "--out")
	var save_dir := _arg(args, "--save-dir")
	if run not in ["first", "second"] or out.is_empty() or save_dir.is_empty():
		printerr("hunt acceptance: --save-dir DIR, --run first|second and --out DIR are required")
		quit(2)
		return
	TranslationServer.set_locale("pt")
	_layers = Battle.write(out.path_join("layers"))
	_layers["hunt"] = Hunt.write(out.path_join("layers"))
	ArtPacks.packs_dir = out.path_join("packs")
	_write_pack(ArtPacks.packs_dir.path_join("hunt_test"), PACK_SPECIES)
	var summary := {"run": run}
	if run == "first":
		summary["prepared"] = _prepare(save_dir)
	node_added.connect(_on_node_added)
	var title: Title = load("res://scenes/title.tscn").instantiate()
	root.add_child(title)
	current_scene = title
	await process_frame
	_press(JOY_BUTTON_A)
	var farm := await _wait_for_farm()
	if farm == null:
		printerr("hunt acceptance: the farm did not open")
		quit(1)
		return
	var core: FarmCore = farm.get_node("FarmCore")
	core.paused = true  # the clock stands while the test reads it; begin_hunt pauses and finish_hunt resumes it
	summary["layer_error"] = core.last_error()
	summary["start"] = _farm_of(core.snapshot())
	if run == "first":
		summary["hunt"] = await _hunt(farm, core)
	core.paused = true
	summary["snapshot"] = _farm_of(core.snapshot())
	if run == "first":
		root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
	var file := FileAccess.open(out.path_join(run + ".json"), FileAccess.WRITE)
	file.store_string(JSON.stringify(summary, "  "))
	file.close()
	print("hunt acceptance %s: %s at minute %d" % [run, summary["snapshot"]["digimon"], summary["snapshot"]["minutes"]])
	farm.free()
	quit(0)


## The new game's save in `dir`, made by a core on the fixture's layers, its Botamon then edited into a strong Koromon
## (as hunt_layers.gd's core_as). Returns the farm as a core on that save sees it.
func _prepare(dir: String) -> Dictionary:
	var maker := Battle.core_on(_layers)
	maker.set_hunt_json(_layers["hunt"])
	maker.start(dir)
	maker.save()
	maker.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	text = text.replace('"species": "botamon"', '"species": "koromon"').replace('"stage": 1', '"stage": 2')
	for key in Hunt.STRONG:
		text = text.replace(key, Hunt.STRONG[key])
	_write(path, text)
	var reader := Battle.core_on(_layers)
	reader.set_hunt_json(_layers["hunt"])
	reader.start(dir)
	var s := _farm_of(reader.snapshot())
	reader.free()
	return s


func _farm_of(s: Dictionary) -> Dictionary:
	var species := []
	for d: Dictionary in s.get("digimon", []):
		species.append(d.get("species", ""))
	return {"digimon": species, "minutes": s.get("minutes", -1), "money": s.get("money", -1)}


func _hunt(farm: Node, core: FarmCore) -> Dictionary:
	var h := {}
	_press(JOY_BUTTON_BACK)  # open_hunt
	await process_frame
	var menu: GateMenu = farm.gate_menu
	h["menu_opened"] = menu.visible
	h["menu"] = menu.shown()
	_press(JOY_BUTTON_A)  # Enter: the Meadow's row has the focus
	await process_frame
	var scene: HuntScene = farm.hunt_scene
	h["scene_opened"] = scene != null
	if scene == null:
		h["refusal"] = menu.shown()["refusal"]
		return h
	h["farm_hidden"] = not farm.visible and core.paused
	var before := core.snapshot()
	h["left_at"] = before["minutes"]
	h["money"] = before["money"]
	h["wild"] = (scene.hunt.snapshot()["wild"] as Array).size()
	h["capture"] = await _catch_one(scene)
	scene.input_override = {}
	_press(JOY_BUTTON_START)
	await process_frame
	h["menu_visible"] = scene.shown()["menu_visible"]
	h["menu_text"] = scene.shown()["menu_text"]
	_press(JOY_BUTTON_DPAD_LEFT)  # from No to Yes
	await process_frame
	_press(JOY_BUTTON_A)
	await process_frame
	var end: HuntEnd = scene.get_node("Hud/HuntEnd")
	h["end"] = end.shown()
	var hs := scene.hunt.snapshot()
	h["minutes_passed"] = int(hs["minutes_total"]) - int(hs["minutes_left"])
	_press(JOY_BUTTON_DPAD_DOWN)  # from the row to Back
	await process_frame
	_press(JOY_BUTTON_A)  # Back: finish_hunt saves before this returns
	h["saved"] = _saved()
	for i in 3:
		await process_frame
	h["finished"] = farm.hunt_scene == null and farm.visible and farm.get_node("Hud").visible
	h["camera_back"] = farm.get_viewport().get_camera_3d() == farm.get_node("Camera")
	h["paused_after"] = core.paused
	return h


## The player's moves, one a physics step (input_override), until a wild one is on the card: to the nearest that does not
## run, A on it; the fight through the controller (A on Skip, A on Continue); A on it down, and the scan's second.
func _catch_one(scene: HuntScene) -> Dictionary:
	var out := {"steps": 0, "fights": 0, "fought": -1, "result": {}, "scanned": -1, "card": []}
	var act_was := false
	var next_was := false
	for step in MAX_STEPS:
		await physics_frame
		out["steps"] = step + 1
		var s := scene.shown()
		var card: Array = scene.hunt.snapshot()["card"]
		if not card.is_empty() and not bool(s["scanning"]):
			out["card"] = card
			break
		if bool(s["fight_open"]):
			out["fights"] += 1
			out["result"] = await _through_fight(scene)
			act_was = true
			continue
		var input := {"move": Vector2.ZERO, "act": false, "next_target": false}
		if not bool(s["scanning"]):
			var goal := _goal(scene)
			if goal >= 0:
				var to := _place(scene, goal) - Vector2(s["tamer"])
				if int(s["target"]) == goal and not String(s["action"]).is_empty() and to.length() <= ACT_FROM_M:
					input["act"] = not act_was
					if input["act"]:
						if s["action"] == "fight":
							out["fought"] = goal
						else:
							out["scanned"] = goal
				elif int(s["target"]) >= 0 and int(s["target"]) != goal and to.length() <= CYCLE_WITHIN_M:
					input["next_target"] = not next_was
				else:
					input["move"] = to.normalized()
		scene.input_override = input
		act_was = input["act"]
		next_was = input["next_target"]
	scene.input_override = {}
	return out


## The open fight through the controller: A on Skip (it has the focus), then A on the result's Continue. The result
## screen as it read.
func _through_fight(scene: HuntScene) -> Dictionary:
	scene.input_override = {"move": Vector2.ZERO, "act": false, "next_target": false}
	var fight := scene.fight_scene()
	await process_frame
	_press(JOY_BUTTON_A)  # Skip
	for i in 3:
		await process_frame
	var result: Dictionary = (fight.get_node("%Result") as BattleResult).shown()
	_press(JOY_BUTTON_A)  # Continue
	for i in 3:
		await process_frame
	return result


## The wild one beaten and not yet scanned; else the nearest that can be fought (or scanned) and does not run from the
## tamer (not hasty nor coward).
func _goal(scene: HuntScene) -> int:
	var wild: Array = scene.hunt.snapshot()["wild"]
	var at := Vector2(scene.shown()["tamer"])
	var best := -1
	for i in wild.size():
		if wild[i]["down"] and not wild[i]["caught"]:
			return i
	for i in wild.size():
		var w: Dictionary = wild[i]
		if w["caught"] or w["too_strong"] or HuntScene.FLEE_NATURES.has(int(w["nature"])):
			continue
		if best < 0 or at.distance_to(_place(scene, i)) < at.distance_to(_place(scene, best)):
			best = i
	return best


func _place(scene: HuntScene, i: int) -> Vector2:
	var p: Vector3 = scene.wild_sprites()[i].position
	return Vector2(p.x, p.z)


## The save's farm as the last save wrote it: the Digimon's species and the clock.
func _saved() -> Dictionary:
	var dir := _arg(OS.get_cmdline_user_args(), "--save-dir")
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(dir.path_join("farm.json")))
	if not parsed is Dictionary:
		return {}
	var farm: Dictionary = parsed.get("farm", {})
	var species := []
	for d: Dictionary in farm.get("digimon", []):
		species.append(d.get("species", ""))
	return {"digimon": species, "minutes": farm.get("clock", {}).get("minutes", -1)}


## A pack in `dir` with a one-colour sheet of two 8 x 6 cells (scale 4) for each species id (as event_acceptance.gd).
func _write_pack(dir: String, species: Array) -> void:
	for id in species:
		var art := dir.path_join("species").path_join(id)
		DirAccess.make_dir_recursive_absolute(art)
		var image := Image.create_empty(64, 24, false, Image.FORMAT_RGBA8)
		image.fill(Color(0.3 + 0.08 * species.find(id), 0.6, 0.5))
		image.save_png(art.path_join("albedo.png"))
		_write(art.path_join("anim.json"), JSON.stringify({"scale_hd": 4, "cells": [
			{"x": 0, "y": 0, "w": 8, "h": 6, "origin_x": 4, "origin_y": 5},
			{"x": 8, "y": 0, "w": 8, "h": 6, "origin_x": 4, "origin_y": 5}],
			"animations": [{"frames": [{"cell": 0, "duration": 8}, {"cell": 1, "duration": 8}]}]}))
	_write(dir.path_join("pack.json"), JSON.stringify({"format": 1, "name": "Hunt test", "version": "1",
		"author": "Tests", "license": "CC0-1.0", "species": species}))


func _write(path: String, text: String) -> void:
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()


## The farm's core takes the fixture's layers before the farm's _ready (which keeps a core's preset layers).
func _on_node_added(node: Node) -> void:
	if node is FarmCore:
		node.species_json = _layers["species"]
		node.set_growth_json(_layers["evolutions"], _layers["facilities"], _layers["rules"])
		node.set_battle_json(_layers["battle"], _layers["titles"])
		node.set_hunt_json(_layers["hunt"])


func _arg(args: PackedStringArray, name: String) -> String:
	var at := args.find(name)
	return args[at + 1] if at >= 0 and at + 1 < args.size() else ""


## The farm the title opened (its root is named Farm), within a few seconds; null otherwise.
func _wait_for_farm() -> Node:
	var deadline := Time.get_ticks_msec() + 10000
	while Time.get_ticks_msec() < deadline:
		await process_frame
		var farm := root.get_node_or_null("Farm")
		if farm != null and farm.is_node_ready():
			return farm
	return null


func _press(button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.device = 0
		event.button_index = button
		event.pressed = pressed
		root.push_input(event)
