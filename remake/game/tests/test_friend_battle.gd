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


func _menu(core: FarmCore, clip: Array, kept := "") -> MatchMenu:
	var menu: MatchMenu = load("res://ui/match_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.read_clipboard = func() -> String: return clip[0]
	menu.write_clipboard = func(text: String) -> void: clip[0] = text
	menu.friends = FriendTeams.new(kept)
	menu.open(core)
	menu.choose("friend")
	return menu


func test_the_core_there_and_back() -> bool:
	var core := _two("core")
	var o := _offer(core)
	var ok: bool = o.get("friend", false) and o["refusal"] == "" and o["team"] == PackedInt32Array([0]) and o["fields"] == 3
	var code := core.team_code([0, 1], ["special"])
	var read := core.read_team_code(code)
	if read.get("gift") != "":
		return false  # no famous team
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


func test_the_teams_kept_on_the_disk() -> bool:
	var path := Files._fresh("friend_kept").path_join("friends.txt")
	var kept := FriendTeams.new(path)
	var ok := kept.codes.is_empty()
	kept.keep("DWC1-AAAAA-BBB")
	kept.keep("DWC1-CCCCC")
	kept.keep(" dwc1 aaaaa\nbbb ")  # the same one, as another message broke it: first again, once
	ok = ok and kept.codes == PackedStringArray(["DWC1AAAAABBB", "DWC1CCCCC"])
	ok = ok and FriendTeams.new(path).codes == kept.codes
	var other := FriendTeams.new(path)  # another window of the game: neither loses the other's
	other.keep("DWC1-DDDDD")
	kept.keep("DWC1-EEEEE")
	ok = ok and FriendTeams.new(path).codes == PackedStringArray(["DWC1EEEEE", "DWC1DDDDD", "DWC1AAAAABBB", "DWC1CCCCC"])
	for k in 12:
		kept.keep("DWC1-F%d" % k)
	ok = ok and kept.codes.size() == FriendTeams.TOP and kept.codes[0] == "DWC1F11"
	var memory := FriendTeams.new("")  # no file: only while the game is open
	memory.keep("DWC1-A")
	ok = ok and memory.codes.size() == 1
	if not ok:
		push_error("friends kept: %s %s" % [kept.codes, other.codes])
	return ok


## After the game closed, the last team pasted is there, and the button beside the field goes round the others. One this
## game cannot read (a newer one's species) stays in the file and is not offered.
func test_the_kept_teams_on_the_page() -> bool:
	TranslationServer.set_locale("pt")
	var core := _two("page")
	var path := Files._fresh("friend_page_file").path_join("friends.txt")
	var one := core.team_code([0], [])
	var two := core.team_code([0, 1], [])
	var clip := [one]
	var menu := await _menu(core, clip, path)
	var kept: Button = menu.get_node("%KeptTeam")
	var ok := not kept.visible
	menu.paste_code()
	ok = ok and kept.visible and kept.text == "Time guardado: 1 de 1"
	clip[0] = two
	menu.paste_code()
	ok = ok and kept.visible and kept.text == "Time guardado: 1 de 2"
	menu.free()
	FriendTeams.new(path).keep("DWC1-DAMAGED")
	menu = await _menu(core, [""], path)
	kept = menu.get_node("%KeptTeam")
	ok = ok and kept.text == "Time guardado: 1 de 2" and menu.shown()["rivals"].size() == 2 and not menu.shown()["fight_disabled"]
	(menu.get_node("%FieldButton") as Button).grab_focus()
	var seen := []
	for button: JoyButton in [JOY_BUTTON_DPAD_RIGHT, JOY_BUTTON_A, JOY_BUTTON_DPAD_DOWN, JOY_BUTTON_DPAD_UP, JOY_BUTTON_DPAD_LEFT]:
		for pressed in [true, false]:
			var event := InputEventJoypadButton.new()
			event.button_index = button
			event.pressed = pressed
			menu.get_viewport().push_input(event)
		seen.append(String(menu.get_viewport().gui_get_focus_owner().name))
	ok = ok and seen == ["KeptTeam", "KeptTeam", "PasteCode", "KeptTeam", "FieldButton"]
	ok = ok and kept.text == "Time guardado: 2 de 2" and menu.shown()["rivals"].size() == 1 and not menu.shown()["fight_disabled"]
	var asked := []
	menu.rivals_read.connect(func(rivals: Array) -> void: asked.append(rivals.size()))
	for k in 4:
		menu.next_kept()  # both were on the page already: their pictures are not asked for again
	ok = ok and asked.is_empty()
	menu.back()
	menu.choose("friend")  # the one chosen stays
	ok = ok and kept.text == "Time guardado: 2 de 2" and menu.shown()["rivals"].size() == 1
	menu.back()
	menu.choose("practice")
	ok = ok and not kept.visible
	ok = ok and FriendTeams.new(path).codes.size() == 3
	if not ok:
		push_error("friends page: %s %s %s" % [kept.text, seen, menu.shown()])
	menu.free()
	core.free()
	return ok


## The farm behind has buttons of its own: left and right on these rows never reach them.
func test_the_rows_keep_the_focus() -> bool:
	var core := _two("rows")
	var menu := await _menu(core, [""])
	var behind: Array[Button] = []
	for x: float in [0.0, menu.get_viewport_rect().size.x - 40.0]:
		for name in ["%FieldButton", "%CopyCode"]:
			var button := Button.new()
			_tree().root.add_child(button)
			button.size = Vector2(40, 40)
			button.global_position = Vector2(x, (menu.get_node(name) as Control).global_position.y)
			behind.append(button)
	await _tree().process_frame
	var ok := true
	for page: String in ["friend", "practice"]:
		menu.back()
		menu.choose(page)
		for step: Array in [["%FieldButton", JOY_BUTTON_DPAD_LEFT], ["%FieldButton", JOY_BUTTON_DPAD_RIGHT],
				["%CopyCode", JOY_BUTTON_DPAD_LEFT], ["%PasteCode", JOY_BUTTON_DPAD_RIGHT]]:
			var from: Button = menu.get_node(step[0])
			if not from.is_visible_in_tree():
				continue
			from.grab_focus()
			for pressed in [true, false]:
				var event := InputEventJoypadButton.new()
				event.button_index = step[1]
				event.pressed = pressed
				menu.get_viewport().push_input(event)
			if not from.has_focus():
				ok = false
				push_error("friend rows: %s %s" % [page, step])
	for button in behind:
		button.free()
	menu.free()
	core.free()
	return ok


func test_a_kept_file_that_is_not_as_written() -> bool:
	var path := Files._fresh("friend_odd").path_join("friends.txt")
	var lines := PackedStringArray(["", "DWC1" + "A".repeat(5000)])
	for k in 50:
		lines.append("DWC1-%d" % k)
	Files._write(path, "\n".join(lines))
	var kept := FriendTeams.new(path)
	var ok := kept.codes.size() == FriendTeams.TOP and kept.codes[0] == "DWC10"
	# one that cannot be read is not written over
	FileAccess.set_unix_permissions(path, 0)
	var blind := FriendTeams.new(path)
	blind.keep("DWC1-NEW")
	FileAccess.set_unix_permissions(path, FileAccess.UNIX_READ_OWNER | FileAccess.UNIX_WRITE_OWNER)
	ok = ok and blind.codes == PackedStringArray(["DWC1NEW"]) and Files._read(path).contains("DWC1-49")
	if not ok:
		push_error("friends odd: %s %s" % [kept.codes, blind.codes])
	return ok


func test_the_names_on_the_disk() -> bool:
	var path := Files._fresh("friend_names").path_join("friends.txt")
	var kept := FriendTeams.new(path)
	kept.keep("DWC1-A")
	kept.keep("DWC1-B")
	kept.rename("dwc1-a", "  Ana\tMaria\n ")
	var ok := FriendTeams.new(path).name_of("DWC1-A") == "Ana Maria" and kept.name_of("DWC1-B") == ""
	kept.keep("DWC1-A")  # again: first, with its name
	ok = ok and FriendTeams.new(path).codes == PackedStringArray(["DWC1A", "DWC1B"]) and kept.name_of("DWC1-A") == "Ana Maria"
	kept.rename("DWC1-B", "x".repeat(50))
	ok = ok and FriendTeams.new(path).name_of("DWC1-B").length() == FriendTeams.NAME_TOP
	kept.rename("DWC1-NOT-KEPT", "Zed")
	ok = ok and FriendTeams.new(path).codes.size() == 2 and kept.name_of("DWC1-NOT-KEPT") == ""
	var other := FriendTeams.new(path)  # another window
	other.keep("DWC1-C")
	kept.forget("DWC1-A")
	var now := FriendTeams.new(path)
	ok = ok and now.codes == PackedStringArray(["DWC1C", "DWC1B"]) and now.name_of("DWC1-A") == ""
	var memory := FriendTeams.new("")
	memory.keep("DWC1-A")
	memory.rename("DWC1-A", "Ana")
	ok = ok and memory.name_of("DWC1-A") == "Ana"
	memory.forget("DWC1-A")
	ok = ok and memory.codes.is_empty()
	if not ok:
		push_error("friend names: %s %s" % [Files._read(path), kept.codes])
	return ok


func _key(menu: Control, code: Key, letter := "") -> void:
	for pressed in [true, false]:
		var event := InputEventKey.new()
		event.keycode = code
		event.physical_keycode = code
		event.unicode = letter.unicode_at(0) if not letter.is_empty() else 0
		event.pressed = pressed
		menu.get_viewport().push_input(event)
	await _tree().process_frame


## The field beside the kept team writes its name, Cancel puts back the one there was, and removing asks once.
func test_name_and_remove_on_the_page() -> bool:
	TranslationServer.set_locale("pt")
	var core := _two("name_page")
	var path := Files._fresh("friend_name_file").path_join("friends.txt")
	var one := core.team_code([0], [])
	var two := core.team_code([0, 1], [])
	var clip := [one]
	var menu := await _menu(core, clip, path)
	var field: LineEdit = menu.get_node("%TeamName")
	var kept: Button = menu.get_node("%KeptTeam")
	var ok := not field.visible and not kept.visible
	menu.paste_code()
	clip[0] = two
	menu.paste_code()
	field.grab_focus()
	await _key(menu, KEY_A, "A")
	await _key(menu, KEY_N, "n")
	await _key(menu, KEY_ENTER)
	ok = ok and field.visible and FriendTeams.new(path).name_of(two) == "An" and menu.visible
	if not ok:
		push_error("friend name: %s %s" % [field.text, Files._read(path)])
	await _key(menu, KEY_X, "x")
	await _key(menu, KEY_ESCAPE)  # the name of before, and the page stays
	var same: bool = field.text == "An" and FriendTeams.new(path).name_of(two) == "An" and menu.shown()["page"] == "friend"
	if not same:
		push_error("friend name, cancelled: %s %s" % [field.text, menu.shown()["page"]])
	(menu.get_node("%FieldButton") as Button).mouse_entered.emit()
	field.mouse_entered.emit()  # passing over the field does not begin to write
	ok = ok and not field.is_editing()
	field.grab_focus()
	await _key(menu, KEY_X, "x")
	(menu.get_node("%PasteCode") as Button).mouse_entered.emit()  # the mouse passing does not stop who writes
	ok = ok and same and field.is_editing()
	kept.grab_focus()  # leaving the field keeps what it has
	ok = ok and FriendTeams.new(path).name_of(two) == "Anx"
	menu.next_kept()
	ok = ok and field.text == "" and menu.shown()["rivals"].size() == 1
	menu.next_kept()
	ok = ok and field.text == "Anx"
	await _key(menu, KEY_DELETE)
	ok = ok and FriendTeams.new(path).codes.size() == 2 and "Anx" in String(menu.shown()["hint"])
	menu.next_kept()  # another team: asks again
	menu.next_kept()
	await _key(menu, KEY_DELETE)
	ok = ok and FriendTeams.new(path).codes.size() == 2
	await _key(menu, KEY_DELETE)
	ok = ok and FriendTeams.new(path).codes == PackedStringArray([FriendTeams.plain(one)])
	ok = ok and menu.shown()["rivals"].size() == 1 and kept.text == "Time guardado: 1 de 1" and kept.has_focus()
	await _key(menu, KEY_DELETE)
	await _key(menu, KEY_DELETE)
	ok = ok and FriendTeams.new(path).codes.is_empty() and menu.shown()["rivals"].is_empty() and menu.shown()["fight_disabled"]
	ok = ok and not kept.visible and not field.visible and (menu.get_node("%PasteCode") as Button).has_focus()
	if not ok:
		push_error("friend remove: %s %s" % [Files._read(path), menu.shown()])
	menu.free()
	core.free()
	return ok


## What the keyboard does in the name: a held Enter only ends it, Cancel on a letter writes it, Ctrl with that letter does
## not cancel; and the mouse's cross asks too.
func test_the_name_and_the_keys() -> bool:
	TranslationServer.set_locale("pt")
	var core := _two("name_keys")
	var path := Files._fresh("friend_keys_file").path_join("friends.txt")
	var one := core.team_code([0], [])
	var menu := await _menu(core, [one], path)
	var field: LineEdit = menu.get_node("%TeamName")
	var kept: Button = menu.get_node("%KeptTeam")
	menu.paste_code()
	kept.grab_focus()
	var hint := String(menu.shown()["hint"])
	var ok := _said("one alone", "outro time" not in hint and "apagar" in hint, hint)
	field.grab_focus()
	await _key(menu, KEY_A, "A")
	for echo in [false, true, true]:
		var enter := InputEventKey.new()
		enter.keycode = KEY_ENTER
		enter.physical_keycode = KEY_ENTER
		enter.pressed = true
		enter.echo = echo
		menu.get_viewport().push_input(enter)
	ok = _said("held Enter", not field.is_editing() and field.text == "A", field.text) and ok
	var letter := InputEventKey.new()
	letter.keycode = KEY_V
	InputMap.action_add_event("ui_cancel", letter)
	kept.grab_focus()
	field.grab_focus()
	await _key(menu, KEY_V, "v")
	ok = _said("Cancel's letter", field.text == "Av" and field.is_editing(), field.text) and ok
	var control := letter.duplicate()
	control.ctrl_pressed = true
	control.pressed = true
	menu.get_viewport().push_input(control)
	ok = _said("Ctrl and Cancel's letter", field.text.begins_with("Av") and field.is_editing(), field.text) and ok
	InputMap.action_erase_event("ui_cancel", letter)
	var name := field.text
	var cross: Button = menu.get_node("%ForgetTeam")
	cross.pressed.emit()
	cross.pressed.emit()  # a double click asks only
	ok = _said("the cross", FriendTeams.new(path).name_of(one) == name.strip_edges().left(FriendTeams.NAME_TOP).strip_edges(),
			Files._read(path)) and ok
	await _tree().create_timer(0.45).timeout
	cross.pressed.emit()
	ok = _said("the cross, again", FriendTeams.new(path).codes.is_empty(), Files._read(path)) and ok
	menu.free()
	core.free()
	return ok


## Another window of the game deleted the team on this page: the others are still at hand when the page opens again.
func test_a_team_another_window_deleted() -> bool:
	var core := _two("name_gone")
	var path := Files._fresh("friend_gone_file").path_join("friends.txt")
	var one := core.team_code([0], [])
	var two := core.team_code([0, 1], [])
	var clip := [one]
	var menu := await _menu(core, clip, path)
	menu.paste_code()
	clip[0] = two
	menu.paste_code()
	FriendTeams.new(path).forget(two)
	menu.friends.rename(two, "Ana")  # as its field does
	menu.back()
	menu.choose("friend")
	var ok := _said("the other one", (menu.get_node("%KeptTeam") as Button).visible and menu.shown()["rivals"].size() == 1,
			menu.shown()["rivals"])
	menu.free()
	core.free()
	return ok


func _said(what: String, ok: bool, now: Variant) -> bool:
	if not ok:
		push_error("friend keys: %s: %s" % [what, now])
	return ok
