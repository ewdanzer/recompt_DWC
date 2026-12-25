extends RefCounted
## HuntEnd: the end of the hunt, the card's Digimon kept or let go until they fit, and the way back to the farm
## (docs/plano-remake-caca.md, tasks 13 and 19), on the invented layers of hunt_layers.gd (every species 12 G; rank 0's
## farm holds 64 G).

const Layers := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const AT_540 := {'"minutes": 520': '"minutes": 540'}


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


## A farm of `count` strong Koromon at 09:00 and a hunt begun at the Meadow with `caught` of its wild ones beaten (a
## fight each, 10 minutes) and scanned to the card, then 30 minutes more.
func _hunt(name: String, count: int, caught: int) -> Array:
	var dir := Files._fresh("hunt_end_" + name)
	var edits := AT_540.duplicate()
	edits.merge(Layers.STRONG)
	var core := Layers.core_with(dir, count, edits) if count > 1 else Layers.core_as(dir, "koromon", 2, edits)
	var hunt := core.begin_hunt("gate_0")
	for i in caught:
		var battle := hunt.fight(i)
		battle.skip()
		hunt.finish_fight(battle)
		battle.free()
		hunt.scan(i)
	hunt.tick(30)
	return [core, hunt]


func _end(core: FarmCore, hunt: HuntCore, reason: String) -> HuntEnd:
	var screen: HuntEnd = load("res://ui/hunt_end.tscn").instantiate()
	_tree().root.add_child(screen)
	await _tree().process_frame
	screen.open(core, hunt, reason)
	return screen


func test_all_fit() -> bool:
	TranslationServer.set_locale("pt")
	var parts := _hunt("fit", 1, 2)
	var core: FarmCore = parts[0]
	var hunt: HuntCore = parts[1]
	var screen := await _end(core, hunt, "time")
	var done := []
	screen.finished.connect(func(result: Dictionary) -> void: done.append(result))
	var s := screen.shown()
	var ok: bool = s["rows"].size() == 2 and s["rows"].all(func(r: Dictionary) -> bool: return r["keep"] and r["size"] == 12)
	ok = ok and s["used"] == 36 and s["capacity"] == 64 and s["fits"] and not s["back_disabled"]
	ok = ok and s["title"] == "O tempo acabou" and s["hint"] == ""
	screen.back()
	ok = ok and done.size() == 1 and done[0]["refusal"] == "" and (done[0]["arrived"] as Array).size() == 2 and not screen.visible
	ok = ok and core.snapshot()["digimon"].size() == 3 and not core.paused
	if not ok:
		print("hunt end fit: %s, %s" % [s, done])
	screen.free()
	hunt.free()
	core.free()
	return ok


## Review Focus 4: a Digimon on the card that the farm has no room for.
func test_none_fits() -> bool:
	TranslationServer.set_locale("pt")
	var parts := _hunt("none", 5, 1)  # 60 G of 64: the Pagumon or Koromon caught (12 G) does not fit
	var core: FarmCore = parts[0]
	var hunt: HuntCore = parts[1]
	var minute: int = core.snapshot()["minutes"]
	var screen := await _end(core, hunt, "left")
	var done := []
	screen.finished.connect(func(result: Dictionary) -> void: done.append(result))
	var s := screen.shown()
	var ok: bool = s["rows"].size() == 1 and s["used"] == 72 and not s["fits"] and s["back_disabled"]
	ok = ok and s["hint"] == "Solte Digimon até caber" and s["title"] == "A caça terminou"
	screen.back()  # refused while it does not fit
	ok = ok and done.is_empty() and screen.visible
	screen.toggle(0)
	s = screen.shown()
	ok = ok and not s["rows"][0]["keep"] and s["used"] == 60 and s["fits"] and not s["back_disabled"] and s["hint"] == ""
	screen.back()
	ok = ok and done.size() == 1 and (done[0]["arrived"] as Array).is_empty() and core.snapshot()["digimon"].size() == 5
	ok = ok and int(core.snapshot()["minutes"]) == minute + 10 + 30  # the fight's and the walk's
	if not ok:
		print("hunt end none: %s, %s, minutes %s" % [s, done, core.snapshot()["minutes"]])
	screen.free()
	hunt.free()
	core.free()
	return ok


func test_empty_card() -> bool:
	TranslationServer.set_locale("pt")
	var parts := _hunt("empty", 1, 0)
	var core: FarmCore = parts[0]
	var hunt: HuntCore = parts[1]
	var screen := await _end(core, hunt, "left")
	var done := []
	screen.finished.connect(func(result: Dictionary) -> void: done.append(result))
	var s := screen.shown()
	var ok: bool = s["rows"].is_empty() and s["empty"] == "Nenhum Digimon capturado" and not s["back_disabled"]
	ok = ok and s["minutes"] == "30 min de caça"
	screen.back()
	ok = ok and done.size() == 1 and core.snapshot()["digimon"].size() == 1 and not core.paused
	if not ok:
		print("hunt end empty: %s, %s" % [s, done])
	screen.free()
	hunt.free()
	core.free()
	return ok


func test_farm_flow() -> bool:
	var dir := Files._fresh("hunt_end_farm")
	var maker := Layers.core_as(dir, "koromon", 2, AT_540)
	maker.save()
	maker.free()
	var layers := dir.path_join("layers")
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.get_node("OracleBridge").dwc_native_path = "/nonexistent/dwc-native"
	var core: FarmCore = farm.get_node("FarmCore")
	core.species_json = layers.path_join("species.json")
	core.set_growth_json(layers.path_join("evolutions.json"), layers.path_join("facilities.json"),
		layers.path_join("rules.json"))
	core.set_battle_json(layers.path_join("battle.json"), layers.path_join("titles.json"))
	farm.save_dir = dir
	_tree().root.add_child(farm)
	await _tree().process_frame
	core.set_hunt_json(layers.path_join("hunt.json"))  # after connect_core, which reads the cache's
	farm.open_hunt()
	var menu: GateMenu = farm.get_node("Hud/GateMenu")
	menu.enter()
	var scene: HuntScene = farm.hunt_scene
	var ok: bool = scene != null and not farm.visible and core.paused and scene.get_viewport().get_camera_3d() == scene.get_node("Camera")
	if scene != null:
		scene.answer_menu(true)  # no menu open: nothing
		ok = ok and scene.shown()["end"] == ""
		scene._open_menu()
		scene.answer_menu(true)
		var screen: HuntEnd = scene.get_node("Hud/HuntEnd")
		ok = ok and screen.visible
		screen.back()
		await _tree().process_frame
	ok = ok and farm.hunt_scene == null and farm.visible and farm.get_node("Hud").visible and not core.paused
	ok = ok and farm.get_viewport().get_camera_3d() == farm.get_node("Camera")
	if not ok:
		print("hunt farm flow: scene %s, visible %s, paused %s" % [farm.hunt_scene, farm.visible, core.paused])
	farm.free()
	return ok
