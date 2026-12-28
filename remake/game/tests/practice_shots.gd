extends Node
## The pictures of remake_practice_shots (remake/tests/shots.py practice; docs/plano-remake-treino.md, task 6), on the
## ROM's own layers and sprites, the new game's Digimon edited into a strong Koromon and a strong Rookie of the ROM:
## the practice's page (the field turned to the next one that favors or hinders one of them, so a mark shows), the battle between the two, and its result. Each
## saved at 1920x1080 as <name>.png in the folder after --shots-dir (run with -- --render-1080p --shots-dir DIR and
## --fixed-fps 60). It prints "ui <panel> x y w h" for the menu's and the result's panels and quits; with code 77 when
## the cache has no base layer and cannot extract it (no ROM), 1 when a step cannot be taken.

const Battle := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
## Both Digimon's record edits (as hunt_shots.gd's): a long battle, both standing for the picture.
const STRONG := {"attack": 999, "defense": 999, "speed": 999, "wisdom": 999, "max_hp": 9000, "hp": 9000}

var _dir := ""
var _farm: Node
var _frame := 0
var _busy := false


func _ready() -> void:
	preload("res://tests/own_window.gd").keep()
	var args := OS.get_cmdline_user_args()
	var at := args.find("--shots-dir")
	_dir = args[at + 1] if at >= 0 and at + 1 < args.size() else ProjectSettings.globalize_path("user://practice_shots")
	DirAccess.make_dir_recursive_absolute(_dir)
	if not RomCache.ensure(PackedStringArray()):
		print("skipped: " + RomCache.last_error)
		get_tree().quit(77)
		return
	var dir := Files._fresh("practice_shots")
	if not _make_farm(dir):
		_fail("no Rookie of the ROM with sprites")
		return
	_farm = load("res://scenes/farm.tscn").instantiate()
	_farm.save_dir = dir
	add_child(_farm)


func _process(_delta: float) -> void:
	if _farm == null or _busy:
		return
	_frame += 1
	match _frame:
		4:
			_farm.open_match()  # the friend's page, with the farm's own two as the friend's
			var friend: MatchMenu = _farm.match_menu
			var code: String = _farm.core.team_code([0, 1], [])
			friend.read_clipboard = func() -> String: return code
			friend.choose("friend")
			friend.paste_code()
			friend.friends.rename(code, "Time da Ana")
			friend.next_kept()
		14:
			await _shot("friend_page")
			_report("friend_panel", _farm.match_menu.get_node("%Panel"))
			_farm.match_menu.back()
			_farm.match_menu.close()
		20:
			_farm.open_match()
			var menu: MatchMenu = _farm.match_menu
			menu.choose("practice")
			if menu.shown()["page"] != "practice":
				_fail("the practice's page did not open: %s" % [menu.shown()])
				return
			for k in 16:  # on to the first field (after the first) that marks one of them, if any does
				menu.cycle_field()
				if menu.shown()["marks"].any(func(m: String) -> bool: return not m.is_empty()):
					break
		40:
			await _shot("practice_page")
			_report("match_panel", _farm.match_menu.get_node("%Panel"))
			_farm.match_menu.fight()
			if _farm.battle_scene == null:
				_fail("Fight did not open the battle: %s" % [_farm.match_menu.shown()])
		160:
			await _shot("practice_battle")
			_farm.battle_scene.get_node("%Skip").pressed.emit()
		180:
			var scene: BattleScene = _farm.battle_scene
			if not scene.shown()["result"]["visible"]:
				_fail("Skip did not show the result: %s" % [scene.shown()])
				return
			await _shot("practice_result")
			_report("result_panel", scene.get_node("%Result").get_node("%Panel"))
			get_tree().quit(0)


## A new game's save in `dir` on the ROM's layers, its Botamon a strong Koromon followed by a strong copy as the first
## Rookie of the ROM with sprites (both sprite sets extracted first). False when there is no such Rookie.
func _make_farm(dir: String) -> bool:
	var rookie := _rookie()
	if rookie.is_empty():
		return false
	var paths := {}
	for n in ["species", "evolutions", "facilities", "rules", "battle", "titles"]:
		paths[n] = RomCache.layer_path(n + ".json")
	var maker := Battle.core_on(paths)
	maker.start(dir)
	maker.save()
	maker.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	text = text.replace('"species": "botamon"', '"species": "koromon"').replace('"stage": 1,', '"stage": 2,')
	for key in STRONG:
		var number := RegEx.create_from_string('"%s": \\d+' % key)
		text = number.sub(text, '"%s": %d' % [key, STRONG[key]], true)
	var open := text.find("{", text.find('"digimon": ['))
	var depth := 0
	var close := open
	for i in range(open, text.length()):
		depth += 1 if text[i] == "{" else -1 if text[i] == "}" else 0
		if depth == 0:
			close = i
			break
	var one := text.substr(open, close - open + 1)
	var other := one.replace('"species": "koromon"', '"species": "%s"' % rookie["id"]).replace('"stage": 2,',
		'"stage": %d,' % int(rookie["stage"]))
	text = text.substr(0, open) + one + ",\n" + other + text.substr(close + 1)
	RomCache.ensure(PackedStringArray(["m_koromon", String(rookie["sprite_base"])]))
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	var again := Battle.core_on(paths)
	again.start(dir)
	again.save()
	again.free()
	return true


## The first Rookie of the ROM with sprites.
func _rookie() -> Dictionary:
	var layer: Variant = JSON.parse_string(FileAccess.get_file_as_string(RomCache.layer_path("species.json")))
	if not layer is Dictionary:
		return {}
	for s: Dictionary in layer.get("species", []):
		if int(s.get("stage", 0)) == 3 and not String(s.get("sprite_base", "")).is_empty():
			return s
	return {}


func _shot(name: String) -> void:
	_busy = true
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(_dir.path_join(name + ".png"))
	_busy = false


func _report(name: String, panel: Control) -> void:
	var r := panel.get_global_rect()
	print("ui %s %.1f %.1f %.1f %.1f" % [name, r.position.x, r.position.y, r.size.x, r.size.y])


func _fail(why: String) -> void:
	printerr("practice shots: " + why)
	get_tree().quit(1)
