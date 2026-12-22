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
