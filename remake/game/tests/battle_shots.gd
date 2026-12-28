extends Node
## The pictures of remake_battle_shots (remake/tests/shots.py battle): the farm on the ROM's own layers with a Rookie
## of the ROM, the day's battles, the team, the battle at three moments (b2: the orders' menu open after the first and
## an order's balloon), the result and a replay of the battle (Replay); then (b3, docs/plano-remake-campeonato.md, task
## 10) a second farm on the championship's day with three Rookies of the ROM made very strong: the panel between the
## rounds after the first and the finale's congratulations after the fifth. Each saved at 1920x1080 as
## <name>.png in the folder after --shots-dir (run with -- --render-1080p --shots-dir DIR and --fixed-fps 60). It prints
## "ui <panel> x y w h" for the menu's, the orders', the result's and the round's panels and quits; with code 77 when the
## cache has no base layer and cannot extract it (no ROM), 1 when a step cannot be taken.

const Layers := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const SHOTS := ["menu", "team", "battle_1", "orders", "order_balloon", "battle_2", "battle_3", "result", "replay",
	"round", "finale"]
const EVENT_DAY_MINUTES := (2 * 8 + 4) * 1440 + 480  ## autumn's fifth day at 8:00

var _dir := ""
var _farm: Node
var _frame := 0
var _fight_at := -1
var _event_at := -1
var _busy := false
var _species := ""


func _ready() -> void:
	preload("res://tests/own_window.gd").keep()
	var args := OS.get_cmdline_user_args()
	var at := args.find("--shots-dir")
	_dir = args[at + 1] if at >= 0 and at + 1 < args.size() else ProjectSettings.globalize_path("user://battle_shots")
	DirAccess.make_dir_recursive_absolute(_dir)
	if not RomCache.ensure(PackedStringArray()):
		print("skipped: " + RomCache.last_error)
		get_tree().quit(77)
		return
	var species := _a_rookie()
	if species.is_empty():
		_fail("no Rookie with a battle in the base layer")
		return
	_species = species
	var save := Files._fresh("battle_shots")
	_make_farm(save, species)
	_farm = load("res://scenes/farm.tscn").instantiate()
	_farm.save_dir = save
	add_child(_farm)


func _process(_delta: float) -> void:
	if _farm == null or _busy:
		return
	_frame += 1
	if _event_at >= 0:
		_event_frame(_frame - _event_at)
		return
	var menu: MatchMenu = _farm.match_menu
	match _frame:
		20:
			_farm.open_match()
		50:
			await _shot("menu")
			_report("match_panel", menu.get_node("%Panel"))
		52:
			var open: Array = menu.shown()["offers"].filter(func(o: Dictionary) -> bool: return o["refusal"] == "")
			if open.is_empty():
				_fail("no battle the Rookie can enter today: %s" % [menu.shown()["offers"]])
				return
			menu.choose(String(open[0]["id"]))
		80:
			await _shot("team")
		82:
			menu.fight()
			if _farm.battle_scene == null:
				_fail("Fight did not open the battle: %s" % menu.shown()["hint"])
				return
			_fight_at = _frame
	if _fight_at < 0:
		return
	var scene: BattleScene = _farm.battle_scene
	match _frame - _fight_at:
		50:
			await _shot("battle_1")  # the sides walking to each other
			scene.open_orders()
		60:
			await _shot("orders")
			_report("orders_panel", scene.get_node("%OrdersMenu").get_node("Panel"))
			var menu_of_orders: OrdersMenu = scene.get_node("%OrdersMenu")
			var kinds: Array = menu_of_orders.shown()["orders"].map(func(o: Dictionary) -> String: return o["kind"])
			menu_of_orders.pick(kinds.find("retreat"))  # the starting meter pays it
			if scene.shown()["balloons"].is_empty():
				_fail("the Retreat gave no balloon: %s" % [menu_of_orders.shown()])
				return
		75:
			await _shot("order_balloon")
			scene.cycle_speed()
			scene.cycle_speed()  # 4x
		200:
			await _shot("battle_2")
		350:
			await _shot("battle_3")
			scene.skip()
		380:
			await _shot("result")
			_report("result_panel", scene.get_node("%Result").get_node("%Panel"))
			scene.get_node("%Result").get_node("%Replay").pressed.emit()
			if not scene.shown()["replay"]:
				_fail("Replay did not replay the battle")
				return
		440:
			await _shot("replay")
			_start_event()


## The second farm: the championship's day of year 3, classification 2, the Rookie three times over at 999 in every
## attribute and 9999 HP; its own farm scene in place of the first.
func _start_event() -> void:
	if _farm.battle_scene != null:
		_farm.battle_scene.queue_free()
	_farm.queue_free()
	var save := Files._fresh("battle_shots_event")
	_make_farm(save, _species, true)
	_farm = load("res://scenes/farm.tscn").instantiate()
	_farm.save_dir = save
	add_child(_farm)
	_event_at = _frame


func _event_frame(at: int) -> void:
	var menu: MatchMenu = _farm.match_menu
	match at:
		20:
			_farm.open_match()
		40:
			var line: Array = menu.shown()["offers"].filter(func(o: Dictionary) -> bool:
				return o["id"] == "event_championship")
			if line.is_empty() or line[0]["refusal"] != "":
				_fail("the championship is not open: %s" % [menu.shown()["offers"]])
				return
			menu.choose("event_championship")
		45:
			menu.fight()
			if _farm.battle_scene == null:
				_fail("Fight did not open the championship: %s" % menu.shown()["hint"])
				return
		60:
			var scene: BattleScene = _farm.battle_scene
			scene.skip()
			if not scene.shown()["round_panel"]["visible"]:
				_fail("the first round was not won: %s" % [scene.shown()["result"]])
		90:
			var scene: BattleScene = _farm.battle_scene
			await _shot("round")
			_report("round_panel", scene.get_node("%RoundPanel").get_node("%Panel"))
			for k in 4:
				scene.next_round()
				scene.skip()
			if scene.shown()["finale"].is_empty():
				_fail("the championship was not won: %s %s" % [scene.shown()["round_panel"], scene.shown()["result"]])
		130:
			await _shot("finale")
			get_tree().quit(0)


func _shot(name: String) -> void:
	_busy = true
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(_dir.path_join(name + ".png"))
	_busy = false


func _report(name: String, panel: Control) -> void:
	var r := panel.get_global_rect()
	print("ui %s %.1f %.1f %.1f %.1f" % [name, r.position.x, r.position.y, r.size.x, r.size.y])


## Agumon when the layer has it, else the first Rookie with a battle.
func _a_rookie() -> String:
	var layer: Variant = JSON.parse_string(FileAccess.get_file_as_string(RomCache.layer_path("species.json")))
	if not layer is Dictionary:
		return ""
	var rookies: Array = layer.get("species", []).filter(func(s: Dictionary) -> bool:
		return int(s.get("stage", 0)) == 3 and s.has("battle"))
	for s: Dictionary in rookies:
		if s["id"] == "agumon":
			return "agumon"
	return String(rookies[0]["id"]) if not rookies.is_empty() else ""


## The new game's farm saved in `dir` with its Digimon made `species` at stage 3, saved once more by the core (so the
## farm loads it without the "edited outside" notice). `event`: three of them, at 999 in every attribute, on the
## championship's day of year 3 with classification 2.
func _make_farm(dir: String, species: String, event := false) -> void:
	var paths := {}
	for name in ["species", "evolutions", "facilities", "rules", "battle", "titles"]:
		paths[name] = RomCache.layer_path(name + ".json")
	var maker := Layers.core_on(paths)
	maker.start(dir)
	maker.save()
	maker.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	text = text.replace('"species": "botamon"', '"species": "%s"' % species).replace('"stage": 1', '"stage": 3')
	# HP enough to last against the day's opponents (the first open battle may be against Megas)
	var hp := RegEx.create_from_string('"(max_)?hp": \\d+')
	text = hp.sub(text, '"$1hp": 9999', true)
	if event:
		var list := text.find("[", text.find('"digimon":'))
		var open := text.find("{", list)
		var depth := 0
		var close := open
		for i in range(open, text.length()):
			depth += 1 if text[i] == "{" else -1 if text[i] == "}" else 0
			if depth == 0:
				close = i
				break
		var one := text.substr(open, close - open + 1)
		text = text.substr(0, open) + ",\n".join([one, one, one]) + text.substr(close + 1)
		var stats := RegEx.create_from_string('"(attack|defense|wisdom|speed)": \\d+')
		text = stats.sub(text, '"$1": 999', true)
		text = text.replace('"minutes": 520,', '"minutes": %d,' % EVENT_DAY_MINUTES).replace('"year": 0', '"year": 3')
		text = text.replace('"classification": 0', '"classification": 2')
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	var again := Layers.core_on(paths)
	again.start(dir)
	again.save()
	again.free()


func _fail(why: String) -> void:
	printerr("battle shots: " + why)
	get_tree().quit(1)
