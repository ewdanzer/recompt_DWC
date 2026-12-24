extends SceneTree
## Training and evolution end to end (docs/plano-remake-ciclo-treino.md, task 12), driven by
## remake/tests/growth_acceptance.py: Godot with a window, from the title screen, on the growth fixture's layers
## (tests/growth_layers.gd, with the Holy +7 Empty Lot), set on the farm's FarmCore as it enters the tree.
##   --run first: New game; the sheet with the controller (Y); Feed until full; Train opens the panel and Accept trains
##     until the guide shows the Holy path met; the night passes (600 game minutes a second); in the morning the
##     Botamon evolves; then the sheet and the guide are read, and the window is closed (which saves).
##   --run second: Continue; the farm, the sheet and the guide are read again.
## The fixture's species are drawn from a test art pack in the work folder (ArtPacks.packs_dir points there, never at
## the player's user://packs), so the farm never asks the ROM cache for the fixture's invented sprite sets.
## Writes <run>.json in the folder given.
##     godot --path remake/game -s res://tests/growth_acceptance.gd -- --render-1080p --save-dir DIR --run first|second
##         --out DIR

const Growth := preload("res://tests/growth_layers.gd")
const TIMEOUT_MS := 60000
const MAX_SESSIONS := 10

var _layers := {}


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var run := _arg(args, "--run")
	var out := _arg(args, "--out")
	if run not in ["first", "second"] or out.is_empty() or _arg(args, "--save-dir").is_empty():
		printerr("growth acceptance: --save-dir DIR, --run first|second and --out DIR are required")
		quit(2)
		return
	TranslationServer.set_locale("pt")
	_layers = Growth.write(out.path_join("layers"), 1440, 0, Growth.holy_lot_layer())
	ArtPacks.packs_dir = out.path_join("packs")
	_write_pack(ArtPacks.packs_dir.path_join("growth_test"), ["botamon", "koromon", "tokomon", "pagumon"])
	node_added.connect(_on_node_added)
	var title: Title = load("res://scenes/title.tscn").instantiate()
	root.add_child(title)
	current_scene = title
	await process_frame
	var summary := {"run": run}
	var continue_button: Button = title.get_node("%Continue")
	summary["continue_text"] = continue_button.text if continue_button.visible else ""
	_press(JOY_BUTTON_A)
	var farm := await _wait_for_farm()
	if farm == null:
		printerr("growth acceptance: the farm did not open")
		quit(1)
		return
	var core: FarmCore = farm.get_node("FarmCore")
	core.paused = true
	summary["layer_error"] = core.last_error()
	summary["start"] = core.snapshot()
	summary["drawn_at_start"] = farm.get_node("FarmDirector").current_species
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	if run == "first":
		await _first(farm, core, menu, summary)
	summary["snapshot"] = core.snapshot()
	summary["drawn"] = farm.get_node("FarmDirector").current_species
	_press(JOY_BUTTON_Y)
	summary["sheet"] = menu.shown()
	var guide: GuidePanel = menu.get_node("%GuidePanel")
	guide.open(core, 0, "botamon")  # the stage it came from: its cards tell the walked path
	summary["botamon_guide"] = guide.cards()
	guide.close()
	menu.close()
	if run == "first":
		root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
	var file := FileAccess.open(out.path_join(run + ".json"), FileAccess.WRITE)
	file.store_string(JSON.stringify(summary, "  "))
	file.close()
	print("growth acceptance %s: %s" % [run, JSON.stringify(summary["snapshot"])])
	farm.free()
	quit(0)


func _first(farm: Node, core: FarmCore, menu: StatusMenu, summary: Dictionary) -> void:
	_press(JOY_BUTTON_Y)
	summary["sheet_opened"] = menu.visible
	summary["sheet_before"] = menu.shown()
	var feed: Button = menu.get_node("%Feed")
	var meals := 0
	while not feed.disabled and meals < 10:
		feed.pressed.emit()
		meals += 1
	summary["meals"] = meals
	menu.get_node("%Train").pressed.emit()
	var training: TrainingPanel = menu.get_node("%TrainingPanel")
	summary["training_opened"] = training.visible
	summary["training_preview"] = training.shown()["preview"]
	var sessions := 0
	var results := []
	while sessions < MAX_SESSIONS and not _holy_met(core):
		training.get_node("%Accept").pressed.emit()
		results.append(training.shown()["result"])
		sessions += 1
	summary["sessions"] = sessions
	summary["results"] = results
	training.get_node("%Back").pressed.emit()
	menu.get_node("%Guide").pressed.emit()
	var guide: GuidePanel = menu.get_node("%GuidePanel")
	summary["guide_before_night"] = guide.cards()
	guide.back()
	summary["focus_after_guide"] = String(farm.get_viewport().gui_get_focus_owner().name) if farm.get_viewport().gui_get_focus_owner() else ""
	_press(JOY_BUTTON_B)
	summary["sheet_closed"] = not menu.visible
	var evolved := []
	core.evolved.connect(func(digimon: int, from: String, to: String) -> void:
		evolved.append({"digimon": digimon, "from": from, "to": to, "minutes": core.snapshot()["minutes"]})
		core.paused = true)
	core.minutes_per_second = 600.0
	core.paused = false
	var deadline := Time.get_ticks_msec() + TIMEOUT_MS
	while Time.get_ticks_msec() < deadline and evolved.is_empty():
		await process_frame
	await process_frame
	summary["evolved"] = evolved
	summary["notice"] = farm.get_node("Hud/Status").text


## A pack in `dir` with a one-colour sheet of two 8 x 6 cells (scale 4) for each species id.
func _write_pack(dir: String, species: Array) -> void:
	for id in species:
		var art := dir.path_join("species").path_join(id)
		DirAccess.make_dir_recursive_absolute(art)
		var image := Image.create_empty(64, 24, false, Image.FORMAT_RGBA8)
		image.fill(Color(0.4 + 0.1 * species.find(id), 0.7, 0.5))
		image.save_png(art.path_join("albedo.png"))
		_write(art.path_join("anim.json"), JSON.stringify({"scale_hd": 4, "cells": [
			{"x": 0, "y": 0, "w": 8, "h": 6, "origin_x": 4, "origin_y": 5},
			{"x": 8, "y": 0, "w": 8, "h": 6, "origin_x": 4, "origin_y": 5}],
			"animations": [{"frames": [{"cell": 0, "duration": 8}, {"cell": 1, "duration": 8}]}]}))
	_write(dir.path_join("pack.json"), JSON.stringify({"format": 1, "name": "Growth test", "version": "1",
		"author": "Tests", "license": "CC0-1.0", "species": species}))


func _write(path: String, text: String) -> void:
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()


func _holy_met(core: FarmCore) -> bool:
	var paths: Array = core.guide(0, "")["paths"]
	return not paths.is_empty() and paths[0]["to"] == "tokomon" and paths[0]["requirements"][0]["met"]


## The farm's core takes the fixture's layers before the farm's _ready (which keeps a core's preset layers).
func _on_node_added(node: Node) -> void:
	if node is FarmCore:
		node.species_json = _layers["species"]
		node.set_growth_json(_layers["evolutions"], _layers["facilities"], _layers["rules"])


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
