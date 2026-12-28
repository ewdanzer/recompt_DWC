extends RefCounted
## CageMenu, the shop's Farm tab and the sheet's Home row (docs/plano-remake-fazenda.md, task 4), on the invented layers
## of cage_layers.gd.

const Layers := preload("res://tests/cage_layers.gd")
const Growth := preload("res://tests/growth_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _core(name: String, count := 2, edits := {}) -> FarmCore:
	TranslationServer.set_locale("pt")
	return Layers.core_with(Files._fresh("cagemenu_" + name), count, edits)


func _open(path: String, core: FarmCore) -> Control:
	var menu: Control = load(path).instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.open(core)
	return menu


func _press(menu: Control, button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.device = 0
		event.button_index = button
		event.pressed = pressed
		menu.get_viewport().push_input(event)
	await _tree().process_frame


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("cage menu: %s" % [what])
	return ok


func test_what_it_shows() -> bool:
	var core := _core("shows")
	var menu: CageMenu = await _open("res://ui/cage_menu.tscn", core)
	var s := menu.shown()
	var ok := _check(s["space"] == "Espaço: 4 de 4" and s["selected"] == "waiting_room" and core.paused and
		s["cages"] == ["Waiting Room  2/8", "Empty Lot  0/2", "Playground  0/4", "Mini Infirmary  0/2"], s)
	ok = _check(s["digimon"] == ["✓ 1 · Koromon", "✓ 2 · Koromon"] and s["place_disabled"] and
		s["told"] == "Fica sempre na fazenda", s) and ok
	menu.select("playground")
	s = menu.shown()
	ok = _check(s["description"] == "Espaço: 2 · cabem 4\nAgrada: Dragão\nTreina: Ataque" and s["place"] == "Guardar" and
		s["digimon"][0] == "1 · Koromon (Waiting Room)" and s["told"] == "" and not s["place_disabled"], s) and ok
	menu.select("mini_infirmary")
	ok = _check(menu.shown()["description"].contains("Quem mora lá: HP +30 a cada 10 min"), menu.shown()) and ok
	menu.close()
	ok = _check(not core.paused, "the clock goes on") and ok
	menu.free()
	core.free()
	return ok


func test_controller_moves_and_stores() -> bool:
	var core := _core("pad", 3)
	var menu: CageMenu = await _open("res://ui/cage_menu.tscn", core)
	await _press(menu, JOY_BUTTON_DPAD_DOWN)  # the Empty Lot, for 2
	var ok := _check(menu.shown()["selected"] == "empty_lot", menu.shown())
	await _press(menu, JOY_BUTTON_DPAD_RIGHT)
	await _press(menu, JOY_BUTTON_A)
	var homes := func() -> Array: return core.snapshot()["digimon"].map(func(d: Dictionary) -> String: return d["home"])
	ok = _check(homes.call() == ["empty_lot", "waiting_room", "waiting_room"] and
		menu.shown()["told"] == "Koromon agora mora em Empty Lot", menu.shown()) and ok
	await _press(menu, JOY_BUTTON_DPAD_RIGHT)
	await _press(menu, JOY_BUTTON_A)
	await _press(menu, JOY_BUTTON_DPAD_DOWN)  # past the last line: the place button
	menu.bring(2)
	ok = _check(homes.call() == ["empty_lot", "empty_lot", "empty_lot"] and menu.shown()["told"].contains("lotado") and
		menu.shown()["cages"][1] == "Empty Lot  3/2" and menu.shown()["digimon"][0] == "✓ 1 · Koromon\nlotado",
		menu.shown()) and ok
	await _press(menu, JOY_BUTTON_DPAD_DOWN)
	await _press(menu, JOY_BUTTON_A)  # Store it
	ok = _check(homes.call() == ["waiting_room", "waiting_room", "waiting_room"] and
		menu.shown()["cages"][1] == "Empty Lot (guardado)" and menu.shown()["place"] == "Pôr na fazenda" and
		menu.shown()["told"].contains("Waiting Room"), menu.shown()) and ok
	await _press(menu, JOY_BUTTON_A)  # and back on the farm
	ok = _check(menu.shown()["told"] == "Empty Lot está na fazenda" and menu.shown()["cages"][3] == "Empty Lot  0/2",
		menu.shown()) and ok
	await _press(menu, JOY_BUTTON_DPAD_LEFT)
	await _press(menu, JOY_BUTTON_DPAD_UP)
	ok = _check(menu.shown()["selected"] == "mini_infirmary", menu.shown()) and ok
	await _press(menu, JOY_BUTTON_B)
	ok = _check(not menu.visible, "closed") and ok
	menu.free()
	core.free()
	return ok


func test_the_shop_sells_cages() -> bool:
	var core := _core("shop", 1, {'"money": 10000': '"money": 1700'})
	var menu: ShopMenu = await _open("res://ui/shop_menu.tscn", core)
	menu.show_tab("farm")
	var s := menu.shown()
	var ok := _check(s["groups"] == ["Cercados à venda", "Melhorar os seus", "Rotina da fazenda"] and s["selected"] == "cage:volcano" and
		s["rows"].map(func(r: Dictionary) -> String: return r["id"]) == ["cage:volcano", "cage:beach", "cage:zoo",
			"cage:gym", "cage:empty_lot", "cage:playground", "routine:feeder", "routine:cleaner", "routine:trainer"], s)
	ok = _check(s["description"] == "Espaço: 3 · cabem 6\nAgrada: Máquina, Dragão\nTreina: Ataque" and
		s["rows"][2]["reason"] == "Rank 2 necessário" and s["rows"][3]["reason"] == "Vença: Bloom Cup" and
		s["rows"][4]["reason"] == "Rank 6 necessário", s) and ok
	await _press(menu, JOY_BUTTON_A)
	s = menu.shown()
	ok = _check(core.money() == 800 and s["selected"] == "cage:volcano" and s["refusal"].contains("Sem espaço") and
		s["buy_disabled"] and s["rows"].size() == 9, s) and ok
	menu.select("cage:beach")
	await _press(menu, JOY_BUTTON_A)
	ok = _check(core.money() == 100, menu.shown()) and ok
	menu.close()
	menu.free()
	core.free()
	return ok


func test_the_shop_upgrades() -> bool:
	var core := _core("upgrade", 1, {'"rank": 0': '"rank": 9'})
	var menu: ShopMenu = await _open("res://ui/shop_menu.tscn", core)
	menu.show_tab("farm")
	menu.select("cage:beach")
	menu.buy()
	var ok := _check(menu.shown()["refusal"] == "Comprado: Beach. Já está na fazenda.", menu.shown())
	menu.select("cage:empty_lot")
	menu.buy()
	ok = _check(menu.shown()["refusal"] == "Empty Lot está no nível 1", menu.shown()) and ok
	menu.buy()
	ok = _check(menu.shown()["refusal"] == "Empty Lot está no nível 2" and menu.shown()["buy_disabled"], menu.shown()) and ok
	menu.buy()
	ok = _check(menu.shown()["refusal"] == "Já está no nível máximo" and core.money() == 10000 - 700 - 101 - 152,
		[core.money(), menu.shown()]) and ok
	menu.free()
	core.free()
	return ok


## The sheet's Home row: the count, the worst trouble in the text, all of them in the hint.
func test_the_sheet_tells_the_home() -> bool:
	var core := _core("sheet", 3, {'"sick": false': '"sick": true'})
	for i in 3:
		core.move_home(i, "empty_lot")
	var sheet: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(sheet)
	sheet.core = core
	sheet.show_digimon(core.snapshot()["digimon"][0], 600, 0)
	await _tree().process_frame
	var ok := _check(sheet.shown()["home"] == "Empty Lot 3/2 · doente ao lado", sheet.shown())
	(sheet._row_of["home"] as Control).grab_focus()
	ok = _check(sheet._hint.text.contains("contagiar") and sheet._hint.text.contains("Mora gente demais"),
		sheet._hint.text) and ok
	core.move_home(0, "playground")  # a dragon in a cage dragons like
	sheet.show_digimon(core.snapshot()["digimon"][0], 600, 0)
	ok = _check(sheet.shown()["home"] == "Playground 1/4 · gosta", sheet.shown()) and ok
	sheet.free()
	core.free()
	return ok


## Without the shop, and without any layer, the menu still opens (Review Focus 3).
func test_without_data() -> bool:
	TranslationServer.set_locale("pt")
	var ok := true
	var bare := FarmCore.new()
	bare.start_new()
	for core: FarmCore in [Growth.core(Files._fresh("cagemenu_none")), bare]:
		var menu: CageMenu = await _open("res://ui/cage_menu.tscn", core)
		ok = _check(menu.shown()["cages"].size() == 4, menu.shown()) and ok
		menu.select("playground")
		menu.bring(0)
		menu.place_or_store()
		menu.close()
		menu.free()
		core.free()
	return ok


func test_farm_opens_the_cages() -> bool:
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	_tree().root.add_child(farm)
	await _tree().process_frame
	var menu: CageMenu = farm.get_node("Hud/CageMenu")
	await _press(menu, JOY_BUTTON_RIGHT_SHOULDER)
	var ok := _check(menu.visible and (farm.get_node("Hud/CagesButton") as Button).visible, "R1")
	farm.open_shop()
	ok = _check(not (farm.get_node("Hud/ShopMenu") as Control).visible, "one at a time") and ok
	menu.close()
	farm.free()
	return ok


## The button that opens it may be the one that confirms: inside, it only confirms.
func test_the_opening_button_does_not_close_it() -> bool:
	var menu: CageMenu = load("res://ui/cage_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	menu.visible = true
	var event := InputEventAction.new()
	event.action = "open_cages"
	event.pressed = true
	menu._input(event)
	var ok := menu.visible
	menu.free()
	return ok


## The dirty cages say so, and Clean cleans the chosen one, also one where nobody lives; with the controller.
func test_clean_from_the_menu() -> bool:
	var core := _core("clean", 1, {'"waste": []': '"waste": [{"digimon": 0, "species": "koromon", "minutes": 1, "cage": "waiting_room"},'
		+ '{"digimon": 0, "species": "koromon", "minutes": 2, "cage": "playground"},'
		+ '{"digimon": 0, "species": "koromon", "minutes": 3, "cage": "playground"}]'})
	var menu: CageMenu = await _open("res://ui/cage_menu.tscn", core)
	var s := menu.shown()
	var ok := _check(s["cages"] == ["Waiting Room  1/8 · Sujeira: 1", "Empty Lot  0/2", "Playground  0/4 · Sujeira: 2",
		"Mini Infirmary  0/2"] and not s["clean_disabled"], s)
	await _press(menu, JOY_BUTTON_DPAD_DOWN)
	ok = _check(menu.shown()["selected"] == "empty_lot" and menu.shown()["clean_disabled"], menu.shown()) and ok
	await _press(menu, JOY_BUTTON_DPAD_DOWN)
	await _press(menu, JOY_BUTTON_DPAD_RIGHT)  # the Digimon
	await _press(menu, JOY_BUTTON_DPAD_DOWN)  # the buttons, Clean first
	await _press(menu, JOY_BUTTON_A)
	s = menu.shown()
	ok = _check(s["cages"][2] == "Playground  0/4" and s["cages"][0] == "Waiting Room  1/8 · Sujeira: 1" and s["clean_disabled"] and
		s["told"] == "Playground está limpo", s) and ok
	await _press(menu, JOY_BUTTON_DPAD_RIGHT)  # the focus is still there, and goes on to Store it
	await _press(menu, JOY_BUTTON_A)
	ok = _check(menu.shown()["cages"][3] == "Playground (guardado)" or menu.shown()["cages"][2] == "Playground (guardado)", menu.shown()) and ok
	menu.free()
	core.free()
	return ok
