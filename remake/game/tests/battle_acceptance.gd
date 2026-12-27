extends SceneTree
## The battle end to end (docs/plano-remake-batalha.md, task 19), driven by remake/tests/battle_acceptance.py: Godot
## with a window, from the title screen, on the battle fixture's layers (tests/battle_layers.gd), set on the farm's
## FarmCore as it enters the tree; the fixture's species are drawn from a test art pack in the work folder
## (ArtPacks.packs_dir points there, never at the player's user://packs), so nothing asks the ROM cache.
##   --run first: the save is made first, in --save-dir: the new game's farm with a strong Numemon (the fixture's
##     Rookie: attack 40, HP 1500, 2 battles), rank 0, on the morning of the first title (the new game's own day), its
##     stage clock set so that its deadline falls on spring day 8 at 18:01 counting minutes at the base only (a battle
##     adds its own units when the base opens, core::come_home: the three titles bring it some hours earlier, still
##     after the third). Then: Continue; for
##     the Spring Cup (day 1), the Rookie Cup (day 5) and the Bloom Cup (day 8): Fight (controller X), the title, the
##     team of one, Fight, the battle at 4x (the controller's shoulder, twice) to its end, the result, Continue (A);
##     in the Rookie Cup, before 4x, b2's orders (docs/plano-remake-ordens.md, task 9): Y opens them, A gives the one
##     with the focus (Retreat, the only one the starting meter pays) to the Numemon, whose balloon is read; on the
##     result, left and A take Replay, the replay plays at 4x to its end and the same result comes back;
##     Rest on the sheet until full (the button disabled, with its reason, when nothing is missing); the days pass
##     (600 game minutes a second) to the next title's morning. Rank 1 comes with the second title, rank 2 with the
##     third. Then the deadline passes: the Numemon evolves into the Monzaemon (the fixture's Champion, which rank 2
##     allows) instead of going back to an egg; the sheet and the farm are read, and the window is closed (which saves).
##   --run second: Continue; the farm, its rank, its titles and the sheet are read again.
## Writes <run>.json in the folder given.
##     godot --path remake/game -s res://tests/battle_acceptance.gd -- --render-1080p --save-dir DIR --run first|second
##         --out DIR

const Layers := preload("res://tests/battle_layers.gd")
const TITLES := [["title_0", 1], ["title_1", 5], ["title_3", 8]]  ## each title fought and its day of spring
## The title of b2's orders and Replay: the Rookie Cup, 1 vs 1. In the 1 vs 3 Spring Cup a Retreat at the start backs
## the Numemon into its wall, where the three rivals reach it together and the battle is lost (docs/notes/ordens.md).
const ORDERS_TITLE := "title_1"
const PACK_SPECIES := ["digitama", "botamon", "koromon", "tokomon", "pagumon", "numemon", "monzaemon", "andromon"]
const TIMEOUT_MS := 60000
## The new game's 08:40 of day 1 plus 7204 counters is spring day 8 at 18:01 (ticks on the odd minutes from 07:03 to
## 21:59, core::tick_minute: 400 on day 1 from 08:41, 6 x 449 on days 2-7, 330 on day 8 up to 18:01; and 7 nights of
## kNightCounters 540): the Numemon's deadline of 11520 is passed then (core::deadline_at), after the Bloom Cup.
const STAGE_CLOCK := 4317
const EDITS := {'"species": "botamon"': '"species": "numemon"', '"stage": 1,': '"stage": 3,',
	'"stage_clock": 13,': '"stage_clock": %d,' % STAGE_CLOCK, '"hp": 320,': '"hp": 1500,',
	'"max_hp": 320,': '"max_hp": 1500,', '"attack": 10,': '"attack": 40,', '"defense": 11,': '"defense": 5,',
	'"battles": 0,': '"battles": 2,'}

var _layers := {}


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var run := _arg(args, "--run")
	var out := _arg(args, "--out")
	var save_dir := _arg(args, "--save-dir")
	if run not in ["first", "second"] or out.is_empty() or save_dir.is_empty():
		printerr("battle acceptance: --save-dir DIR, --run first|second and --out DIR are required")
		quit(2)
		return
	TranslationServer.set_locale("pt")
	_layers = Layers.write(out.path_join("layers"))
	ArtPacks.packs_dir = out.path_join("packs")
	_write_pack(ArtPacks.packs_dir.path_join("battle_test"), PACK_SPECIES)
	var summary := {"run": run}
	if run == "first":
		summary["prepared"] = _prepare(save_dir)
	node_added.connect(_on_node_added)
	var title: Title = load("res://scenes/title.tscn").instantiate()
	root.add_child(title)
	current_scene = title
	await process_frame
	var continue_button: Button = title.get_node("%Continue")
	summary["continue_text"] = continue_button.text if continue_button.visible else ""
	_press(JOY_BUTTON_A)
	var farm := await _wait_for_farm()
	if farm == null:
		printerr("battle acceptance: the farm did not open")
		quit(1)
		return
	var core: FarmCore = farm.get_node("FarmCore")
	core.paused = true
	summary["layer_error"] = core.last_error()
	summary["start"] = core.snapshot()
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	if run == "first":
		await _first(farm, core, menu, summary)
	summary["snapshot"] = core.snapshot()
	summary["drawn"] = farm.get_node("FarmDirector").current_species
	_press(JOY_BUTTON_Y)
	summary["sheet"] = menu.shown()
	menu.close()
	if run == "first":
		root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
	var file := FileAccess.open(out.path_join(run + ".json"), FileAccess.WRITE)
	file.store_string(JSON.stringify(summary, "  "))
	file.close()
	print("battle acceptance %s: rank %d, titles %s" % [run, summary["snapshot"]["rank"],
		summary["snapshot"]["titles_won"].map(func(t: Dictionary) -> String: return t["id"])])
	farm.free()
	quit(0)


## The save in `dir`: the new game's farm on the fixture's layers, its Digimon made the Numemon of EDITS, saved again by
## a core so that it loads without the "edited outside" notice. Returns the farm as the core then sees it.
func _prepare(dir: String) -> Dictionary:
	var maker := Layers.core_on(_layers)
	maker.start(dir)
	maker.save()
	maker.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	for key in EDITS:
		text = text.replace(key, EDITS[key])
	_write(path, text)
	var again := Layers.core_on(_layers)
	again.start(dir)
	again.save()
	var s := again.snapshot()
	again.free()
	return s


func _first(farm: Node, core: FarmCore, menu: StatusMenu, summary: Dictionary) -> void:
	var fights := []
	for t in TITLES:
		var fight := {"id": t[0], "day": t[1]}
		fights.append(fight)
		fight["reached"] = await _skip_to(core, t[1])
		if not fight["reached"]:
			break
		await _fight(farm, core, String(t[0]), fight, t[0] == ORDERS_TITLE)
		if not fight.get("finished", false):
			break
		await _rest(core, menu, fight)
		fight["deadline_after"] = core.snapshot()["digimon"][0]["deadline"]  # only minutes at the base are left
	summary["fights"] = fights
	# the deadline: within the next day, the Numemon evolves (or goes back to an egg)
	var outcome := []
	core.evolved.connect(func(_digimon: int, from: String, to: String) -> void:
		outcome.append({"evolved": true, "from": from, "to": to, "when": _when(core)})
		core.paused = true)
	core.lost.connect(func(_digimon: int, egg: String, _neglected: bool) -> void:
		outcome.append({"evolved": false, "egg": egg, "when": _when(core)})
		core.paused = true)
	await _run_until(core, func() -> bool: return not outcome.is_empty())
	summary["deadline"] = outcome
	await process_frame
	summary["notice"] = farm.get_node("Hud/Status").text


## Lets the farm's days pass (600 game minutes a second) to `day`'s morning, from 07:00 (a title's hours); false when
## the day went by.
func _skip_to(core: FarmCore, day: int) -> bool:
	var at := func() -> int: return int(core.snapshot()["minutes"]) / 1440 + 1
	if at.call() == day and int(core.snapshot()["minute_of_day"]) >= 420:
		return true
	await _run_until(core, func() -> bool: return at.call() > day or (at.call() == day and
		int(core.snapshot()["minute_of_day"]) >= 420))
	return at.call() == day


## Fight on the HUD's menu, the title `id`, the team the menu proposes (one Digimon), the battle at 4x to its end, the
## result and Continue; with `orders`, a Retreat at the start and Replay on the result.
func _fight(farm: Node, core: FarmCore, id: String, fight: Dictionary, orders := false) -> void:
	var before: Dictionary = core.snapshot()
	_press(JOY_BUTTON_X)
	await process_frame
	var menu: MatchMenu = farm.match_menu
	fight["menu_opened"] = menu.visible
	fight["offers"] = menu.shown()["offers"]
	menu.choose(id)
	var team := menu.shown()
	fight["team"] = team["team"]
	fight["members"] = team["members"]
	fight["rivals"] = team["rivals"]
	fight["fight_disabled"] = team["fight_disabled"]
	menu.get_node("%Fight").pressed.emit()
	await process_frame
	var scene: BattleScene = farm.battle_scene
	fight["scene_opened"] = scene != null
	if scene == null:
		fight["hint"] = menu.shown()["hint"]
		return
	fight["fighters"] = scene.shown()["fighters"]
	fight["farm_hidden"] = not farm.visible
	var fought := []
	if orders:
		scene.battle.battle_event.connect(func(e: Dictionary) -> void: fought.append(scene.event_line(e)))
		_press(JOY_BUTTON_Y)
		fight["orders_menu"] = (scene.get_node("%OrdersMenu") as OrdersMenu).shown()
		_press(JOY_BUTTON_A)
		fight["order_given"] = {"balloons": scene.shown()["balloons"], "menu_open": scene.shown()["orders_open"],
			"order": scene.battle.snapshot()["fighters"][0]["order"], "meter": scene.shown()["meter"]}
	for i in 2:
		_press(JOY_BUTTON_LEFT_SHOULDER)
		await process_frame
	fight["speed"] = scene.shown()["speed"]
	var deadline := Time.get_ticks_msec() + TIMEOUT_MS
	while Time.get_ticks_msec() < deadline and not scene.shown()["result"]["visible"]:
		await process_frame
	var shown := scene.shown()
	fight["clock"] = shown["clock"]
	fight["log"] = shown["log"]
	fight["screen"] = shown["result"]
	fight["result"] = scene.result()
	if orders:
		await _replay(scene, core, fight, fought)
	_press(JOY_BUTTON_A)
	for i in 3:
		await process_frame
	core.paused = true
	fight["finished"] = farm.battle_scene == null and farm.visible
	var after: Dictionary = core.snapshot()
	fight["home"] = _when(core)
	fight["rank"] = after["rank"]
	fight["titles_won"] = after["titles_won"].map(func(t: Dictionary) -> String: return t["id"])
	fight["money"] = [before["money"], after["money"]]
	fight["hp"] = [after["digimon"][0]["hp"], after["digimon"][0]["max_hp"]]
	fight["battles"] = after["digimon"][0]["battles"]


## On the result: left and A take Replay (the farm waits meanwhile); the shoulder twice; to the end, where the result
## comes back. `fought`: the lines of the battle's events, which the replay's must end with.
func _replay(scene: BattleScene, core: FarmCore, fight: Dictionary, fought: Array) -> void:
	_press(JOY_BUTTON_DPAD_LEFT)
	_press(JOY_BUTTON_A)
	var replayed := []
	fight["replay_opened"] = scene.shown()["replay"]
	fight["farm_waits"] = core.paused
	if not scene.shown()["replay"]:
		return
	scene.battle.battle_event.connect(func(e: Dictionary) -> void: replayed.append(scene.event_line(e)))
	for i in 2:
		_press(JOY_BUTTON_LEFT_SHOULDER)
		await process_frame
	fight["replay_speed"] = scene.shown()["speed"]
	var deadline := Time.get_ticks_msec() + TIMEOUT_MS
	while Time.get_ticks_msec() < deadline and not scene.shown()["result"]["visible"]:
		await process_frame
	var order := tr("LOG_ORDER") % ["Numemon", tr("ORDER_RETREAT")]
	fight["replay_screen"] = scene.shown()["result"]
	fight["replay_lines"] = [fought.size(), replayed.size()]
	fight["order_line"] = [fought.has(order), replayed.has(order)]
	fight["replay_log_matches"] = not fought.is_empty() and replayed.size() >= fought.size() and \
		replayed.slice(replayed.size() - fought.size()) == fought
	fight["farm_after_replay"] = not core.paused


## Rest on the sheet until full, the farm's minutes running (600 a second) until it wakes by itself; with nothing
## missing, the button's state is read instead.
func _rest(core: FarmCore, menu: StatusMenu, fight: Dictionary) -> void:
	_press(JOY_BUTTON_Y)
	var rest: Button = menu.get_node("%Rest")
	fight["rest_button"] = {"text": rest.text, "disabled": rest.disabled, "hint": rest.tooltip_text}
	if rest.disabled:
		_press(JOY_BUTTON_B)
		return
	rest.pressed.emit()
	fight["resting"] = core.snapshot()["digimon"][0]["resting"]
	fight["button_while_resting"] = rest.text
	_press(JOY_BUTTON_B)
	var start := int(core.snapshot()["minutes"])
	await _run_until(core, func() -> bool: return not core.snapshot()["digimon"][0]["resting"])
	var d: Dictionary = core.snapshot()["digimon"][0]
	fight["rested"] = {"minutes": int(core.snapshot()["minutes"]) - start, "hp": d["hp"], "max_hp": d["max_hp"],
		"tp": d["tp"], "max_tp": d["max_tp"], "resting": d["resting"]}


## The farm's minutes run (600 a second) until `done` (or a minute's timeout), then it is paused.
func _run_until(core: FarmCore, done: Callable) -> void:
	core.minutes_per_second = 600.0
	core.paused = false
	var deadline := Time.get_ticks_msec() + TIMEOUT_MS
	while Time.get_ticks_msec() < deadline and not done.call():
		_care(core)
		await process_frame
	core.paused = true


## A player's day: without it the days between the titles leave it hungry, dirty and in the end sick.
func _care(core: FarmCore) -> void:
	core.clean(0)
	var d: Dictionary = core.snapshot()["digimon"][0]
	if d["satiety"] < 3 and int(d["food_on_floor"]) == 0:
		core.feed(0)
	if d["injured"]:
		core.cure(0, "bandage")


func _when(core: FarmCore) -> Dictionary:
	var s := core.snapshot()
	return {"day": int(s["minutes"]) / 1440 + 1, "minute_of_day": s["minute_of_day"]}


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
	_write(dir.path_join("pack.json"), JSON.stringify({"format": 1, "name": "Battle test", "version": "1",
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
