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
			r["refusal"], Array(r["rounds"])]) == [["feeder", 0, 3, 1500, 0, "", [480]], ["cleaner", 0, 3, 1000, 0, "", [480]]], rows)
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
	var ok := _check(s["groups"][-1] == "Rotina da fazenda" and s["rows"][-2]["id"] == "routine:feeder" and
		s["rows"][-2]["text"] == "Alimentador · 1500 bits · Nível 0 de 3", s)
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


func test_the_top_level() -> bool:
	var core := _core("top", {'"feeder": 0': '"feeder": 3', '"rank": 0': '"rank": 9'})
	var menu: ShopMenu = load("res://ui/shop_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.open(core)
	menu.show_tab("farm")
	menu.select("routine:feeder")
	var s := menu.shown()
	var ok := _check(s["buy_disabled"] and s["total"] == "" and s["refusal"] == "Já está no nível máximo" and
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
	for level in [0, 1]:
		var core := _core("skip", {'"cleaner": 0': '"cleaner": %d' % level, '"since_waste": 13': '"since_waste": 365'})
		var ended := []
		core.skip_ended.connect(func(kind: String, _digimon: int) -> void: ended.append(kind))
		core.skip()
		for i in 30:
			if int(core.snapshot()["digimon"][0]["waste"]) == 0:
				core.advance(1.0 / 60.0)
		var soiled: bool = int(core.snapshot()["digimon"][0]["waste"]) > 0
		ok = _check(soiled and ended.has("soiled") == (level == 0), [level, soiled, ended]) and ok
		core.free()
	return ok
