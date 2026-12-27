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


func test_the_stick_is_chosen() -> bool:
	var menu := await _menu()
	menu._stick.grab_focus()
	var ok: bool = menu.shown()["stick"] == "Esquerdo" and menu.shown()["slack"] == "Normal"
	await _button(JOY_BUTTON_A)
	ok = ok and menu.shown()["stick"] == "Direito" and Settings.stick == "right" \
			and menu.shown()["hunt_left"][1] == "Analógico dir. / ←"
	await _button(JOY_BUTTON_DPAD_LEFT)
	ok = ok and menu.shown()["stick"] == "Esquerdo" and menu._stick.has_focus()
	await _button(JOY_BUTTON_DPAD_DOWN)
	ok = ok and menu._slack.has_focus()
	await _button(JOY_BUTTON_DPAD_RIGHT)
	ok = ok and menu.shown()["slack"] == "Grande" and Settings.stick_slack == 1
	await _button(JOY_BUTTON_DPAD_DOWN)
	ok = ok and menu.get_node("%Restore").has_focus()
	await _button(JOY_BUTTON_A)
	ok = ok and menu.shown()["slack"] == "Normal"
	menu.wait_for("hunt_left", true)
	await _tree().process_frame
	await _button(JOY_BUTTON_X)
	ok = ok and "Analógico" in menu.shown()["hint"]
	_done(menu)
	return ok


func _tilt(values: Array) -> void:
	for value: float in values:
		var e := InputEventJoypadMotion.new()
		e.axis = JOY_AXIS_LEFT_X
		e.axis_value = value
		_tree().root.push_input(e)
		await _tree().process_frame


## A stick tells every bit it moves: one tilt is one step, here and on the options' text size.
func test_a_tilt_is_one_step() -> bool:
	var menu := await _menu()
	menu._slack.grab_focus()
	await _tilt([0.3, 0.6, 0.8, 1.0, 0.7, 0.1])
	var ok: bool = menu.shown()["slack"] == "Grande" and menu._slack.has_focus()
	await _tilt([0.6, 1.0, 0.0])
	ok = ok and menu.shown()["slack"] == "Máxima"
	await _tilt([-0.6, -1.0, 0.0])
	ok = ok and menu.shown()["slack"] == "Grande"
	menu.close()
	var text: Button = menu.owner.get_node("%TextSize")
	text.grab_focus()
	await _tilt([0.6, 0.8, 1.0, 0.0])
	ok = ok and Settings.text_size == 1 and text.has_focus()
	Settings.text_size = 0
	_done(menu)
	return ok


func test_a_key_held_keeps_the_focus() -> bool:
	var menu := await _menu()
	menu._slack.grab_focus()
	for echo: bool in [false, true, true]:
		var e := InputEventKey.new()
		e.keycode = KEY_LEFT
		e.pressed = true
		e.echo = echo
		_tree().root.push_input(e)
		await _tree().process_frame
	var ok: bool = menu._slack.has_focus() and menu.shown()["slack"] == "Máxima"
	_done(menu)
	return ok


## Let go while a cell waits for a button; and another controller at rest beside the one in use.
func test_a_tilt_begins_again() -> bool:
	var menu := await _menu()
	await _tilt([1.0])
	menu.wait_for("open_shop", true)
	await _tree().process_frame
	await _tilt([0.0])
	menu._give_up()
	menu._slack.grab_focus()
	await _tilt([1.0])
	var ok: bool = menu.shown()["slack"] == "Grande"
	var other := InputEventJoypadMotion.new()
	other.device = 1
	other.axis = JOY_AXIS_LEFT_X
	other.axis_value = 0.02
	_tree().root.push_input(other)
	await _tilt([0.9])
	ok = ok and menu.shown()["slack"] == "Grande"
	await _tilt([0.0])
	_done(menu)
	return ok
