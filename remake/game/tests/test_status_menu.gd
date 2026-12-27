extends RefCounted
## StatusMenu: the Digimon's sheet, opened from the farm (Task 14).

const Growth := preload("res://tests/growth_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const BattleLayers := preload("res://tests/battle_layers.gd")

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
	return await _inside_16_9(await _farm()) and await _inside_16_9(await _core_farm())


## The sheet of `farm` (freed here) stays inside the 16:9 area at three window sizes; on the core's farm it has both
## columns.
func _inside_16_9(farm: Node) -> bool:
	var root := _tree().root
	var old := root.size
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	farm.open_status()
	var ok := true
	if farm.source == "offline" and not menu.get_node("%Side").visible:
		print("status menu on the core's farm without its second column")
		ok = false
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
	viewport.push_input(_key(KEY_LEFT))  # Rest
	viewport.push_input(_key(KEY_LEFT))  # Clean
	viewport.push_input(_key(KEY_LEFT))  # Feed
	var after_left := viewport.gui_get_focus_owner()
	var ok := after_left == menu.get_node("%Feed")
	viewport.push_input(_key(KEY_UP))
	var owner := viewport.gui_get_focus_owner()
	ok = ok and owner is PanelContainer  # the last row
	if not ok:
		print("focus after three lefts: %s; after up: %s" % [after_left, owner])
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
	_joypad(viewport, JOY_BUTTON_DPAD_LEFT)  # Rest
	_joypad(viewport, JOY_BUTTON_DPAD_LEFT)  # Clean
	var first := viewport.gui_get_focus_owner()
	_joypad(viewport, JOY_BUTTON_DPAD_LEFT)  # Feed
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


## The sheet alone, on a core made from the growth fixture, showing its Digimon at 07:00 of day 1.
func _growth_sheet(dir: String) -> Array:
	var core := Growth.core(dir)
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.core = core
	menu.show_digimon(core.snapshot()["digimon"][0], 420, 0)
	return [menu, core]


func test_growth_rows() -> bool:
	TranslationServer.set_locale("pt")
	var pair: Array = await _growth_sheet("user://test_status_growth_rows")
	var menu: StatusMenu = pair[0]
	var core: FarmCore = pair[1]
	var d: Dictionary = core.snapshot()["digimon"][0]
	var s := menu.shown()
	var attack: Array = d["ranges"]["attack"]
	var heat: Array = d["ranges"]["heat"]
	var hp: Array = d["ranges"]["hp"]
	var ok: bool = s.get("affinity_holy") == "0" and s.get("affinity_insect_plant") == "0"
	ok = ok and s.get("ap_heat") == "%d (%d–%d)" % [d["heat"], heat[0], heat[1]]
	ok = ok and s.get("hp") == "%d / %d (%d–%d)" % [d["hp"], d["max_hp"], hp[0], hp[1]]
	ok = ok and s.get("attack") == "%d (%d–%d)" % [d["attack"], attack[0], attack[1]]
	ok = ok and s.get("generation") == "0" and s.get("fatigue") == "0" and s.get("battles") == "0 vencidas de 0"
	ok = ok and s.get("deadline") == "no dia 3 por volta das 07:00" and not s.has("hatch")
	var texts := _texts(menu)
	ok = ok and "Afinidades" in texts and "Sagrado" in texts and "Calor" in texts and "Evolui" in texts
	var train: Button = menu.get_node("%Train")
	var guide: Button = menu.get_node("%Guide")
	ok = ok and train.visible and train.text == "Treinar" and not train.disabled and guide.visible and not guide.disabled
	if not ok:
		print("growth rows: %s" % [s])
	menu.free()
	core.free()
	return ok


func test_egg_shows_only_when_it_hatches() -> bool:
	TranslationServer.set_locale("pt")
	var pair: Array = await _growth_sheet("user://test_status_egg")
	var menu: StatusMenu = pair[0]
	var core: FarmCore = pair[1]
	menu.show_digimon({"species": "digitama", "name": "DIGITAMA", "stage": 0, "is_egg": true,
		"hatch_at": {"day": 2, "minute_of_day": 420}, "satiety": 0, "waste": 0}, 1000, 0)
	var s := menu.shown()
	var ok: bool = s.get("hatch") == "no dia 2 às 07:00" and not s.has("satiety") and not s.has("affinity_holy")
	ok = ok and not s.has("deadline") and s.get("stage") == "Digitama"
	for button in ["%Train", "%Guide", "%Feed", "%Clean"]:
		ok = ok and not menu.get_node(button).visible
	ok = ok and menu.get_viewport().gui_get_focus_owner() == menu.get_node("%Close")
	menu.show_digimon(core.snapshot()["digimon"][0], 420, 0)
	ok = ok and menu.shown().has("satiety") and not menu.shown().has("hatch") and menu.get_node("%Train").visible
	if not ok:
		print("egg sheet: %s" % [s])
	menu.free()
	core.free()
	return ok


func test_train_opens_the_panel_and_the_sheet_follows() -> bool:
	TranslationServer.set_locale("pt")
	var pair: Array = await _growth_sheet("user://test_status_train")
	var menu: StatusMenu = pair[0]
	var core: FarmCore = pair[1]
	var train: Button = menu.get_node("%Train")
	var panel: TrainingPanel = menu.get_node("%TrainingPanel")
	train.grab_focus()
	train.pressed.emit()
	var viewport := menu.get_viewport()
	var ok: bool = panel.visible and panel.is_ancestor_of(viewport.gui_get_focus_owner())
	panel.get_node("%Accept").pressed.emit()
	viewport.push_input(_key(KEY_ESCAPE))  # closes the panel, not the sheet
	ok = ok and not panel.visible and menu.visible and menu.shown().get("fatigue") == "1"
	ok = ok and viewport.gui_get_focus_owner() == train
	if not ok:
		print("train from the sheet: panel %s, sheet %s, focus %s" % [panel.visible, menu.shown(),
				viewport.gui_get_focus_owner()])
	menu.free()
	core.free()
	return ok


func test_too_weak_disables_train_with_the_reason() -> bool:
	TranslationServer.set_locale("pt")
	var pair: Array = await _growth_sheet("user://test_status_weak")
	var menu: StatusMenu = pair[0]
	var core: FarmCore = pair[1]
	for i in 10:
		core.train(0, "empty_lot")
	menu.refresh(core.snapshot()["digimon"][0], 420, 0)
	var train: Button = menu.get_node("%Train")
	train.grab_focus()
	var ok: bool = train.disabled and train.tooltip_text == "Fraco demais para treinar: espere o HP voltar"
	ok = ok and menu.get_node("%Hint").text == train.tooltip_text
	if not ok:
		print("train button: disabled %s, tooltip %s" % [train.disabled, train.tooltip_text])
	menu.free()
	core.free()
	return ok


# a Digimon resting in the infirmary cannot train (Farm::train refuses Resting after Unwell): Train is disabled and
# says so, like every refused button of the sheet
func test_resting_disables_train_with_the_reason() -> bool:
	TranslationServer.set_locale("pt")
	var core := BattleLayers.core_as(Files._fresh("status_resting"), "koromon", 2, {'"hp": 320,': '"hp": 100,'})
	var ok := core.rest(0) == ""
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.core = core
	menu.show_digimon(core.snapshot()["digimon"][0], 420, 0)
	var train: Button = menu.get_node("%Train")
	ok = ok and train.disabled and train.tooltip_text == "Descansando: acorde-o antes"
	if not ok:
		print("resting train: disabled %s, tooltip %s" % [train.disabled, train.tooltip_text])
	menu.free()
	core.free()
	return ok


func test_guide_opens_and_cancel_returns_to_the_sheet() -> bool:
	TranslationServer.set_locale("pt")
	var pair: Array = await _growth_sheet("user://test_status_guide")
	var menu: StatusMenu = pair[0]
	var core: FarmCore = pair[1]
	var guide: Button = menu.get_node("%Guide")
	var panel: GuidePanel = menu.get_node("%GuidePanel")
	guide.grab_focus()
	guide.pressed.emit()
	var ok: bool = panel.visible and panel.title_text() == "Guia de evolução: Botamon" and panel.cards().size() == 3
	menu.get_viewport().push_input(_key(KEY_ESCAPE))
	ok = ok and not panel.visible and menu.visible and menu.get_viewport().gui_get_focus_owner() == guide
	menu.close()
	ok = ok and not menu.visible
	if not ok:
		print("guide from the sheet: panel %s, sheet %s" % [panel.visible, menu.visible])
	menu.free()
	core.free()
	return ok


func test_without_growth_data_train_and_guide_say_so() -> bool:
	TranslationServer.set_locale("pt")
	var core := FarmCore.new()
	core.start_new()
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.core = core
	menu.show_digimon(core.snapshot()["digimon"][0], 420, 0)
	var train: Button = menu.get_node("%Train")
	var guide: Button = menu.get_node("%Guide")
	var ok: bool = train.disabled and guide.disabled and train.tooltip_text == "Ainda sem os dados de crescimento (falta a ROM)"
	ok = ok and guide.tooltip_text == train.tooltip_text and menu.shown().get("deadline") == "—"
	if not ok:
		print("no data: %s %s %s" % [train.disabled, guide.disabled, menu.shown()])
	menu.free()
	core.free()
	return ok


## A Numemon at rank 0 goes back to an egg at its deadline: the sheet's row says so, label and hint, not "Evolui".
func test_rookie_at_rank_0_says_it_goes_back_to_an_egg() -> bool:
	TranslationServer.set_locale("pt")
	var core := Growth.core_as(Files._fresh("status_rookie"), "numemon", 3)
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.core = core
	var d: Dictionary = core.snapshot()["digimon"][0]
	menu.show_digimon(d, 420, 0)
	var at: Dictionary = d["deadline"]
	var minute := int(at["minute_of_day"])
	var texts := _texts(menu)
	var ok: bool = "Volta a ser ovo" in texts and not "Evolui" in texts
	ok = ok and menu.shown().get("deadline") == "no dia %d por volta das %02d:%02d" % [int(at["day"]), minute / 60,
			minute % 60]
	menu._row_of["deadline"].grab_focus()
	await _tree().process_frame
	var hint: String = menu.get_node("%Hint").text
	ok = ok and hint == "A menos que cumpra antes um caminho do Guia que o rank permita."
	if not ok:
		print("sheet of the Rookie: %s, hint %s" % [menu.shown(), hint])
	menu.free()
	core.free()
	return ok


## The legacy (docs/desenho-remake-heranca.md) on an egg, then only the move on who was born.
func test_the_egg_shows_its_legacy() -> bool:
	TranslationServer.set_locale("pt")
	var pair: Array = await _growth_sheet("user://test_status_legacy")
	var menu: StatusMenu = pair[0]
	var core: FarmCore = pair[1]
	var ok: bool = not menu.shown().has("legacy")
	menu.show_digimon({"species": "digitama", "name": "DIGITAMA", "stage": 0, "is_egg": true,
		"hatch_at": {"day": 2, "minute_of_day": 420}, "legacy": {"hp": 25, "attack": 8}, "legacy_move": "Guard"}, 1000, 0)
	ok = ok and menu.shown().get("legacy") == "+3 % · Guard" and not menu.shown().has("satiety")
	var hint: String = menu._row_of["legacy"].get_meta(&"hint")
	ok = ok and hint.contains("HP 25 %, Ataque 8 %")
	var d: Dictionary = core.snapshot()["digimon"][0].duplicate()
	ok = ok and d["legacy"] == {} and d["legacy_move"] == ""
	d["legacy_move"] = "Guard"
	menu.show_digimon(d, 1000, 0)
	ok = ok and menu.shown().get("legacy") == "Guard" and menu.shown().has("satiety")
	if not ok:
		print("legacy: %s / %s" % [menu.shown(), hint])
	menu.free()
	core.free()
	return ok


## The legacy of a saved egg, stat by stat, through the core and the bridge; the row keeps the focus while the clock runs,
## its hint follows the Digimon shown, and when the row goes the focus goes to Close.
func test_the_legacy_row_keeps_the_focus() -> bool:
	TranslationServer.set_locale("pt")
	var dir := "user://test_status_legacy_focus"
	BattleLayers.core_as(dir, "digitama", 0).free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	text = RegEx.create_from_string('"legacy": \\[[^\\]]*\\]').sub(text,
			'"legacy": [10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 3]')
	text = text.replace('"legacy_sp": 0', '"legacy_sp": 1')
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	var core := BattleLayers.core_on(BattleLayers.write(dir.path_join("layers")))
	core.start(dir)
	var egg: Dictionary = core.snapshot()["digimon"][0]
	var ok: bool = egg["is_egg"] and egg["legacy_move"] == "SP 1" and egg["legacy"] == {"hp": 1, "tp": 2, "attack": 3,
			"defense": 4, "wisdom": 5, "speed": 6, "heat": 7, "cold": 8, "thunder": 9, "light": 10}
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.show_digimon(egg, 1000, 0)
	var row: Control = menu._row_of["legacy"]
	var hint: Label = menu.get_node("%Hint")
	row.grab_focus()
	menu.refresh(egg, 1001, 0)
	ok = ok and menu.get_viewport().gui_get_focus_owner() == row and hint.text.contains("HP 1 %")
	var other := egg.duplicate()
	other["legacy"] = {"hp": 22}
	menu.refresh(other, 1002, 0)
	ok = ok and hint.text.contains("HP 22 %") and not hint.text.contains("Ataque")
	other["legacy"] = {}
	other["legacy_move"] = ""
	menu.refresh(other, 1003, 0)
	ok = ok and not row.visible and menu.get_viewport().gui_get_focus_owner() == menu.get_node("%Close")
	if not ok:
		print("legacy focus: %s %s; %s; %s" % [egg.get("legacy"), egg.get("legacy_move"), hint.text, menu.get_viewport().gui_get_focus_owner()])
	menu.free()
	core.free()
	return ok


## The personality (docs/desenho-remake-personalidade.md): the row on the sheet and, in the guide, the path it pulls to.
func test_personality_on_the_sheet_and_in_the_guide() -> bool:
	TranslationServer.set_locale("pt")
	var dir := "user://test_status_personality"
	var core := BattleLayers.core_as(dir, "botamon", 1, {'"fierce": 0': '"fierce": 48', '"gentle": 0': '"gentle": 12',
			'"seen": [': '"seen": [\n"pagumon",', '"dark": 0': '"dark": 15'})
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.core = core
	var d: Dictionary = core.snapshot()["digimon"][0]
	menu.show_digimon(d, 420, 0)
	var ok: bool = d["leaning"] == "virus" and menu.shown().get("personality") == "Bravo 48 · Manso 12"
	menu._row_of["personality"].grab_focus()
	ok = ok and menu.get_node("%Hint").text.contains("Vírus")
	var plain := d.duplicate()
	plain["leaning"] = ""
	menu.refresh(plain, 421, 0)
	ok = ok and not menu.get_node("%Hint").text.contains("Vírus")
	var paths: Array = core.guide(0, "")["paths"]
	var pulled := paths.filter(func(p: Dictionary) -> bool: return p["pulled"])
	ok = ok and pulled.size() == 1 and pulled[0]["to"] == "pagumon" and pulled[0]["requirements"][0]["value"] == 15
	menu.open_guide()
	var chips := {}
	for card in menu.get_node("%GuidePanel").cards():
		chips[card["name"]] = card["chips"]
	ok = ok and chips.get("Pagumon", []).has("combina com ele")
	for name in chips:
		ok = ok and (name == "Pagumon" or not chips[name].has("combina com ele"))
	var hidden := BattleLayers.core_as("user://test_status_personality_unseen", "botamon", 1, {'"fierce": 0': '"fierce": 48',
			'"dark": 0': '"dark": 15'})
	for path in hidden.guide(0, "")["paths"]:
		ok = ok and not path["pulled"] and (path["to"] != "pagumon" or path["requirements"][0]["value"] == null)
	hidden.free()
	if not ok:
		print("personality: %s; %s; %s; %s" % [d.get("leaning"), menu.shown(), chips, paths])
	menu.free()
	core.free()
	return ok
