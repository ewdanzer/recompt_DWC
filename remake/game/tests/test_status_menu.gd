extends RefCounted
## StatusMenu: the Digimon's sheet, opened from the farm (Task 14).

const BOTAMON := {"species": 14, "name": "BOTAMON", "sprite_base": "m007_botamon", "stage": 1, "satiety": 4,
		"hp": 320, "tp": 11, "max_hp": 320, "max_tp": 11, "attack": 10, "defense": 11, "wisdom": 11, "speed": 11,
		"injured": false, "sick": false, "near_death": false}


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _texts(node: Node) -> PackedStringArray:
	var out := PackedStringArray()
	if node is Label or node is Button:
		out.append(node.text)
	for child in node.get_children():
		out.append_array(_texts(child))
	return out


## The farm without the game, showing the slice save's farm.
func _farm() -> Node:
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.get_node("OracleBridge").dwc_native_path = "/nonexistent/dwc-native"
	_tree().root.add_child(farm)
	await _tree().process_frame
	farm.get_node("FarmDirector").apply_snapshot(FarmDirector.DEMO_SNAPSHOT)
	return farm


## The farm on the remake's core, standing still (--offline): the sheet's buttons act on it.
func _core_farm() -> Node:
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	_tree().root.add_child(farm)
	await _tree().process_frame
	return farm


func _key(keycode: Key) -> InputEventKey:
	var event := InputEventKey.new()
	event.keycode = keycode
	event.pressed = true
	return event


## A click at a point of the canvas. Without a display the root window is 64x64 and stretched, so the position is
## given in the canvas's own coordinates (push_input's in_local_coords).
func _click(viewport: Viewport, at: Vector2, button := MOUSE_BUTTON_LEFT) -> void:
	for pressed in [true, false]:
		var event := InputEventMouseButton.new()
		event.button_index = button
		event.position = at
		event.global_position = at
		event.pressed = pressed
		viewport.push_input(event, true)


func test_sheet_shows_the_digimon() -> bool:
	TranslationServer.set_locale("pt")
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.show_digimon(BOTAMON, 530, 0)
	var texts := _texts(menu)
	var ok := ("Botamon" in texts and "Baby I" in texts and "320 / 320" in texts and "11 / 11" in texts
			and "10" in texts and "Saudável" in texts and "Dia 1, 08:50" in texts)
	var sick := BOTAMON.duplicate()
	sick["sick"] = true
	menu.show_digimon(sick, 530, 0)
	ok = ok and "Doente" in _texts(menu)
	if not ok:
		print("status menu texts: %s" % [_texts(menu)])
	menu.free()
	return ok


func test_opens_with_y_tab_the_hud_button_and_the_digimon() -> bool:
	var farm: Node = await _farm()
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	var viewport := farm.get_viewport()
	var failed := PackedStringArray()
	if menu.visible:
		failed.append("open at start")
	var y := InputEventJoypadButton.new()
	y.button_index = JOY_BUTTON_Y
	y.pressed = true
	viewport.push_input(y)
	if not menu.visible:
		failed.append("Y")
	menu.close()
	viewport.push_input(_key(KEY_TAB))
	if not menu.visible:
		failed.append("Tab")
	menu.close()
	var button: Button = farm.get_node("Hud/StatusButton")
	_click(viewport, button.get_global_rect().get_center())
	if not menu.visible:
		failed.append("HUD button at %s" % button.get_global_rect())
	menu.close()
	var digimon: DigimonSprite = farm.get_node("Digimon")
	if digimon.visible:  # the sprite needs the ROM cache
		var camera: Camera3D = farm.get_node("Camera")
		_click(viewport, camera.unproject_position(digimon.global_position + Vector3(0, 0.15, 0)))
		if not menu.visible:
			failed.append("click on the Digimon")
		menu.close()
	_click(viewport, Vector2(200, 900))  # the ground: nothing opens
	if menu.visible:
		failed.append("click on the ground opened it")
	if not failed.is_empty():
		print("status menu did not open with: %s" % ", ".join(failed))
	farm.free()
	return failed.is_empty()


func test_cancel_closes_and_focus_moves() -> bool:
	var farm: Node = await _farm()
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	var viewport := farm.get_viewport()
	var closed := [0]
	menu.closed.connect(func() -> void: closed[0] += 1)
	farm.open_status()
	var close_button: Button = menu.get_node("%Close")
	var ok := menu.visible and viewport.gui_get_focus_owner() == close_button
	viewport.push_input(_key(KEY_DOWN))
	ok = ok and viewport.gui_get_focus_owner() != null and viewport.gui_get_focus_owner() != close_button
	viewport.push_input(_key(KEY_ESCAPE))
	ok = ok and not menu.visible and closed[0] == 1
	farm.open_status()
	_click(viewport, Vector2(960, 540), MOUSE_BUTTON_RIGHT)
	ok = ok and not menu.visible and closed[0] == 2
	farm.free()
	return ok


func test_menu_stays_inside_16_9_at_three_window_sizes() -> bool:
	var root := _tree().root
	var old := root.size
	var farm: Node = await _farm()
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	farm.open_status()
	var ok := true
	for size in [Vector2i(1920, 1080), Vector2i(2560, 1080), Vector2i(3840, 2160)]:
		root.size = size
		await _tree().process_frame
		await _tree().process_frame
		var on_window: Rect2 = root.get_final_transform() * menu.panel_rect()
		var w := minf(size.x, size.y * 16.0 / 9.0)
		var h := w * 9.0 / 16.0
		var area := Rect2((size.x - w) / 2.0, (size.y - h) / 2.0, w, h)
		var inside := area.encloses(on_window)
		if not inside:
			print("status menu at %s: %s outside %s" % [size, on_window, area])
		ok = ok and inside
	root.size = old
	farm.free()
	return ok


func test_feed_spends_food_and_updates_the_button() -> bool:
	TranslationServer.set_locale("pt")
	var farm: Node = await _core_farm()
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	farm.open_status()
	var feed: Button = menu.get_node("%Feed")
	var ok := feed.visible and feed.text == "Alimentar (50)" and not feed.disabled
	ok = ok and "Sujeira" in _texts(menu) and "0" in _texts(menu)
	feed.pressed.emit()
	ok = ok and feed.text == "Alimentar (49)" and farm.get_node("FarmCore").snapshot()["stock"]["food"] == 49
	if not ok:
		print("feed button: %s, disabled %s; texts %s" % [feed.text, feed.disabled, _texts(menu)])
	farm.free()
	return ok


func test_no_food_disables_feed_with_the_reason() -> bool:
	TranslationServer.set_locale("pt")
	var farm: Node = await _core_farm()
	var core: FarmCore = farm.get_node("FarmCore")
	for i in 50:
		core.feed(0)
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	farm.open_status()
	var feed: Button = menu.get_node("%Feed")
	feed.grab_focus()
	var hint: Label = menu.get_node("%Hint")
	var ok := feed.disabled and feed.text == "Alimentar (0)" and hint.text == "Não há comida"
	ok = ok and feed.tooltip_text == "Não há comida"
	if not ok:
		print("feed button: %s, disabled %s, hint %s" % [feed.text, feed.disabled, hint.text])
	farm.free()
	return ok


func test_clean_is_disabled_without_waste_and_cleans() -> bool:
	TranslationServer.set_locale("pt")
	var farm: Node = await _core_farm()
	var core: FarmCore = farm.get_node("FarmCore")
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	farm.open_status()
	var clean: Button = menu.get_node("%Clean")
	var ok := clean.visible and clean.text == "Limpar" and clean.disabled and clean.tooltip_text == "Não há sujeira"
	core.paused = false
	for i in 8:
		core.advance(12.5)  # 60 minutes each: the first waste comes at 14:33
	ok = ok and not clean.disabled and core.snapshot()["digimon"][0]["waste"] == 1
	clean.pressed.emit()
	ok = ok and clean.disabled and core.snapshot()["digimon"][0]["waste"] == 0
	if not ok:
		print("clean button: disabled %s; farm %s" % [clean.disabled, core.snapshot()])
	farm.free()
	return ok


func test_focus_reaches_the_buttons() -> bool:
	var farm: Node = await _core_farm()
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	var viewport := farm.get_viewport()
	farm.open_status()
	viewport.push_input(_key(KEY_LEFT))
	viewport.push_input(_key(KEY_LEFT))
	var after_left := viewport.gui_get_focus_owner()
	var ok := after_left == menu.get_node("%Feed")
	viewport.push_input(_key(KEY_UP))
	var owner := viewport.gui_get_focus_owner()
	ok = ok and owner is PanelContainer  # the last row
	if not ok:
		print("focus after left, left: %s; after up: %s" % [after_left, owner])
	farm.free()
	return ok


# Review Focus 4: the sheet of a Digimon that is no longer on the farm closes.
func test_sheet_closes_when_its_digimon_is_gone() -> bool:
	var farm: Node = await _core_farm()
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	farm.open_status()
	var ok := menu.visible
	farm.get_node("FarmDirector").apply_snapshot({"minute_of_day": 600, "minutes": 600, "digimon": []})
	ok = ok and not menu.visible
	farm.free()
	return ok


func test_no_buttons_on_the_recompiled_game() -> bool:
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "oracle"
	farm.get_node("OracleBridge").dwc_native_path = "/nonexistent/dwc-native"
	_tree().root.add_child(farm)
	await _tree().process_frame
	farm.get_node("FarmDirector").apply_snapshot(FarmDirector.DEMO_SNAPSHOT)
	farm.open_status()
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	var ok: bool = menu.visible and not menu.get_node("%Feed").visible and not menu.get_node("%Clean").visible
	farm.free()
	return ok


func _joypad(viewport: Viewport, button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.button_index = button
		event.pressed = pressed
		viewport.push_input(event)


## A controller feeds through the sheet: Y opens it, left twice walks from Close to Feed, A presses, B closes.
func test_controller_feeds_through_the_sheet() -> bool:
	var farm: Node = await _core_farm()
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	var viewport := farm.get_viewport()
	var core: FarmCore = farm.get_node("FarmCore")
	_joypad(viewport, JOY_BUTTON_Y)
	var opened := menu.visible
	_joypad(viewport, JOY_BUTTON_DPAD_LEFT)
	var first := viewport.gui_get_focus_owner()
	_joypad(viewport, JOY_BUTTON_DPAD_LEFT)
	var second := viewport.gui_get_focus_owner()
	_joypad(viewport, JOY_BUTTON_A)
	var food := int(core.snapshot()["stock"]["food"])
	_joypad(viewport, JOY_BUTTON_B)
	var ok := opened and second == menu.get_node("%Feed") and food == 49 and not menu.visible
	if not ok:
		print("controller: opened %s, focus %s then %s, food %d, still open %s" % [opened, first, second, food,
				menu.visible])
	farm.free()
	return ok
