extends RefCounted
## The battle against a friend's team, read from its code (docs/desenho-remake-codigos.md), on the invented layers of
## hunt_layers.gd: two Koromon.

const Layers := preload("res://tests/hunt_layers.gd")
const Battle := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _two(name: String) -> FarmCore:
	return Layers.core_with(Files._fresh("friend_" + name), 2)


func _offer(core: FarmCore) -> Dictionary:
	for o: Dictionary in core.offers():
		if o["id"] == "friend":
			return o
	return {}


func _menu(core: FarmCore, clip: Array) -> MatchMenu:
	var menu: MatchMenu = load("res://ui/match_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.read_clipboard = func() -> String: return clip[0]
	menu.write_clipboard = func(text: String) -> void: clip[0] = text
	menu.open(core)
	menu.choose("friend")
	return menu


func test_the_core_there_and_back() -> bool:
	var core := _two("core")
	var o := _offer(core)
	var ok: bool = o.get("friend", false) and o["refusal"] == "" and o["team"] == PackedInt32Array([0]) and o["fields"] == 3
	var code := core.team_code([0, 1], ["special"])
	var read := core.read_team_code(code)
	ok = ok and code.begins_with("DWC1-") and read["refusal"] == "" and read["rivals"].size() == 2
	ok = ok and read["rivals"][0]["species"] == "koromon" and core.team_code([], []) == "" and core.team_code([9], []) == ""
	ok = ok and core.read_team_code("hello")["refusal"] == "not_a_code" and core.read_team_code("")["refusal"] == "empty"
	ok = ok and core.can_friend([0], "", 0) == "no_code" and core.can_friend([0], code, 9) == "no_such_field"
	ok = ok and core.can_friend([0], code, 0) == "" and core.begin_friend([0], [], "x", 0) == null
	var was: Dictionary = core.snapshot()
	var battle := core.begin_friend([0], ["support"], code, 1)
	ok = ok and battle != null and core.paused and battle.snapshot()["fighters"].size() == 3
	battle.skip()
	var result := core.finish_battle(battle)
	battle.free()
	var now: Dictionary = core.snapshot()
	ok = ok and result["refusal"] == "" and not result["practice"] and result["fighters"].size() == 1
	ok = ok and result["prize"] == 0 and now["money"] == was["money"]
	ok = ok and int(now["digimon"][0]["battles"]) == int(was["digimon"][0]["battles"]) + 1
	ok = ok and now["digimon"][1]["battles"] == was["digimon"][1]["battles"]
	ok = ok and core.last_battle()["offer"] == "friend"
	if core.rematch_refusal() == "":
		var again := core.rematch()
		ok = ok and again != null and again.snapshot()["fighters"].size() == 3
		if again != null:
			core.abandon_battle(again)
			again.free()
	else:
		ok = ok and core.rematch_refusal() in ["unwell", "stage", "is_egg"]
	if not ok:
		push_error("friend core: %s %s %s %s" % [o, code, read, result])
	core.free()
	return ok


func test_one_that_cannot_fight() -> bool:
	var core := Battle.core_as(Files._fresh("friend_baby"), "botamon", 1)
	var o := _offer(core)
	var ok: bool = o.get("refusal", "") == "stage" and o["team"].is_empty() and core.team_code([0], []) == ""
	if not ok:
		push_error("friend baby: %s" % [o])
	core.free()
	return ok


func test_copy_paste_and_fight() -> bool:
	TranslationServer.set_locale("pt")
	var core := _two("menu")
	var clip := ["qualquer coisa"]
	var menu := await _menu(core, clip)
	var s := menu.shown()
	var ok: bool = s["page"] == "friend" and s["title"] == "Luta com amigo" and s["fight_disabled"]
	menu.paste_code()
	ok = ok and menu.shown()["code"].contains("não é um código") and menu.shown()["fight_disabled"]
	menu.toggle(1)
	menu.cycle_strategy(1)
	menu.copy_code()
	ok = ok and clip[0] == core.team_code([0, 1], ["normal", "special"]) and menu.shown()["code"].contains("copiado")
	ok = ok and menu.shown()["fight_disabled"]
	menu.paste_code()
	ok = ok and menu.shown()["rivals"].size() == 2 and not menu.shown()["fight_disabled"]
	clip[0] = clip[0].left(20)  # a bad paste says so and keeps the team there
	menu.paste_code()
	ok = ok and menu.shown()["code"].contains("estragado") and menu.shown()["rivals"].size() == 2
	menu.cycle_field()
	ok = ok and menu.shown()["field_button"] == "Campo 2"
	menu.back()  # the friend's team waits
	menu.choose("friend")
	ok = ok and menu.shown()["rivals"].size() == 2 and not menu.shown()["fight_disabled"]
	var got := []
	menu.battle_started.connect(func(b: BattleCore, o: Dictionary) -> void: got.append_array([b, o["id"]]))
	menu.fight()
	ok = ok and got.size() == 2 and got[1] == "friend" and not menu.visible
	if not ok:
		push_error("friend menu: %s %s %s" % [s, menu.shown(), clip])
	if not got.is_empty():
		core.abandon_battle(got[0])
		got[0].free()
	menu.free()
	core.free()
	return ok


func test_the_pad_reaches_every_button() -> bool:
	var core := _two("pad")
	var menu := await _menu(core, [""])
	var seen := []
	for button: JoyButton in [JOY_BUTTON_DPAD_DOWN, JOY_BUTTON_DPAD_DOWN, JOY_BUTTON_DPAD_DOWN, JOY_BUTTON_DPAD_RIGHT,
			JOY_BUTTON_DPAD_DOWN, JOY_BUTTON_DPAD_UP]:
		var focus := menu.get_viewport().gui_get_focus_owner()
		seen.append(String(focus.name) if focus != null else "")
		for pressed in [true, false]:
			var event := InputEventJoypadButton.new()
			event.button_index = button
			event.pressed = pressed
			menu.get_viewport().push_input(event)
	var ok := seen.slice(2) == ["FieldButton", "CopyCode", "PasteCode", "Fight"]
	if not ok:
		push_error("friend pad: %s" % [seen])
	menu.free()
	core.free()
	return ok


func test_a_full_farm_fits_the_screen() -> bool:
	var core := Layers.core_with(Files._fresh("friend_full"), 8)
	var code := core.team_code([0, 1, 2], [])
	var menu := await _menu(core, [code])
	menu.paste_code()
	for k in 3:
		await _tree().process_frame
	var panel: Control = menu.get_node("%Panel")
	var ok := panel.size.y <= 1080.0
	var last: Control = menu.get_node("%Members").get_child(7).get_child(0)
	last.grab_focus()
	for k in 3:
		await _tree().process_frame
	var fight: Control = menu.get_node("%Fight")
	ok = ok and panel.get_global_rect().encloses(last.get_global_rect())
	ok = ok and last.get_global_rect().end.y < fight.get_global_rect().position.y
	menu.back()
	menu.choose("practice")
	for k in 3:
		await _tree().process_frame
	ok = ok and panel.size.y <= 1080.0
	if not ok:
		push_error("friend full: %s, last %s" % [panel.get_global_rect(), last.get_global_rect() if is_instance_valid(last) else null])
	menu.free()
	core.free()
	return ok


func test_the_friends_pictures_are_asked_for() -> bool:
	var core := _two("pictures")
	var menu := await _menu(core, [core.team_code([1], [])])
	var asked := []
	menu.connect("rivals_read", func(rivals: Array) -> void:
		asked.append([rivals.map(func(r: Dictionary) -> String: return r["species"]), menu.shown()["rivals"].size()]))
	menu.paste_code()
	menu.back()
	menu.choose("friend")
	var ok: bool = asked.size() == 2 and asked[0] == [["koromon"], 0] and asked[1][0] == ["koromon"]
	if not ok:
		push_error("friend pictures: %s" % [asked])
	menu.free()
	core.free()
	return ok


func test_what_changed_since_the_copy() -> bool:
	TranslationServer.set_locale("pt")
	var core := _two("stale")
	var menu := await _menu(core, [""])
	var ok := true
	for change: Callable in [menu.toggle.bind(1), menu.cycle_strategy.bind(0)]:
		menu.copy_code()
		ok = ok and menu.shown()["code"].contains("copiado")
		change.call()
		ok = ok and not menu.shown()["code"].contains("copiado")
	if not ok:
		push_error("friend stale: %s" % [menu.shown()])
	menu.free()
	core.free()
	return ok


func test_the_farm_shrank_since_the_last_page() -> bool:
	var core := Layers.core_with(Files._fresh("friend_three"), 3)
	var menu := await _menu(core, [""])
	menu.close()
	var fewer := _two("fewer")
	menu.open(fewer)
	var ok: bool = menu.shown()["strategies"].is_empty()  # nothing of the old page to write on
	menu.choose("friend")
	ok = ok and menu.shown()["strategies"].size() == 2
	if not ok:
		push_error("friend shrank: %s" % [menu.shown()])
	menu.free()
	core.free()
	fewer.free()
	return ok
