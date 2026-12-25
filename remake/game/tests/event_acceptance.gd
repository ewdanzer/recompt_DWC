extends SceneTree
## The championship end to end (docs/plano-remake-campeonato.md, task 10), driven by remake/tests/event_acceptance.py:
## Godot with a window, from the title screen, on the battle fixture's layers (tests/battle_layers.gd: the championship
## of 5 rounds and 30 000 bits), set on the farm's FarmCore as it enters the tree, with a test art pack in the work
## folder (never the player's user://packs).
##   --run first: the save is made first, in --save-dir: the new game's farm with three strong Numemon (the fixture's
##     Rookie), the fourth year (year 3), autumn's fifth day at 8:00, classification 2. Then, only with the controller:
##     Continue; Fight (X), the championship, the team the menu proposes (the three), Fight; each round at 4x (the
##     shoulder twice) to its end and, between the rounds, "Next round" (A); at the end the finale: A on the
##     congratulations, A on the credits; on the result, Continue (A). The farm is read, and the window is closed.
##   --run second: Continue; the farm is read again.
## Writes <run>.json in the folder given.
##     godot --path remake/game -s res://tests/event_acceptance.gd -- --render-1080p --save-dir DIR --run first|second
##         --out DIR

const Layers := preload("res://tests/battle_layers.gd")
const EVENT := "event_championship"
const ROUNDS := 5
const PACK_SPECIES := ["digitama", "botamon", "koromon", "tokomon", "pagumon", "numemon", "monzaemon", "andromon"]
const TIMEOUT_MS := 60000
const EVENT_DAY_MINUTES := (2 * 8 + 4) * 1440 + 480  ## autumn's fifth day at 8:00 (ov010:0x02119950)
## the Digimon made a strong Numemon (as battle_acceptance.gd's, stronger), and the date, the year and the classification
const EDITS := {'"species": "botamon"': '"species": "numemon"', '"stage": 1,': '"stage": 3,',
	'"hp": 320,': '"hp": 9999,', '"max_hp": 320,': '"max_hp": 9999,', '"attack": 10,': '"attack": 400,',
	'"defense": 11,': '"defense": 400,', '"speed": 11,': '"speed": 400,',
	'"minutes": 520,': '"minutes": %d,' % EVENT_DAY_MINUTES, '"year": 0': '"year": 3',
	'"classification": 0': '"classification": 2'}

var _layers := {}


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var run := _arg(args, "--run")
	var out := _arg(args, "--out")
	var save_dir := _arg(args, "--save-dir")
	if run not in ["first", "second"] or out.is_empty() or save_dir.is_empty():
		printerr("event acceptance: --save-dir DIR, --run first|second and --out DIR are required")
		quit(2)
		return
	TranslationServer.set_locale("pt")
	_layers = Layers.write(out.path_join("layers"))
	ArtPacks.packs_dir = out.path_join("packs")
	_write_pack(ArtPacks.packs_dir.path_join("event_test"), PACK_SPECIES)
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
		printerr("event acceptance: the farm did not open")
		quit(1)
		return
	var core: FarmCore = farm.get_node("FarmCore")
	core.paused = true
	summary["layer_error"] = core.last_error()
	summary["start"] = core.snapshot()
	if run == "first":
		summary["event"] = await _championship(farm, core)
	summary["snapshot"] = core.snapshot()
	if run == "first":
		root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
	var file := FileAccess.open(out.path_join(run + ".json"), FileAccess.WRITE)
	file.store_string(JSON.stringify(summary, "  "))
	file.close()
	print("event acceptance %s: classification %d, rank %d, money %d" % [run, summary["snapshot"]["classification"],
		summary["snapshot"]["rank"], summary["snapshot"]["money"]])
	farm.free()
	quit(0)


## The save in `dir`: the new game's farm on the fixture's layers with its Digimon three times over, each the strong
## Numemon of EDITS, on the championship's day; saved again by a core so that it loads without the "edited outside"
## notice. Returns the farm as the core then sees it.
func _prepare(dir: String) -> Dictionary:
	var maker := Layers.core_on(_layers)
	maker.start(dir)
	maker.save()
	maker.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	var list := text.find("[", text.find('"digimon":'))
	var open := text.find("{", list)
	var close := _matching(text, open)
	var one := text.substr(open, close - open + 1)
	text = text.substr(0, open) + ",\n".join([one, one, one]) + text.substr(close + 1)
	for key in EDITS:
		text = text.replace(key, EDITS[key])
	_write(path, text)
	var again := Layers.core_on(_layers)
	again.start(dir)
	again.save()
	var s := again.snapshot()
	again.free()
	return s


## The index of the brace that closes the one at `open` (the save's strings hold no braces).
func _matching(text: String, open: int) -> int:
	var depth := 0
	for i in range(open, text.length()):
		if text[i] == "{":
			depth += 1
		elif text[i] == "}":
			depth -= 1
			if depth == 0:
				return i
	return -1


func _championship(farm: Node, core: FarmCore) -> Dictionary:
	var event := {}
	var before: Dictionary = core.snapshot()
	_press(JOY_BUTTON_X)
	await process_frame
	var menu: MatchMenu = farm.match_menu
	event["menu_opened"] = menu.visible
	event["offers"] = menu.shown()["offers"]
	menu.choose(EVENT)
	var team := menu.shown()
	event["team"] = team["team"]
	event["members"] = team["members"]
	event["fight_disabled"] = team["fight_disabled"]
	menu.get_node("%Fight").pressed.emit()
	await process_frame
	var scene: BattleScene = farm.battle_scene
	event["scene_opened"] = scene != null
	if scene == null:
		event["hint"] = menu.shown()["hint"]
		return event
	event["farm_hidden"] = not farm.visible
	# the farm extracts each next round's sprite sets (farm.gd); with this test's pack nothing is missing
	event["rounds_announced_to_farm"] = scene.round_starting.get_connections().any(func(c: Dictionary) -> bool:
		return (c["callable"] as Callable).get_object() == farm)
	var rounds := []
	for k in ROUNDS:
		var one := {"fighters": scene.shown()["fighters"]}
		for i in 2:
			_press(JOY_BUTTON_LEFT_SHOULDER)
			await process_frame
		one["speed"] = scene.shown()["speed"]
		var deadline := Time.get_ticks_msec() + TIMEOUT_MS
		while Time.get_ticks_msec() < deadline and not _between(scene):
			await process_frame
		var shown := scene.shown()
		one["clock"] = shown["clock"]
		one["panel"] = shown["round_panel"]
		one["finale"] = shown["finale"]
		one["result"] = shown["result"]
		rounds.append(one)
		if not shown["round_panel"]["visible"]:
			break
		_press(JOY_BUTTON_A)  # "Next round", the panel's focus
		await process_frame
		one["next_started"] = not scene.shown()["round_panel"]["visible"] and not scene.shown()["over"]
	event["rounds"] = rounds
	_press(JOY_BUTTON_A)  # the congratulations
	await process_frame
	event["after_first_a"] = scene.shown()["finale"]
	_press(JOY_BUTTON_A)  # the credits
	await process_frame
	var shown := scene.shown()
	event["finale_after"] = shown["finale"]
	event["screen"] = shown["result"]
	event["result"] = scene.result()
	_press(JOY_BUTTON_A)  # Continue
	for i in 3:
		await process_frame
	core.paused = true
	event["finished"] = farm.battle_scene == null and farm.visible
	var after: Dictionary = core.snapshot()
	event["money"] = [before["money"], after["money"]]
	event["saved"] = _saved(core)
	return event


## The round's end is on the screen: the panel between the rounds, the finale or the result.
func _between(scene: BattleScene) -> bool:
	var s := scene.shown()
	return s["round_panel"]["visible"] or not s["finale"].is_empty() or s["result"]["visible"]


## The save's farm as the event's end wrote it: classification, rank and money.
func _saved(core: FarmCore) -> Dictionary:
	var dir := _arg(OS.get_cmdline_user_args(), "--save-dir")
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(dir.path_join("farm.json")))
	if not parsed is Dictionary:
		return {}
	var farm: Dictionary = parsed.get("farm", {})
	return {"classification": farm.get("classification"), "rank": farm.get("rank"), "money": farm.get("money")}


## A pack in `dir` with a one-colour sheet of two 8 x 6 cells (scale 4) for each species id.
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
	_write(dir.path_join("pack.json"), JSON.stringify({"format": 1, "name": "Event test", "version": "1",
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
