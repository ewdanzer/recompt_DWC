extends RefCounted
## ShopMenu: the tabs, what is on sale and why not, the quantity and buying (docs/plano-remake-loja.md, task 5), on the
## invented layers of hunt_layers.gd.

const Layers := preload("res://tests/hunt_layers.gd")
const Battle := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _core(name: String, edits := {}) -> FarmCore:
	TranslationServer.set_locale("pt")
	return Layers.core_as(Files._fresh("shopmenu_" + name), "koromon", 2, edits)


func _menu(core: FarmCore) -> ShopMenu:
	var menu: ShopMenu = load("res://ui/shop_menu.tscn").instantiate()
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
		push_error("shop menu: %s" % [what])
	return ok


func _row(menu: ShopMenu, id: String) -> Dictionary:
	for r: Dictionary in menu.shown()["rows"]:
		if r["id"] == id:
			return r
	return {}


func test_tabs_and_groups() -> bool:
	var core := _core("tabs")
	var menu := await _menu(core)
	var s := menu.shown()
	var ok := _check(s["visible"] and s["tab"] == "care" and s["rows"].size() == 4 and s["selected"] == "food" and
		s["money"] == "10000 bits", s)
	menu.show_tab("hunt")
	s = menu.shown()
	ok = _check(s["rows"].size() == 37 and s["groups"] == ["Tiros", "Bombas", "Fios", "Iscas", "Minas", "Armadilhas",
		"Cartões de memória"], s) and ok
	var locked := _row(menu, "shot_b")
	ok = _check(locked["disabled"] and locked["reason"] == "Rank 2 necessário", locked) and ok
	ok = _check(_row(menu, "shot_burst_a")["reason"] == "Vença: Bloom Cup", "title") and ok
	ok = _check(_row(menu, "shot_a")["text"].contains("20/99") and not _row(menu, "shot_a")["disabled"], "held") and ok
	ok = _check(_row(menu, "memory_card_32")["text"].contains("Você tem"), _row(menu, "memory_card_32")) and ok
	menu.select("shot_b")
	ok = _check(menu.shown()["buy_disabled"] and menu.shown()["refusal"] == "Rank 2 necessário", menu.shown()) and ok
	menu.show_tab("upgrades")
	ok = _check(menu.shown()["rows"].size() == 24 and menu.shown()["groups"] == ["Analisadores", "Radares"], "up") and ok
	menu.free()
	core.free()
	return ok


func test_quantity_and_buying() -> bool:
	var core := _core("buy")
	var menu := await _menu(core)
	menu.change_quantity(-1)
	var ok := _check(menu.shown()["quantity"] == 1, "from 1")
	menu.change_quantity(2)
	ok = _check(menu.shown()["quantity"] == 3 and menu.shown()["total"] == "10 × 3 = 30 bits", menu.shown()) and ok
	menu.buy()
	var s := menu.shown()
	ok = _check(s["money"] == "9970 bits" and _row(menu, "food")["text"].contains("53/99") and s["quantity"] == 1 and
		s["refusal"] == "Comprado: 3 × Item 0", s) and ok
	menu.change_quantity(500)
	ok = _check(menu.shown()["quantity"] == 46, menu.shown()) and ok
	menu.buy()
	s = menu.shown()
	ok = _check(s["buy_disabled"] and s["quantity"] == 0 and core.money() == 9970 - 460, s) and ok
	menu.buy()  # nothing more fits
	ok = _check(core.money() == 9510 and
		menu.shown()["refusal"] == "Você não pode carregar mais deste item", menu.shown()) and ok
	menu.show_tab("hunt")
	menu.select("memory_card_64")
	menu.buy()
	ok = _check(menu.shown()["buy_disabled"] and core.shop().filter(func(r: Dictionary) -> bool:
		return r["id"] == "memory_card_64")[0]["held"] == 1, menu.shown()) and ok
	menu.buy()
	ok = _check(menu.shown()["refusal"] == "Você já tem este item", menu.shown()) and ok
	menu.free()
	core.free()
	return ok


func test_no_money() -> bool:
	var core := _core("poor", {'"money": 10000': '"money": 25'})
	var menu := await _menu(core)
	menu.change_quantity(9)
	var ok := _check(menu.shown()["quantity"] == 2, menu.shown())
	menu.show_tab("upgrades")
	ok = _check(menu.shown()["buy_disabled"] and menu.shown()["refusal"] == "Bits insuficientes", menu.shown()) and ok
	menu.free()
	core.free()
	return ok


## The game on a cache without shop.json (Review Focus 1): the shop opens and says so.
func test_without_data() -> bool:
	TranslationServer.set_locale("pt")
	var core := Battle.core_as(Files._fresh("shopmenu_none"), "koromon", 2)
	var menu := await _menu(core)
	var s := menu.shown()
	var ok := _check(s["visible"] and s["rows"] == [] and s["buy_disabled"] and
		s["refusal"] == "Ainda sem produtos (falta a ROM)", s)
	menu.change_quantity(1)
	menu.buy()
	menu.show_tab("hunt")
	await _press(menu, JOY_BUTTON_B)
	ok = _check(not menu.visible, "closed") and ok
	menu.free()
	core.free()
	return ok


func test_the_clock_waits() -> bool:
	var core := _core("clock")
	var menu := await _menu(core)
	var ok := _check(core.paused, "paused")
	menu.close()
	ok = _check(not core.paused, "back") and ok
	core.paused = true
	menu.open(core)
	menu.close()
	ok = _check(core.paused, "as it was") and ok
	menu.free()
	core.free()
	return ok


func test_controller_only() -> bool:
	var core := _core("pad")
	var menu := await _menu(core)
	var closed := [0]
	menu.closed.connect(func() -> void: closed[0] += 1)
	await _press(menu, JOY_BUTTON_DPAD_RIGHT)
	await _press(menu, JOY_BUTTON_DPAD_RIGHT)
	await _press(menu, JOY_BUTTON_DPAD_LEFT)
	var ok := _check(menu.shown()["quantity"] == 2 and menu.shown()["selected"] == "food", menu.shown())
	await _press(menu, JOY_BUTTON_A)
	ok = _check(core.money() == 9980, core.money()) and ok
	await _press(menu, JOY_BUTTON_RIGHT_SHOULDER)
	ok = _check(menu.shown()["tab"] == "hunt" and menu.shown()["selected"] == "shot_a", menu.shown()) and ok
	await _press(menu, JOY_BUTTON_DPAD_DOWN)
	await _press(menu, JOY_BUTTON_DPAD_DOWN)
	ok = _check(menu.shown()["selected"] == "rapid_shot_a", menu.shown()) and ok
	await _press(menu, JOY_BUTTON_DPAD_UP)
	await _press(menu, JOY_BUTTON_A)  # locked: nothing
	ok = _check(core.money() == 9980 and menu.shown()["selected"] == "shot_b", menu.shown()) and ok
	await _press(menu, JOY_BUTTON_LEFT_SHOULDER)
	await _press(menu, JOY_BUTTON_LEFT_SHOULDER)
	ok = _check(menu.shown()["tab"] == "farm", menu.shown()) and ok
	await _press(menu, JOY_BUTTON_B)
	ok = _check(not menu.visible and closed[0] == 1, closed) and ok
	menu.free()
	core.free()
	return ok


func test_farm_opens_the_shop() -> bool:
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	_tree().root.add_child(farm)
	await _tree().process_frame
	var menu: ShopMenu = farm.get_node("Hud/ShopMenu")
	await _press(menu, JOY_BUTTON_START)
	var ok := _check(menu.visible and (farm.get_node("Hud/ShopButton") as Button).visible, "start")
	farm.open_match()
	farm.open_hunt()
	farm.open_status()
	for name in ["MatchMenu", "GateMenu", "StatusMenu"]:
		ok = _check(not (farm.get_node("Hud/" + name) as Control).visible, name) and ok
	menu.close()
	farm.open_hunt()
	farm.open_shop()
	ok = _check(not menu.visible, "over the gates") and ok
	farm.free()
	return ok


## A second visit shows the farm as it is now, not the last visit's quantity, limits and notice.
func test_opened_again() -> bool:
	var full := _core("again_full")
	var menu := await _menu(full)
	menu.change_quantity(99)
	menu.buy()
	var ok := _check(menu.shown()["buy_disabled"] and full.snapshot()["stock"]["food"] == 99, menu.shown())
	menu.close()
	var eaten := _core("again_eaten")  # the same shop once the food has gone down: 50 again
	menu.open(eaten)
	var s := menu.shown()
	ok = _check(not s["buy_disabled"] and s["quantity"] == 1 and s["refusal"] == "" and s["selected"] == "food", s) and ok
	await _press(menu, JOY_BUTTON_A)
	ok = _check(eaten.snapshot()["stock"]["food"] == 51, "A buys on the second visit") and ok
	menu.free()
	full.free()
	eaten.free()
	return ok


## A tilt of the stick that walks changes the quantity by one, whatever it tells on the way.
func test_the_stick_changes_the_quantity() -> bool:
	var core := _core("stick")
	var menu := await _menu(core)
	var ok := true
	for step: Array in [["left", 0], ["right", 2]]:
		Settings.stick = step[0]
		for tilt: Array in [[[0.3, 0.6, 1.0, 0.0], 2], [[-0.3, -0.7, -1.0, 0.0], 1]]:
			for value: float in tilt[0]:
				var event := InputEventJoypadMotion.new()
				event.axis = step[1]
				event.axis_value = value
				menu.get_viewport().push_input(event)
			ok = _check(menu.shown()["quantity"] == tilt[1], [step, tilt, menu.shown()["quantity"]]) and ok
	Settings.load_settings()
	menu.free()
	core.free()
	return ok
