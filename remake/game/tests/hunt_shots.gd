extends Node
## The pictures of remake_hunt_shots (remake/tests/shots.py hunt; docs/plano-remake-caca.md, tasks 14 and 19), on the
## ROM's own layers and sprites, the new game's Digimon edited into a strong Koromon (the partner): the gates' screen,
## the first gate's field by day, the fight with a wild one, the field again with it down, its scan halfway, the end
## of the hunt with the one caught, the same field at night (a second farm, at 15:00), and a farm with three Digimon.
## Each saved at 1920x1080 as <name>.png in the folder after --shots-dir (run with -- --render-1080p --shots-dir DIR
## and --fixed-fps 60). It prints "ui <panel> x y w h" for the gates' and the end's panels and quits; with code 77
## when the cache has no base layer and cannot extract it (no ROM), 1 when a step cannot be taken.

const Battle := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const SHOTS := ["gates", "field_day", "fight", "wild_down", "scan", "hunt_end", "field_night", "farm_three"]
## The partner's record edits: far above the first gate's wild ones, so the fight is won.
const STRONG := {"attack": 999, "defense": 999, "speed": 999, "wisdom": 999, "max_hp": 9000, "hp": 9000}

var _dir := ""
var _farm: Node
var _frame := 0
var _stage := "day"
var _busy := false
var _wild := -1  ## the one fought and scanned


func _ready() -> void:
	preload("res://tests/own_window.gd").keep()
	var args := OS.get_cmdline_user_args()
	var at := args.find("--shots-dir")
	_dir = args[at + 1] if at >= 0 and at + 1 < args.size() else ProjectSettings.globalize_path("user://hunt_shots")
	DirAccess.make_dir_recursive_absolute(_dir)
	if not RomCache.ensure(PackedStringArray()):
		print("skipped: " + RomCache.last_error)
		get_tree().quit(77)
		return
	_open_farm("hunt_shots_day", 540, [])


func _process(_delta: float) -> void:
	if _farm == null or _busy:
		return
	_frame += 1
	match _stage:
		"day":
			await _day()
		"night":
			await _night()
		"three":
			await _three()


func _day() -> void:
	match _frame:
		20:
			_farm.open_hunt()
		40:
			await _shot("gates")
			_report("gate_panel", _farm.gate_menu.get_node("%Panel"))
			_farm.gate_menu.enter()
			if _farm.hunt_scene == null:
				_fail("Enter did not open the hunt: %s" % [_farm.gate_menu.shown()])
		90:
			await _shot("field_day")
			var scene: HuntScene = _farm.hunt_scene
			_wild = _fightable(scene)
			if _wild < 0:
				_fail("no wild one to fight: %s" % [scene.hunt.snapshot()["wild"]])
				return
			_alone_in_front(scene, _wild)
			scene.input_override = {"act": false}
		92:
			_farm.hunt_scene.input_override = {"act": true}
		94:
			var scene: HuntScene = _farm.hunt_scene
			scene.input_override = {"act": false}
			if scene.fight_scene() == null:
				_fail("A did not open the fight: %s" % [scene.shown()])
		100:
			await _shot("fight")  # its first moments, before the strong partner's first blow
		180:
			_farm.hunt_scene.fight_scene().skip()
		186:
			_press(JOY_BUTTON_A)  # the result's Continue
		200:
			var scene: HuntScene = _farm.hunt_scene
			if scene.fight_scene() != null or not scene.hunt.snapshot()["wild"][_wild]["down"]:
				_fail("the fight did not leave the wild one down: %s" % [scene.shown()])
				return
			await _shot("wild_down")
		202:
			_farm.hunt_scene.input_override = {"act": true}
		204:
			var scene: HuntScene = _farm.hunt_scene
			scene.input_override = {"act": false}
			if not scene.shown()["scanning"]:
				_fail("A did not scan the wild one down: %s" % [scene.shown()])
		234:
			await _shot("scan")
		280:
			var scene: HuntScene = _farm.hunt_scene
			if scene.shown()["scanning"] or scene.shown()["card"] != 1:
				_fail("the scan did not end on the card: %s" % [scene.shown()])
				return
			scene._open_menu()
			scene.answer_menu(true)
		310:
			var scene: HuntScene = _farm.hunt_scene
			var end: HuntEnd = scene.get_node("Hud/HuntEnd")
			if end.shown()["rows"].is_empty():
				_fail("nothing on the card: %s" % [end.shown()])
				return
			await _shot("hunt_end")
			_report("end_panel", end.get_node("%Panel"))
			end.back()
		330:
			_next("night")
			_open_farm("hunt_shots_night", 900, [])


func _night() -> void:
	match _frame:
		20:
			_farm.open_hunt()
		30:
			_farm.gate_menu.enter()
			if _farm.hunt_scene == null:
				_fail("Enter did not open the night's hunt: %s" % [_farm.gate_menu.shown()])
				return
			if not _farm.hunt_scene.hunt.snapshot()["night"]:
				_fail("the first gate is not at night at 15:00")
		80:
			await _shot("field_night")
			_farm.hunt_scene.answer_menu(true)
			_farm.hunt_scene._open_menu()
			_farm.hunt_scene.answer_menu(true)
			_farm.hunt_scene.get_node("Hud/HuntEnd").back()
		100:
			_next("three")
			_open_farm("hunt_shots_three", 540, _three_species())


func _three() -> void:
	if _frame == 90:
		var shown: Array = _farm.director.pen_sprites()
		if shown.size() != 3:  # pen_sprites: the farm's own Digimon and the two others
			_fail("the farm draws %d Digimon, not 3" % shown.size())
			return
		await _shot("farm_three")
		get_tree().quit(0)


func _next(stage: String) -> void:
	if _farm.hunt_scene != null:
		_farm.hunt_scene.queue_free()
	_farm.queue_free()
	_farm = null
	_stage = stage
	_frame = 0


## The farm scene on the ROM's layers, on a new game's save at `minute`, its Digimon a strong Koromon (the hunt's
## partner) copied once for each species of `extra` (their sprite sets extracted first, so the pen draws them at once).
func _open_farm(name: String, minute: int, extra: Array) -> void:
	# a folder for each scene that extends this one: the suite runs them side by side
	var scene: String = get_script().resource_path.get_file().get_basename()
	var dir := Files._fresh(name.replace("hunt_shots", scene))
	_make_farm(dir, minute, extra)
	_farm = load("res://scenes/farm.tscn").instantiate()
	_farm.save_dir = dir
	add_child(_farm)


func _make_farm(dir: String, minute: int, extra: Array) -> void:
	var paths := {}
	for n in ["species", "evolutions", "facilities", "rules", "battle", "titles"]:
		paths[n] = RomCache.layer_path(n + ".json")
	var maker := Battle.core_on(paths)
	maker.start(dir)
	maker.save()
	maker.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	text = text.replace('"minutes": 520,', '"minutes": %d,' % minute)
	text = text.replace('"species": "botamon"', '"species": "koromon"').replace('"stage": 1,', '"stage": 2,')
	for key in STRONG:
		var number := RegEx.create_from_string('"%s": \\d+' % key)
		text = number.sub(text, '"%s": %d' % [key, STRONG[key]], true)
	RomCache.ensure(PackedStringArray(["m_koromon"]))
	if not extra.is_empty():
		var open := text.find("{", text.find('"digimon": ['))
		var depth := 0
		var close := open
		for i in range(open, text.length()):
			depth += 1 if text[i] == "{" else -1 if text[i] == "}" else 0
			if depth == 0:
				close = i
				break
		var one := text.substr(open, close - open + 1)
		var copies := PackedStringArray([one])
		var bases := PackedStringArray()
		for s: Dictionary in extra:
			copies.append(one.replace('"species": "koromon"', '"species": "%s"' % s["id"]).replace('"stage": 2,',
				'"stage": %d,' % int(s["stage"])))
			bases.append(String(s["sprite_base"]))
		text = text.substr(0, open) + ",\n".join(copies) + text.substr(close + 1)
		RomCache.ensure(bases)
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	var again := Battle.core_on(paths)
	again.start(dir)
	again.save()
	again.free()


## Two Rookies of the ROM with sprites, for the farm of three.
func _three_species() -> Array:
	var layer: Variant = JSON.parse_string(FileAccess.get_file_as_string(RomCache.layer_path("species.json")))
	if not layer is Dictionary:
		return []
	var out := []
	for s: Dictionary in layer.get("species", []):
		if int(s.get("stage", 0)) == 3 and not String(s.get("sprite_base", "")).is_empty():
			out.append(s)
		if out.size() == 2:
			break
	return out


## The first wild one the rank allows that fights (not a Baby).
func _fightable(scene: HuntScene) -> int:
	var wild: Array = scene.hunt.snapshot()["wild"]
	for i in wild.size():
		if not wild[i]["too_strong"] and not wild[i]["caught"] and wild[i]["can_fight"]:
			return i
	return -1


## Puts wild `i` 3 m in front of the tamer, the others away behind it, and stops them wandering.
func _alone_in_front(scene: HuntScene, i: int) -> void:
	scene.wander = false
	scene.set_tamer(Vector2(-4, 1), Vector2(1, 0))
	var nodes := scene.wild_sprites()
	for k in nodes.size():
		if k != i:
			nodes[k].position.x = clampf(nodes[k].position.x, -24.0, -12.0)
	nodes[i].position = Vector3(-1, 0, 1)


func _press(button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.device = 0
		event.button_index = button
		event.pressed = pressed
		get_viewport().push_input(event)


func _shot(name: String) -> void:
	_busy = true
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(_dir.path_join(name + ".png"))
	_busy = false


func _report(name: String, panel: Control) -> void:
	var r := panel.get_global_rect()
	print("ui %s %.1f %.1f %.1f %.1f" % [name, r.position.x, r.position.y, r.size.x, r.size.y])


func _fail(why: String) -> void:
	printerr("hunt shots: " + why)
	get_tree().quit(1)
