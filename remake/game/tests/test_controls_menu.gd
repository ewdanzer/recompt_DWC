extends RefCounted
## The controls page (ControlsMenu) from the options, with the keyboard and the controller: a key or button given,
## given up, refused and restored (docs/desenho-remake-conforto.md, "Controles"). The settings are not kept here.


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _send(event: InputEvent) -> void:
	for down: bool in [true, false]:
		var e: InputEvent = event.duplicate()
		e.pressed = down
		_tree().root.push_input(e)
		await _tree().process_frame


func _key(code: Key) -> void:
	var e := InputEventKey.new()
	e.keycode = code
	await _send(e)


func _button(index: JoyButton) -> void:
	var e := InputEventJoypadButton.new()
	e.button_index = index
	await _send(e)


func _menu() -> ControlsMenu:
	TranslationServer.set_locale("pt")
	Settings.load_settings()
	var options: OptionsMenu = load("res://ui/options_menu.tscn").instantiate()
	_tree().root.add_child(options)
	await _tree().process_frame
	options.open()
	options.get_node("%ControlsButton").pressed.emit()
	await _tree().process_frame
	return options.get_node("%Controls")


func _done(menu: ControlsMenu) -> void:
	menu.owner.free()
	Settings.load_settings()


func test_every_action_has_a_line_and_a_name() -> bool:
	var menu := await _menu()
	var listed := []
	for group: String in ControlsMenu.GROUPS:
		listed.append_array(ControlsMenu.GROUPS[group])
	listed.sort()
	var all := GameSettings.ACTIONS.keys()
	all.sort()
	var ok := listed == all
	for action: String in all:
		var name := "ACTION_" + action.to_upper()
		ok = ok and TranslationServer.translate(name) != name
	_done(menu)
	return ok


func test_a_key_and_a_button_are_given() -> bool:
	var menu := await _menu()
	menu._cells["open_shop"][0].grab_focus()
	await _key(KEY_ENTER)
	var ok: bool = menu.shown()["waiting"] == "open_shop" and menu.shown()["open_shop"][0] == "Aperte…"
	await _key(KEY_B)
	ok = ok and menu.shown()["waiting"] == "" and menu.shown()["open_shop"][0] == "B" and menu.shown()["hint"] == "Loja: B"
	menu._cells["ui_accept"][1].grab_focus()
	await _button(JOY_BUTTON_A)
	ok = ok and menu.shown()["waiting"] == "ui_accept"
	await _key(KEY_K)  # the other device's: it goes on waiting
	ok = ok and menu.shown()["waiting"] == "ui_accept"
	await _button(JOY_BUTTON_B)
	ok = ok and menu.visible and menu.shown()["ui_accept"][1] == "B" and menu.shown()["ui_cancel"][1] == "A"
	menu.get_node("%Restore").grab_focus()
	await _button(JOY_BUTTON_B)  # confirms now
	ok = ok and menu.shown()["ui_accept"][1] == "A" and menu.shown()["open_shop"][0] == "L"
	await _button(JOY_BUTTON_B)
	ok = ok and not menu.visible and menu.owner.visible
	_done(menu)
	return ok


func test_giving_up_and_refusals_change_nothing() -> bool:
	var menu := await _menu()
	menu.wait_for("open_shop", false)
	await _tree().process_frame
	await _key(KEY_ESCAPE)
	var ok: bool = menu.visible and menu.shown()["waiting"] == "" and menu.shown()["hint"] == "Nada mudou"
	menu.wait_for("open_shop", true)
	menu._process(ControlsMenu.WAIT + 1.0)
	ok = ok and menu.shown()["waiting"] == "" and menu.shown()["open_shop"] == ["L", "Start"]
	menu.wait_for("sheet_next", false)
	await _tree().process_frame
	await _key(KEY_LEFT)
	ok = ok and menu.shown()["sheet_next"][0] == "E" and String(menu.shown()["hint"]).begins_with("Essa faz sempre")
	_done(menu)
	return ok
