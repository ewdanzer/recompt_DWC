extends RefCounted
## The farm's machines on the bridge and in the shop (docs/desenho-remake-rotina.md), on the invented layers of
## hunt_layers.gd.

const Layers := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _core(name: String, edits := {}) -> FarmCore:
	TranslationServer.set_locale("pt")
	return Layers.core_as(Files._fresh("routine_" + name), "koromon", 2, edits)


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("routine: %s" % [what])
	return ok


func test_the_bridge() -> bool:
	var core := _core("bridge", {'"money": 10000': '"money": 2000'})
	var rows := core.routine()
	var ok := _check(rows.map(func(r: Dictionary) -> Array: return [r["id"], r["level"], r["max"], r["price"], r["rank"],
			r["refusal"], Array(r["rounds"])]) == [["feeder", 0, 3, 1500, 0, "", [480]], ["cleaner", 0, 3, 1000, 0, "", [480]], ["trainer", 0, 3, 2000, 0, "", [600]]], rows)
	ok = _check(core.improve_routine("oven") == "no_such_machine", "unknown") and ok
	ok = _check(core.improve_routine("feeder") == "" and core.money() == 500, core.money()) and ok
	ok = _check(core.improve_routine("feeder") == "rank_too_low" and core.improve_routine("cleaner") == "no_money", "refused") and ok
	rows = core.routine()
	ok = _check(rows[0]["level"] == 1 and Array(rows[0]["rounds"]) == [480, 1080], rows[0]) and ok
	core.free()
	var empty := FarmCore.new()
	ok = _check(empty.routine() == [] and empty.improve_routine("feeder") == "no_data", "no data") and ok
	empty.free()
	return ok


func test_the_shop() -> bool:
	var core := _core("shop")
	var menu: ShopMenu = load("res://ui/shop_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.open(core)
	menu.show_tab("farm")
	var s := menu.shown()
	var ok := _check(s["groups"][-1] == "Rotina da fazenda" and s["rows"][-3]["id"] == "routine:feeder" and
		s["rows"][-3]["text"] == "Alimentador · 1500 bits · Nível 0 de 3", s)
	menu.select("routine:feeder")
	ok = _check("08:00" in menu.shown()["description"] and not menu.shown()["buy_disabled"], menu.shown()) and ok
	menu.buy()
	s = menu.shown()
	ok = _check(core.money() == 8500 and s["selected"] == "routine:feeder" and s["refusal"] == "Alimentador está no nível 1", s) and ok
	menu.select("routine:cleaner")
	menu.select("routine:feeder")
	s = menu.shown()
	ok = _check(s["buy_disabled"] and "Rank 2" in s["refusal"] and "08:00, 18:00" in s["description"], s) and ok
	menu.buy()
	ok = _check(core.money() == 8500, "not without the rank") and ok
	menu.free()
	core.free()
	return ok


## Left turns a machine off and right on, in the shop; the training panel tells of a trainer that is off.
func test_on_and_off() -> bool:
	var core := _core("off", {'"trainer": 0': '"trainer": 1'})
	var menu: ShopMenu = load("res://ui/shop_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.open(core)
	menu.show_tab("farm")
	menu.select("routine:feeder")
	menu.change_quantity(-1)
	var ok := _check(core.turn_routine("feeder", false) == "not_owned" and core.turn_routine("oven", true) == "no_such_machine", "not owned")
	ok = _check("bits" in menu.shown()["total"], menu.shown()) and ok
	menu.select("routine:trainer")
	var less: Button = menu.get_node("%Less")
	var more: Button = menu.get_node("%More")
	ok = _check(menu.shown()["total"] == "Funcionando" and more.disabled and not less.disabled, menu.shown()) and ok
	menu.change_quantity(1)
	ok = _check(core.routine()[2]["on"], "on already") and ok
	less.pressed.emit()
	var s := menu.shown()
	ok = _check(not core.routine()[2]["on"] and s["total"] == "Em pausa" and less.disabled and not more.disabled and
		"Em pausa" in s["rows"][-1]["text"] and s["selected"] == "routine:trainer", s) and ok
	ok = _check(JSON.parse_string(Files._read("user://test_save_routine_off/farm.json"))["farm"]["routine"]["off"] == ["trainer"], "saved") and ok
	var panel: TrainingPanel = load("res://ui/training_panel.tscn").instantiate()
	_tree().root.add_child(panel)
	await _tree().process_frame
	panel.open(core, 0)
	ok = _check("em pausa" in panel.shown()["plan_about"] and not panel.shown()["plan_disabled"], panel.shown()) and ok
	panel.free()
	menu.change_quantity(1)
	ok = _check(core.routine()[2]["on"] and menu.shown()["total"] == "Funcionando", menu.shown()) and ok
	menu.free()
	core.free()
	return ok


func _send(event: InputEvent) -> void:
	Input.parse_input_event(event)
	Input.flush_buffered_events()
	await _tree().process_frame


func _pad(button: JoyButton, pressed: bool) -> void:
	var event := InputEventJoypadButton.new()
	event.button_index = button
	event.pressed = pressed
	await _send(event)


func _stick(axis: JoyAxis, value: float) -> void:
	var event := InputEventJoypadMotion.new()
	event.axis = axis
	event.axis_value = value
	await _send(event)


## One press, one machine: neither a direction held down the list nor a stick a little askew pauses those on the way.
func test_only_the_one_meant() -> bool:
	var core := _core("meant", {'"feeder": 0': '"feeder": 1', '"cleaner": 0': '"cleaner": 1', '"trainer": 0': '"trainer": 1'})
	var menu: ShopMenu = load("res://ui/shop_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.open(core)
	menu.show_tab("farm")
	menu.select("routine:feeder")
	for i in 3:
		await _tree().process_frame
	var wide: float = menu.get_node("%Panel").size.x
	var on := func() -> Array: return core.routine().map(func(m: Dictionary) -> bool: return m["on"])
	await _pad(JOY_BUTTON_DPAD_LEFT, true)
	var ok := _check(on.call() == [false, true, true], on.call())
	await _pad(JOY_BUTTON_DPAD_DOWN, true)
	await _pad(JOY_BUTTON_DPAD_DOWN, false)
	await _tree().create_timer(ShopMenu.RUN_AFTER + 0.2).timeout
	ok = _check(menu.shown()["selected"] == "routine:cleaner" and on.call() == [false, true, true], [menu.shown()["selected"], on.call()]) and ok
	await _pad(JOY_BUTTON_DPAD_LEFT, false)
	ok = _check("quantidade" not in menu.get_node("%Hint").text and "pausar" in menu.get_node("%Hint").text, menu.get_node("%Hint").text) and ok
	await _stick(JOY_AXIS_LEFT_Y, 0.8)
	await _stick(JOY_AXIS_LEFT_X, -0.55)
	ok = _check(on.call() == [false, true, true], ["askew", on.call()]) and ok
	await _stick(JOY_AXIS_LEFT_X, 0.0)
	await _stick(JOY_AXIS_LEFT_Y, 0.0)
	menu.select("routine:cleaner")
	await _stick(JOY_AXIS_LEFT_X, -0.9)
	await _stick(JOY_AXIS_LEFT_X, 0.0)
	ok = _check(on.call() == [false, false, true], ["the stick", on.call()]) and ok
	for i in 3:
		await _tree().process_frame
	ok = _check(is_equal_approx(menu.get_node("%Panel").size.x, wide), ["the panel stays", wide, menu.get_node("%Panel").size.x]) and ok
	menu.free()
	core.free()
	return ok


func test_the_top_level() -> bool:
	var core := _core("top", {'"feeder": 0': '"feeder": 3', '"rank": 0': '"rank": 9'})
	var menu: ShopMenu = load("res://ui/shop_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.open(core)
	menu.show_tab("farm")
	menu.select("routine:feeder")
	var s := menu.shown()
	var ok := _check(s["buy_disabled"] and s["total"] == "Funcionando" and s["refusal"] == "Já está no nível máximo" and
		"08:00, 13:00, 18:00" in s["description"], s)
	menu.free()
	core.free()
	return ok


## The machines work with the clock, tell when the food is over,.
func test_the_farm_hears_of_it() -> bool:
	var core := _core("empty", {'"feeder": 0': '"feeder": 1', '"food": 50': '"food": 0', '"minutes": 520': '"minutes": 470',
		'"satiety": 4': '"satiety": 3'})
	var director := FarmDirector.new()
	_tree().root.add_child(director)
	var told := []
	core.event.connect(func(kind: String, digimon: int) -> void: told.append([kind, digimon]))
	core.minutes_per_second = 1.0
	for i in 15:
		core.advance(1.0)
	var ok := _check(told.has(["feeder_empty", -1]), told)
	director.status_label = Label.new()
	director._on_core_event("feeder_empty", -1)
	ok = _check("sem comida" in director.status_label.text, director.status_label.text) and ok
	director.status_label.free()
	director.free()
	core.free()
	return ok


func test_skip_leaves_the_mess_to_the_cleaner() -> bool:
	var ok := true
	for how: Array in [[0, true], [1, true], [1, false]]:
		var level: int = how[0]
		var runs: bool = level > 0 and how[1]
		var core := _core("skip", {'"cleaner": 0': '"cleaner": %d' % level, '"since_waste": 13': '"since_waste": 365'})
		if level > 0:
			core.turn_routine("cleaner", how[1])
		var ended := []
		core.skip_ended.connect(func(kind: String, _digimon: int) -> void: ended.append(kind))
		core.skip()
		for i in 30:
			if int(core.snapshot()["digimon"][0]["waste"]) == 0:
				core.advance(1.0 / 60.0)
		var soiled: bool = int(core.snapshot()["digimon"][0]["waste"]) > 0
		ok = _check(soiled and ended.has("soiled") == not runs, [how, soiled, ended]) and ok
		core.free()
	return ok


func test_the_plan_on_the_training_panel() -> bool:
	var core := _core("plan")
	var panel: TrainingPanel = load("res://ui/training_panel.tscn").instantiate()
	_tree().root.add_child(panel)
	await _tree().process_frame
	panel.open(core, 0)
	var s := panel.shown()
	var ok := _check(s["plan"] == "Treinar aqui todo dia" and s["plan_disabled"] and "aba Fazenda" in s["plan_about"], s)
	core.improve_routine("trainer")
	panel.open(core, 0)
	var plan: Button = panel.get_node("%Plan")
	ok = _check(not panel.shown()["plan_disabled"] and "10:00" in panel.shown()["plan_about"], panel.shown()) and ok
	plan.pressed.emit()
	s = panel.shown()
	var at: String = core.training_plan(0)["facility"]
	ok = _check(at != "" and s["plan"] == "Parar o treino diário" and s["facilities"][0].ends_with(" · todo dia"), s) and ok
	ok = _check('"plan": "%s"' % at in Files._read("user://test_save_routine_plan/farm.json"), at) and ok
	plan.pressed.emit()
	ok = _check(core.training_plan(0)["facility"] == "" and not panel.shown()["facilities"][0].contains("todo dia"), panel.shown()) and ok
	ok = _check(core.set_training_plan(0, "nowhere") == "no_such_facility" and core.set_training_plan(7, "") != "", "refused") and ok
	panel.free()
	core.free()
	return ok


func test_the_trainers_session() -> bool:
	var core := _core("session", {'"trainer": 0': '"trainer": 1', '"minutes": 520': '"minutes": 595'})
	var director := FarmDirector.new()
	_tree().root.add_child(director)
	var at := ""
	for f: Dictionary in core.facilities():
		if f.get("trains", false):
			at = f["id"]
	var ok := _check(core.set_training_plan(0, at) == "" and core.training_plan(0)["refusal"] == "", core.training_plan(0))
	var told := []
	core.event.connect(func(kind: String, digimon: int) -> void: told.append([kind, digimon]))
	core.minutes_per_second = 1.0
	for i in 10:
		core.advance(1.0)
	ok = _check(told.count(["trained", 0]) == 1 and told.count(["routine_trained", -1]) == 1, told) and ok
	director.status_label = Label.new()
	director.status_label.text = "Aviso sério"  # what matters more stays
	director._on_core_event("routine_trained", -1)
	ok = _check(director.status_label.text == "Aviso sério", director.status_label.text) and ok
	director.status_label.text = ""
	director._on_core_event("routine_trained", -1)
	ok = _check("sessão do dia" in director.status_label.text, director.status_label.text) and ok
	director.status_label.free()
	director.free()
	core.free()
	return ok


func test_skip_goes_through_a_session() -> bool:
	var core := _core("skip_session", {'"trainer": 0': '"trainer": 1', '"minutes": 520': '"minutes": 595'})
	var ok := _check(core.set_training_plan(0, "empty_lot") == "", "plan")
	var ended := []
	core.skip_ended.connect(func(kind: String, _digimon: int) -> void: ended.append(kind))
	var told := []
	core.event.connect(func(kind: String, _digimon: int) -> void: told.append(kind))
	core.skip()
	for i in 30:
		if not told.has("routine_trained"):
			core.advance(1.0 / 60.0)
	ok = _check(told.has("routine_trained") and not ended.has("trained") and not ended.has("routine_trained"), [told, ended]) and ok
	core.free()
	return ok


func test_the_open_panel_follows_a_session() -> bool:
	var core := _core("follow", {'"trainer": 0': '"trainer": 1', '"minutes": 520': '"minutes": 595',
		'"fatigue": 0': '"fatigue": 29'})
	core.set_training_plan(0, "empty_lot")
	var panel: TrainingPanel = load("res://ui/training_panel.tscn").instantiate()
	_tree().root.add_child(panel)
	await _tree().process_frame
	panel.open(core, 0)
	panel.get_node("%Plan").grab_focus()
	var ok := _check("10:00" in panel.shown()["plan_about"], panel.shown())
	core.minutes_per_second = 1.0
	for i in 10:
		core.advance(1.0)
	ok = _check("descansa" in panel.shown()["plan_about"] and panel.shown()["hint"] == panel.shown()["plan_about"], panel.shown()) and ok
	panel.free()
	core.free()
	return ok


func test_a_plan_on_a_stored_cage() -> bool:
	var core := _core("stored", {'"trainer": 0': '"trainer": 1'})
	core.set_training_plan(0, "empty_lot")
	var ok := _check(core.store_cage("empty_lot") == "", "store")
	var panel: TrainingPanel = load("res://ui/training_panel.tscn").instantiate()
	_tree().root.add_child(panel)
	await _tree().process_frame
	panel.open(core, 0)
	ok = _check("Empty Lot" in panel.shown()["plan_about"] and "guardado" in panel.shown()["plan_about"], panel.shown()) and ok
	panel.free()
	core.free()
	return ok
