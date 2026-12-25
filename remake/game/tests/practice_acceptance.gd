extends SceneTree
## The practice battle end to end (docs/plano-remake-treino.md, task 6), driven by remake/tests/practice_acceptance.py:
## Godot with a window, from the title screen, on the invented layers of tests/battle_layers.gd (set on the farm's
## FarmCore as it enters the tree), with a test art pack in the work folder (never the player's user://packs).
## The new game's save is made in --save-dir and edited as outside the game: its Botamon becomes two Koromon, the
## first strong and the second weak (hunt_layers.gd's STRONG and WEAK). Then, with the controller: Continue (A); the
## day's battles (X); down to the practice's row and A; up to Fight and A; in the battle A on Skip, the result read,
## A on Continue. The save is read, and the window is closed (the farm saves).
## Writes first.json in the folder given.
##     godot --path remake/game -s res://tests/practice_acceptance.gd -- --render-1080p --save-dir DIR --run first
##         --out DIR

const Battle := preload("res://tests/battle_layers.gd")
const Hunt := preload("res://tests/hunt_layers.gd")
const PACK_SPECIES := ["digitama", "botamon", "koromon", "tokomon", "pagumon", "numemon", "monzaemon", "andromon"]
const TIMEOUT_MS := 20000

var _layers := {}


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var out := _arg(args, "--out")
	var save_dir := _arg(args, "--save-dir")
	if _arg(args, "--run") != "first" or out.is_empty() or save_dir.is_empty():
		printerr("practice acceptance: --save-dir DIR, --run first and --out DIR are required")
		quit(2)
		return
	TranslationServer.set_locale("pt")
	_layers = Battle.write(out.path_join("layers"))
	ArtPacks.packs_dir = out.path_join("packs")
	_write_pack(ArtPacks.packs_dir.path_join("practice_test"), PACK_SPECIES)
	var summary := {"run": "first", "prepared": _prepare(save_dir)}
	node_added.connect(_on_node_added)
	var title: Title = load("res://scenes/title.tscn").instantiate()
	root.add_child(title)
	current_scene = title
	await process_frame
	_press(JOY_BUTTON_A)
	var farm := await _wait_for_farm()
	if farm == null:
		printerr("practice acceptance: the farm did not open")
		quit(1)
		return
	var core: FarmCore = farm.get_node("FarmCore")
	core.paused = true  # the clock stands while the test reads it; begin_practice pauses and finish_battle resumes it
	summary["layer_error"] = core.last_error()
	summary["practice"] = await _practice(farm, core)
	summary["saved"] = _saved(save_dir)
	root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
	var file := FileAccess.open(out.path_join("first.json"), FileAccess.WRITE)
	file.store_string(JSON.stringify(summary, "  "))
	file.close()
	print("practice acceptance: %s" % [summary["saved"]])
	farm.free()
	quit(0)


## The new game's save in `dir`, made by a core on the fixture's layers; its Botamon then edited into two Koromon, the
## first STRONG and the second WEAK. Returns the farm as a core on that save sees it.
func _prepare(dir: String) -> Dictionary:
	var maker := Battle.core_on(_layers)
	maker.start(dir)
	maker.save()
	maker.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	text = text.replace('"species": "botamon"', '"species": "koromon"').replace('"stage": 1', '"stage": 2')
	var open := text.find("{", text.find('"digimon": ['))
	var close := _closing(text, open)
	var record := text.substr(open, close - open + 1)
	var strong := record
	for key in Hunt.STRONG:
		strong = strong.replace(key, Hunt.STRONG[key])
	var weak := record
	for key in Hunt.WEAK:
		weak = weak.replace(key, Hunt.WEAK[key])
	_write(path, text.substr(0, open) + strong + ", " + weak + text.substr(close + 1))
	var reader := Battle.core_on(_layers)
	reader.start(dir)
	var s := reader.snapshot()
	reader.free()
	var species := []
	for d: Dictionary in s.get("digimon", []):
		species.append(d.get("species", ""))
	return {"digimon": species, "money": s.get("money", -1)}


## The index of the "}" that closes the "{" at `open`.
func _closing(text: String, open: int) -> int:
	var depth := 0
	for i in range(open, text.length()):
		if text[i] == "{":
			depth += 1
		elif text[i] == "}":
			depth -= 1
			if depth == 0:
				return i
	return -1


func _practice(farm: Node, core: FarmCore) -> Dictionary:
	var p := {"money": core.snapshot()["money"]}
	_press(JOY_BUTTON_X)  # the day's battles
	await process_frame
	var menu: MatchMenu = farm.match_menu
	p["menu_opened"] = menu.visible
	var offers: Array = menu.shown()["offers"]
	p["row"] = offers[offers.size() - 1] if not offers.is_empty() else {}
	for k in offers.size() - 1:
		_press(JOY_BUTTON_DPAD_DOWN)
		await process_frame
	_press(JOY_BUTTON_A)  # the practice's page
	await process_frame
	p["page"] = menu.shown()
	_press(JOY_BUTTON_DPAD_UP)  # from the first team button round to Fight
	await process_frame
	_press(JOY_BUTTON_A)
	await process_frame
	var scene: BattleScene = farm.battle_scene
	p["scene_opened"] = scene != null
	if scene == null:
		p["hint"] = menu.shown()["hint"]
		return p
	p["fighters"] = scene.shown()["fighters"]
	p["farm_hidden"] = not farm.visible and core.paused
	await process_frame
	_press(JOY_BUTTON_A)  # Skip has the focus
	var deadline := Time.get_ticks_msec() + TIMEOUT_MS
	while Time.get_ticks_msec() < deadline and not scene.shown()["result"]["visible"]:
		await process_frame
	p["screen"] = scene.shown()["result"]
	p["result"] = scene.result()
	_press(JOY_BUTTON_A)  # Continue
	for i in 3:
		await process_frame
	p["finished"] = farm.battle_scene == null and farm.visible
	p["paused_after"] = core.paused
	return p


## Each Digimon's battles and wins and the money, as the last save wrote them.
func _saved(dir: String) -> Dictionary:
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(dir.path_join("farm.json")))
	if not parsed is Dictionary:
		return {}
	var farm: Dictionary = parsed.get("farm", {})
	var digimon := []
	for d: Dictionary in farm.get("digimon", []):
		digimon.append({"species": d.get("species", ""), "battles": d.get("battles", -1), "wins": d.get("wins", -1)})
	return {"digimon": digimon, "money": farm.get("money", -1)}


## A pack in `dir` with a one-colour sheet of two 8 x 6 cells (scale 4) for each species id (as hunt_acceptance.gd).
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
	_write(dir.path_join("pack.json"), JSON.stringify({"format": 1, "name": "Practice test", "version": "1",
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
