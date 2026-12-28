## Letting a Digimon go (docs/desenho-remake-fazenda.md, "Despedir-se"): the sheet's button, its question and the farm
## after it.
extends RefCounted

const Fusion := preload("res://tests/test_fusion_panel.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


static func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		printerr("  failed: ", what)
	return ok


func _core(name: String, species: Array) -> FarmCore:
	return Fusion.new()._core("farewell_" + name, species)


func _press(button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.button_index = button
		event.pressed = pressed
		_tree().root.push_input(event)
	await _tree().process_frame


func _species(core: FarmCore) -> Array:
	return core.snapshot()["digimon"].map(func(d: Dictionary) -> String: return d["species"])


func test_the_core_lets_go_and_saves() -> bool:
	var core := _core("core", ["koromon", "tokomon", "pagumon"])
	var left := []
	core.left.connect(func(index: int) -> void: left.append(index))
	var ok := _check(core.let_go_refusal(0) == "" and core.let_go_refusal(3) == "no_such_digimon"
		and core.let_go(-1) == "no_such_digimon" and left.is_empty(), "refused")
	var battle := core.begin_practice(PackedInt32Array([2]), PackedInt32Array([1]), PackedStringArray(), PackedStringArray(), 0)
	ok = _check(core.let_go(0) == "busy" and core.let_go_refusal(0) == "busy", "in a battle") and ok
	battle.skip()
	core.finish_battle(battle)
	battle.free()
	ok = _check(core.let_go(0) == "" and left == [0] and _species(core) == ["tokomon", "pagumon"], _species(core)) and ok
	var saved: Dictionary = JSON.parse_string(Files._read("user://test_save_fusion_farewell_core/farm.json"))
	ok = _check(saved["farm"]["digimon"].size() == 2 and saved["last_battle"]["sides"][0][0]["digimon"] == 1, "saved") and ok
	core.let_go(0)
	ok = _check(core.let_go_refusal(0) == "last_digimon" and core.let_go(0) == "last_digimon"
		and _species(core) == ["pagumon"], "the last one stays") and ok
	core.free()
	return ok


func test_the_sheet_asks_first() -> bool:
	var core := _core("sheet", ["koromon", "tokomon"])
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	menu.core = core
	_tree().root.add_child(menu)
	menu.digimon_index = 1
	menu.digimon_count = 2
	menu.show_digimon(core.snapshot()["digimon"][1], 540, 0)
	await _tree().process_frame
	var gone := []
	menu.let_go.connect(func(index: int, name: String) -> void: gone.append([index, name]))
	var button: Button = menu.get_node("%LetGo")
	button.grab_focus()
	var ok := _check(button.is_visible_in_tree() and not button.disabled and button.text == "Despedir-se", button.text)
	await _press(JOY_BUTTON_A)
	var panel: FarewellPanel = menu.get_node("%FarewellPanel")
	ok = _check(panel.visible and panel.shown()["title"].contains("Tokomon") and panel.shown()["stay_focused"], panel.shown()) and ok
	# A twice does not lose anyone: the question starts on staying
	await _press(JOY_BUTTON_A)
	ok = _check(not panel.visible and menu.visible and button.has_focus() and core.snapshot()["digimon"].size() == 2, "stays") and ok
	await _press(JOY_BUTTON_A)
	await _press(JOY_BUTTON_B)
	ok = _check(not panel.visible and menu.visible and gone.is_empty(), "back") and ok
	await _press(JOY_BUTTON_A)
	await _press(JOY_BUTTON_DPAD_LEFT)
	await _press(JOY_BUTTON_A)
	ok = _check(gone == [[1, "Tokomon"]] and _species(core) == ["koromon"] and not menu.visible, [gone, _species(core)]) and ok
	# the only one left cannot go, and the button says so
	menu.digimon_index = 0
	menu.digimon_count = 1
	menu.show_digimon(core.snapshot()["digimon"][0], 540, 0)
	ok = _check(button.disabled and button.tooltip_text == "É o seu único Digimon", button.tooltip_text) and ok
	menu.free()
	core.free()
	return ok


## The farm tells the sheet of the change before the sheet closes: the notice still names the one that went.
func test_the_name_is_of_the_one_that_went() -> bool:
	var core := _core("name", ["koromon", "tokomon", "pagumon"])
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	menu.core = core
	_tree().root.add_child(menu)
	core.snapshot_updated.connect(func(s: Dictionary) -> void:
		if menu.visible and menu.digimon_index < s["digimon"].size():
			menu.refresh(s["digimon"][menu.digimon_index], 540, 0))
	menu.digimon_index = 1
	menu.digimon_count = 3
	menu.show_digimon(core.snapshot()["digimon"][1], 540, 0)
	var gone := []
	menu.let_go.connect(func(index: int, name: String) -> void: gone.append([index, name]))
	menu.open_farewell()
	(menu.get_node("%FarewellPanel").get_node("%Go") as Button).pressed.emit()
	var ok := _check(gone == [[1, "Tokomon"]] and _species(core) == ["koromon", "pagumon"], [gone, _species(core)])
	menu.free()
	core.free()
	return ok


func test_the_recompiled_game_has_no_button() -> bool:
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	menu.show_digimon({"species": "koromon", "name": "KOROMON", "stage": 2, "hp": 1, "max_hp": 1}, 540, 0)
	var ok := _check(not (menu.get_node("%LetGo") as Button).visible, "hidden")
	menu.free()
	return ok
