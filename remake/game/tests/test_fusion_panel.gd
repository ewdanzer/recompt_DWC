extends RefCounted
## FusionPanel (docs/desenho-remake-fusao.md) over the guide and the sheet: the pairs, who stays and who joins, why not,
## and the farm after it. The pairs are this test's own: Koromon and Tokomon, and one the farm has no Digimon for.

const Layers := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const PAIRS := [{"a": "koromon", "b": "tokomon", "to": "numemon"}, {"a": "pagumon", "b": "tokomon", "to": "numemon"}]


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("fusion: %s" % [what])
	return ok


## A farm of these species, all of stage 2 with this bond.
func _core(name: String, species: Array, bond := 60) -> FarmCore:
	TranslationServer.set_locale("pt")
	var dir: String = Files._fresh("fusion_" + name)
	Layers.core_with(dir, species.size()).free()
	var path := dir.path_join("farm.json")
	var text: String = Files._read(path)
	var at := text.find('"digimon": [')
	for i in species.size():  # as text: Godot's JSON makes the integers floats
		for pair: Array in [["bond", str(bond + i)], ["species", '"%s"' % species[i]]]:
			var from := text.find('"%s": ' % pair[0], at) + String(pair[0]).length() + 4
			var end := text.find("\n", from)
			text = text.substr(0, from) + pair[1] + ("," if text[end - 1] == "," else "") + text.substr(end)
		at = text.find('"bond": ', at) + 1
	Files._write(path, text)
	Files._write(dir.path_join("fusions.json"), JSON.stringify({"layer": "remake", "format": 1, "fusions": PAIRS}))
	var core := Layers.core_on(dir)
	core.set_fusions_json(dir.path_join("fusions.json"))
	core.start(dir)
	return core


func _panel(core: FarmCore, index := 0) -> FusionPanel:
	var panel: FusionPanel = load("res://ui/fusion_panel.tscn").instantiate()
	_tree().root.add_child(panel)
	await _tree().process_frame
	panel.open(core, index)
	return panel


func _press(button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.button_index = button
		event.pressed = pressed
		_tree().root.push_input(event)
	await _tree().process_frame


func test_the_bridge() -> bool:
	var core := _core("bridge", ["koromon", "tokomon", "koromon"])
	var list := core.fusions()
	var ok := _check(list.size() == 2 and list[0]["to"] == "numemon" and not list[0]["seen"], list)
	ok = _check(core.can_fuse(0, 1) == "" and core.can_fuse(0, 2) == "no_pair" and core.can_fuse(0, 0) == "no_such_digimon"
		and core.can_fuse(-1, 1) == "no_such_digimon", "can") and ok
	var told := []
	core.evolved.connect(func(i: int, from: String, to: String) -> void: told.append([i, from, to]))
	var r := core.fuse(2, 0 + 1)
	ok = _check(r == {"digimon": 1, "refusal": ""} and told == [[1, "koromon", "numemon"]], [r, told]) and ok
	var farm: Array = core.snapshot()["digimon"]
	ok = _check(farm.size() == 2 and farm[1]["species"] == "numemon" and core.fusions()[0]["seen"], farm.size()) and ok
	ok = _check(core.fuse(0, 1)["refusal"] == "no_pair", "again") and ok
	var saved: Dictionary = JSON.parse_string(Files._read("user://test_save_fusion_bridge/farm.json"))
	ok = _check(saved["farm"]["digimon"].size() == 2, "saved") and ok
	core.free()
	return ok


func test_who_stays_and_who_joins() -> bool:
	var core := _core("who", ["koromon", "tokomon", "koromon"])
	var panel := await _panel(core, 2)
	var s := panel.shown()
	var ok := _check(s["pairs"][0] == "▶ Koromon + Tokomon → ???" and s["form"] == "???" and
		s["keep"] == "Fica: Koromon · vínculo 62" and s["join"] == "Junta-se: Tokomon · vínculo 61" and not s["fuse_disabled"], s)
	await _press(JOY_BUTTON_A)  # to the right
	ok = _check((panel.get_node("%Keep") as Button).has_focus(), "focus") and ok
	await _press(JOY_BUTTON_DPAD_RIGHT)
	s = panel.shown()
	ok = _check(s["keep"] == "Fica: Tokomon · vínculo 61" and s["join"] == "Junta-se: Koromon · vínculo 60", s) and ok
	await _press(JOY_BUTTON_DPAD_DOWN)
	await _press(JOY_BUTTON_DPAD_LEFT)
	ok = _check(panel.shown()["join"] == "Junta-se: Koromon · vínculo 62", panel.shown()) and ok
	panel.free()
	core.free()
	return ok


func test_why_not() -> bool:
	var core := _core("why", ["koromon", "tokomon"], 40)
	var panel := await _panel(core)
	var s := panel.shown()
	var ok := _check(s["fuse_disabled"] and "vínculo 50" in s["why"], s)
	(panel._pairs.get_child(1) as Button).grab_focus()
	s = panel.shown()
	ok = _check(s["fuse_disabled"] and s["why"] == "Falta um Pagumon" and s["join"] == "Junta-se: —", s) and ok
	await _press(JOY_BUTTON_B)
	ok = _check(not panel.visible, "closed") and ok
	panel.free()
	core.free()
	return ok


## From the sheet: the guide, the fusions, two presses; the sheet then shows the new one, and the gates are told.
func test_from_the_sheet() -> bool:
	var core := _core("sheet", ["tokomon", "koromon"])
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.core = core
	menu.digimon_index = 1
	menu.show_digimon(core.snapshot()["digimon"][1], 600, 0)
	menu.open_guide()
	var guide: GuidePanel = menu.get_node("%GuidePanel")
	(guide.get_node("%Fusions") as Button).pressed.emit()
	var panel: FusionPanel = guide.get_node("%FusionPanel")
	var gone := []
	menu.digimon_joined.connect(func(i: int, into: int) -> void: gone.append_array([i, into]))
	await _tree().process_frame
	await _press(JOY_BUTTON_B)  # only the fusions close
	var ok := _check(not panel.visible and guide.visible and (guide.get_node("%Fusions") as Button).has_focus(), "back")
	await _press(JOY_BUTTON_A)
	var fuse: Button = panel.get_node("%Fuse")
	fuse.grab_focus()
	await _press(JOY_BUTTON_A)
	ok = _check(panel.shown()["fuse"] == "Fundir mesmo?" and core.snapshot()["digimon"].size() == 2, panel.shown()) and ok
	panel.get_node("%Back").grab_focus()
	ok = _check(panel.shown()["fuse"] == "Fundir", "not any more") and ok
	fuse.grab_focus()
	await _press(JOY_BUTTON_A)
	await _press(JOY_BUTTON_A)
	ok = _check(gone == [0, 0] and menu.digimon_index == 0 and menu.visible and not guide.visible and
		menu.shown()["name"] == "Numemon", [gone, menu.digimon_index, menu.shown()["name"]]) and ok
	menu.free()
	core.free()
	return ok


## The repository's pairs name species these layers lack: no pair, and no button.
func test_no_pairs_no_button() -> bool:
	TranslationServer.set_locale("pt")
	var core := Layers.core_as(Files._fresh("fusion_none"), "koromon", 2)
	var guide: GuidePanel = load("res://ui/guide_panel.tscn").instantiate()
	_tree().root.add_child(guide)
	await _tree().process_frame
	guide.open(core, 0)
	var ok := _check(core.fusions().is_empty() and not (guide.get_node("%Fusions") as Button).visible, core.fusions())
	guide.free()
	core.free()
	return ok


## Each visit begins again: nothing of the last one's choice, whoever left the farm meanwhile.
func test_opened_again() -> bool:
	var core := _core("again", ["pagumon", "koromon", "tokomon", "koromon", "tokomon"])
	Files._write("user://test_save_fusion_again/one.json", JSON.stringify({"layer": "remake", "format": 1, "fusions": [PAIRS[0]]}))
	core.set_fusions_json("user://test_save_fusion_again/one.json")
	var panel := await _panel(core)  # from the Pagumon, in no pair
	panel._step(panel.get_node("%Keep"), 1)
	panel._step(panel.get_node("%Join"), 1)
	var ok := _check(panel.shown()["keep"].ends_with("63") and panel.shown()["join"].ends_with("64"), panel.shown())
	panel.close()
	panel.open(core, 0)
	var s := panel.shown()
	ok = _check(s["pairs"] == ["▶ Koromon + Tokomon → ???"] and s["keep"].ends_with("61") and s["join"].ends_with("62"), s) and ok
	panel._step(panel.get_node("%Join"), 1)
	panel.close()
	panel.open(core, 4)  # from a Tokomon
	s = panel.shown()
	ok = _check(s["keep"] == "Fica: Tokomon · vínculo 64" and s["join"].ends_with("61"), s) and ok
	panel.free()
	core.free()
	return ok


## What is shown is what is done: the farm waits while the panel is open.
func test_the_farm_waits() -> bool:
	var core := _core("waits", ["koromon", "tokomon"])
	var panel := await _panel(core)
	var ok := _check(core.paused, "open")
	panel.close()
	ok = _check(not core.paused, "closed") and ok
	panel.open(core, 0)
	(panel.get_node("%Fuse") as Button).grab_focus()
	await _press(JOY_BUTTON_A)
	await _press(JOY_BUTTON_A)
	ok = _check(not core.paused and core.snapshot()["digimon"].size() == 1, "done") and ok
	panel.free()
	core.paused = true  # the player's own pause stays
	var again := await _panel(core)
	again.close()
	ok = _check(core.paused, "still") and ok
	again.free()
	core.free()
	return ok


func test_up_goes_back_to_the_pair() -> bool:
	var core := _core("up", ["koromon", "tokomon", "koromon"])
	var panel := await _panel(core, 2)
	await _press(JOY_BUTTON_A)
	await _press(JOY_BUTTON_DPAD_UP)
	var ok := _check((panel._pairs.get_child(0) as Button).has_focus() and panel.shown()["keep"].ends_with("62"), panel.shown())
	panel.free()
	core.free()
	return ok


## The hunt's partner that joined another goes on in the new form.
func test_the_partner_lives_on() -> bool:
	var menu: GateMenu = load("res://ui/gate_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu._partners = [{"index": 0, "name": "a"}, {"index": 1, "name": "b"}, {"index": 2, "name": "c"}]
	menu._partner = 1
	menu.digimon_joined(1, 1)  # into the one that was third
	var ok := _check(menu._partner_index() == 1 and menu._partners.size() == 2, menu._partner)
	menu.free()
	return ok


## An art pack's recipes come after the game's, and fuse; one that is no good is told with the pack's folder.
func test_a_packs_recipe() -> bool:
	var core := _core("pack", ["koromon", "pagumon"])
	var before := core.fusions().size()
	var said := core.set_pack_fusions([{"folder": "mine", "fusions": [{"a": "pagumon", "b": "koromon", "to": "numemon"},
		{"a": "koromon", "b": "nomon", "to": "numemon"}, {"a": "tokomon", "b": "koromon", "to": "numemon"}]}])
	var ok := _check(Array(said["problems"]) == ["mine: fusions: koromon + nomon: the game has no species nomon"] and
		Array(said["repeated"]) == ["mine: fusions: tokomon + koromon"], said)
	ok = _check(core.fusions().size() == before + 1 and core.fusions()[-1]["a"] == "pagumon", core.fusions()) and ok
	ok = _check(core.can_fuse(0, 1) == "", core.can_fuse(0, 1)) and ok
	core.set_pack_fusions([])
	ok = _check(core.fusions().size() == before and core.can_fuse(0, 1) != "", "off again") and ok
	core.free()
	return ok
