extends RefCounted
## GateMenu: the gates of the hunt, why a gate is closed or cannot be entered now, the partner and Enter
## (docs/plano-remake-caca.md, tasks 11 and 17), on the invented layers of hunt_layers.gd.

const Layers := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


## A Koromon's farm at `minute` of the new game's day, with `rank` and `money` written over the new game's.
func _core(name: String, minute := 540, rank := 0, money := 10000) -> FarmCore:
	return Layers.core_as(Files._fresh("gates_" + name), "koromon", 2, {'"minutes": 520': '"minutes": %d' % minute,
		'"rank": 0': '"rank": %d' % rank, '"money": 10000': '"money": %d' % money})


func _menu(core: FarmCore) -> GateMenu:
	var menu: GateMenu = load("res://ui/gate_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.open(core)
	return menu


func _press(menu: GateMenu, button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.device = 0
		event.button_index = button
		event.pressed = pressed
		menu.get_viewport().push_input(event)


func test_rows_and_reasons() -> bool:
	TranslationServer.set_locale("pt")
	var core := _core("rows", 700)  # the Meadow (longitude 200) is dark from 11:30
	var menu := await _menu(core)
	var rows: Array = menu.shown()["rows"]
	var ok: bool = rows.size() == 3 and rows[0]["open"] and rows[0]["night"] and rows[0]["reason"] == ""
	ok = ok and rows[0]["text"].contains("Noite") and rows[0]["name"] == "Meadow"
	ok = ok and not rows[1]["open"] and rows[1]["reason"] == "Rank 2 necessário"
	ok = ok and not rows[2]["open"] and rows[2]["reason"] == "Vença: Bloom Cup"
	ok = ok and menu.shown()["selected"] == "gate_0" and menu.shown()["description"] == "The Meadow."
	if not ok:
		print("gate rows: %s" % [menu.shown()])
	menu.free()
	core.free()
	return ok


func test_enter_starts_hunt() -> bool:
	TranslationServer.set_locale("pt")
	var core := _core("enter")
	var menu := await _menu(core)
	var started := []
	menu.hunt_started.connect(func(hunt: HuntCore, gate: Dictionary) -> void: started.append([hunt, gate]))
	menu.enter()
	var ok: bool = started.size() == 1 and started[0][0] is HuntCore and started[0][1]["id"] == "gate_0"
	ok = ok and not menu.visible and core.paused
	if started.size() == 1:
		core.finish_hunt(started[0][0], PackedInt32Array())
		started[0][0].free()
	menu.free()
	core.free()
	return ok


func test_refusal_shown() -> bool:
	TranslationServer.set_locale("pt")
	var core := _core("money", 540, 2, 100)
	var menu := await _menu(core)
	menu.select("gate_1")
	var shown := menu.shown()
	var ok: bool = shown["selected"] == "gate_1" and shown["enter_disabled"] and shown["refusal"] == "Bits insuficientes"
	menu.enter()
	ok = ok and menu.visible and not core.paused
	menu.free()
	core.free()
	var late := _core("late", 1300)
	menu = await _menu(late)
	shown = menu.shown()
	ok = ok and shown["enter_disabled"] and shown["refusal"] == "Não dá tempo de caçar hoje"
	if not ok:
		print("gate refusal: %s" % [shown])
	menu.free()
	late.free()
	return ok


func test_controller_only() -> bool:
	TranslationServer.set_locale("pt")
	var core := _core("pad", 540, 2)
	var menu := await _menu(core)
	var started := []
	var closed := [0]
	menu.hunt_started.connect(func(hunt: HuntCore, _gate: Dictionary) -> void: started.append(hunt))
	menu.closed.connect(func() -> void: closed[0] += 1)
	_press(menu, JOY_BUTTON_DPAD_DOWN)
	await _tree().process_frame
	var ok: bool = menu.shown()["selected"] == "gate_1"
	_press(menu, JOY_BUTTON_DPAD_UP)
	await _tree().process_frame
	ok = ok and menu.shown()["selected"] == "gate_0"
	_press(menu, JOY_BUTTON_B)
	await _tree().process_frame
	ok = ok and not menu.visible and closed[0] == 1 and started.is_empty()
	menu.open(core)
	_press(menu, JOY_BUTTON_DPAD_DOWN)
	await _tree().process_frame
	_press(menu, JOY_BUTTON_A)
	await _tree().process_frame
	ok = ok and started.size() == 1 and not menu.visible
	if started.size() == 1:
		ok = ok and started[0].snapshot()["gate"] == "gate_1"
		core.finish_hunt(started[0], PackedInt32Array())
		started[0].free()
	if not ok:
		print("gate pad: %s, started %d, closed %d" % [menu.shown(), started.size(), closed[0]])
	menu.free()
	core.free()
	return ok


func test_farm_opens_the_gates() -> bool:
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	_tree().root.add_child(farm)
	await _tree().process_frame
	var menu: GateMenu = farm.get_node("Hud/GateMenu")
	var key := InputEventKey.new()
	key.keycode = KEY_H
	key.pressed = true
	farm.get_viewport().push_input(key)
	var ok: bool = menu.visible and (farm.get_node("Hud/HuntButton") as Button).visible
	farm.open_match()  # one menu at a time
	ok = ok and not (farm.get_node("Hud/MatchMenu") as Control).visible
	menu.close()
	farm.free()
	return ok


func test_partner_shown() -> bool:
	TranslationServer.set_locale("pt")
	var core := Layers.core_with(Files._fresh("gates_partner"), 2, {'"minutes": 520': '"minutes": 540'})
	var menu := await _menu(core)
	var shown := menu.shown()
	var name: String = core.partners()[0]["name"]
	var ok: bool = shown["partners"] == 2 and shown["partner_index"] == 0 and shown["partner"] == name
	ok = ok and name == "KOROMON" and shown["partner_text"] == "Parceiro: Koromon" and not shown["enter_disabled"]
	for k in 3:  # down the three gates to the partner's button
		_press(menu, JOY_BUTTON_DPAD_DOWN)
		await _tree().process_frame
	_press(menu, JOY_BUTTON_A)
	await _tree().process_frame
	ok = ok and menu.shown()["partner_index"] == 1 and menu.visible
	menu.next_partner()
	ok = ok and menu.shown()["partner_index"] == 0
	menu.next_partner()
	var started := []
	menu.hunt_started.connect(func(hunt: HuntCore, _gate: Dictionary) -> void: started.append(hunt))
	menu.select("gate_0")
	menu.enter()
	ok = ok and started.size() == 1
	if started.size() == 1:
		ok = ok and started[0].snapshot()["partner"]["index"] == 1
		core.finish_hunt(started[0], PackedInt32Array())
		started[0].free()
	if not ok:
		print("gate partner: %s" % [menu.shown()])
	menu.free()
	core.free()
	return ok


func test_no_partner() -> bool:
	TranslationServer.set_locale("pt")
	var core := Layers.core_as(Files._fresh("gates_baby"), "botamon", 1, {'"minutes": 520': '"minutes": 540'})
	var menu := await _menu(core)
	var shown := menu.shown()
	var ok: bool = shown["partners"] == 0 and shown["partner"] == "" and shown["enter_disabled"]
	ok = ok and shown["refusal"] == "Nenhum dos seus Digimon pode lutar agora"
	ok = ok and shown["partner_text"] == "Parceiro: nenhum"
	menu.enter()
	ok = ok and menu.visible and not core.paused and core.snapshot()["money"] == 10000
	if not ok:
		print("gate no partner: %s" % [shown])
	menu.free()
	core.free()
	return ok


## A sick Koromon does not go along, as the farm's battles would not take it (hunt.hpp can_partner).
func test_sick_is_no_partner() -> bool:
	TranslationServer.set_locale("pt")
	var core := Layers.core_as(Files._fresh("gates_sick"), "koromon", 2,
		{'"minutes": 520': '"minutes": 540', '"sick": false': '"sick": true'})
	var menu := await _menu(core)
	var shown := menu.shown()
	var ok: bool = core.snapshot()["digimon"][0]["sick"] and shown["partners"] == 0 and shown["enter_disabled"]
	ok = ok and shown["refusal"] == "Nenhum dos seus Digimon pode lutar agora"
	if not ok:
		print("gate sick: %s" % [shown])
	menu.free()
	core.free()
	return ok


func _kit_core(name: String, items: Dictionary, kit: Array) -> FarmCore:
	TranslationServer.set_locale("pt")
	var edits := Layers.with_items(items, kit)
	edits['"minutes": 520'] = '"minutes": 540'
	return Layers.core_as(Files._fresh("gates_kit_" + name), "koromon", 2, edits)


func test_kit_page() -> bool:
	var core := _kit_core("page", {"shot_a": 3, "stun_shot_a": 1, "normal_bomb": 2, "sleep_bomb": 1, "stun_bomb": 1,
		"flash_bomb": 1, "memory_card_32": 1}, ["shot_a", "rapid_shot_a"])
	var menu := await _menu(core)
	var ok: bool = menu.shown()["kit_text"] == "Kit 2/5" and not menu.shown()["kit_visible"]
	menu.open_kit()
	var rows: Array = menu.shown()["kit_rows"]
	# what the farm has, and what the kit holds even with none left; never the card
	ok = ok and rows.map(func(r: Dictionary) -> String: return r["id"]) == ["shot_a", "rapid_shot_a", "stun_shot_a",
		"normal_bomb", "sleep_bomb", "stun_bomb", "flash_bomb"]
	ok = ok and rows[1]["held"] == 0 and rows[1]["in_kit"] and not rows[2]["in_kit"]
	menu.toggle_item("rapid_shot_a")
	for id in ["flash_bomb", "normal_bomb", "sleep_bomb", "stun_bomb"]:
		menu.toggle_item(id)
	var full := ["shot_a", "flash_bomb", "normal_bomb", "sleep_bomb", "stun_bomb"]
	ok = ok and menu.shown()["kit"] == full
	menu.toggle_item("stun_shot_a")  # the sixth
	ok = ok and menu.shown()["kit"] == full and menu.shown()["kit_hint"] == "O kit tem 5 espaços"
	menu.close_kit()
	ok = ok and menu.visible and menu.shown()["kit_text"] == "Kit 5/5"
	menu.open_kit()
	ok = ok and menu.shown()["kit"] == full
	if not ok:
		print("gate kit: %s" % [menu.shown()])
	menu.free()
	core.free()
	return ok


func test_kit_by_controller() -> bool:
	var core := _kit_core("pad", {"shot_a": 3, "normal_bomb": 2}, ["shot_a"])
	var menu := await _menu(core)
	for button in [JOY_BUTTON_DPAD_UP, JOY_BUTTON_DPAD_LEFT, JOY_BUTTON_A]:  # Partner, Kit
		_press(menu, button)
		await _tree().process_frame
	var ok: bool = menu.shown()["kit_visible"]
	for button in [JOY_BUTTON_DPAD_DOWN, JOY_BUTTON_A]:
		_press(menu, button)
		await _tree().process_frame
	ok = ok and menu.shown()["kit"] == ["shot_a", "normal_bomb"]
	_press(menu, JOY_BUTTON_A)
	await _tree().process_frame
	ok = ok and menu.shown()["kit"] == ["shot_a"]
	_press(menu, JOY_BUTTON_B)
	await _tree().process_frame
	ok = ok and menu.visible and not menu.shown()["kit_visible"]
	_press(menu, JOY_BUTTON_B)
	await _tree().process_frame
	ok = ok and not menu.visible
	if not ok:
		print("gate kit pad: %s" % [menu.shown()])
	menu.free()
	core.free()
	return ok


func test_kit_without_items() -> bool:
	var core := _kit_core("none", {"memory_card_32": 1}, [])
	var menu := await _menu(core)
	menu.open_kit()
	var ok: bool = menu.shown()["kit_rows"] == [] and menu.shown()["kit_hint"].begins_with("Sem itens")
	menu.close()
	menu.open(core)  # the page does not stay open
	ok = ok and not menu.shown()["kit_visible"]
	menu.free()
	core.free()
	return ok
