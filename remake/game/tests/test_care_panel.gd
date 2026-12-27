extends RefCounted
## CarePanel (docs/desenho-remake-cuidado-completo.md, "Tela"): the four things to do, why each cannot be done, a
## bandage that works, a medicine that runs out, protein and petting; and the sheet and the notices of a sick Digimon.

const BattleLayers := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


## A core whose Koromon has the save's texts replaced (as edited outside the game).
func _core(name: String, changes := {}) -> FarmCore:
	return BattleLayers.core_as(Files._fresh(name), "koromon", 2, changes)


func _sheet(core: FarmCore) -> StatusMenu:
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.core = core
	menu.show_digimon(core.snapshot()["digimon"][0], 540, 0)
	return menu


func _key(keycode: Key) -> InputEventKey:
	var event := InputEventKey.new()
	event.keycode = keycode
	event.pressed = true
	return event


func _check(ok: bool, what: String, seen: Variant) -> bool:
	if not ok:
		print("care panel, %s: %s" % [what, seen])
	return ok


func test_healthy_shows_why_not() -> bool:
	TranslationServer.set_locale("pt")
	var core := _core("care_healthy")
	var menu := await _sheet(core)
	menu.get_node("%Care").pressed.emit()
	var panel: CarePanel = menu.get_node("%CarePanel")
	var s := panel.shown()
	var ok := _check(panel.visible and s["title"] == "Cuidar de Koromon", "title", s)
	ok = _check(s["status"] == "Saudável · Estresse 0 · Cansaço 0 · Vínculo 0", "status", s) and ok
	ok = _check(s["bandage"] == ["Curativo (10)", "Não está ferido", true], "bandage", s) and ok
	ok = _check(s["medicine"] == ["Remédio (10)", "Não está doente", true], "medicine", s) and ok
	ok = _check(s["protein"][0] == "Proteína (10)" and not s["protein"][2], "protein", s) and ok
	ok = _check(s["pet"] == ["Carinho", "Uma hora: estresse −5, vínculo +5", false], "pet", s) and ok
	# the focus walks the four and Back; B closes the panel, not the sheet, and focus returns to Care
	var viewport := menu.get_viewport()
	var seen := []
	for i in 5:
		seen.append(String(viewport.gui_get_focus_owner().name))
		viewport.push_input(_key(KEY_DOWN))
	ok = _check(seen == ["Bandage", "Medicine", "Protein", "Pet", "Back"], "focus", seen) and ok
	viewport.push_input(_key(KEY_ESCAPE))
	ok = _check(not panel.visible and menu.visible and viewport.gui_get_focus_owner() == menu.get_node("%Care"),
			"closing", viewport.gui_get_focus_owner()) and ok
	menu.free()
	core.free()
	return ok


func test_bandage_and_petting() -> bool:
	TranslationServer.set_locale("pt")
	var core := _core("care_injured", {'"injured": false': '"injured": true', '"fatigue": 0': '"fatigue": 35'})
	var menu := await _sheet(core)
	var ok := _check(String(menu.shown()["state"]).begins_with("Ferido · piora dia "), "state", menu.shown())
	menu.open_care()
	var panel: CarePanel = menu.get_node("%CarePanel")
	ok = _check(panel.shown()["bandage"][1] == "Cura o ferimento e o cansaço (chance: 100 %)", "chance",
			panel.shown()) and ok
	panel.get_node("%Bandage").pressed.emit()
	var s := panel.shown()
	var d: Dictionary = core.snapshot()["digimon"][0]
	ok = _check(s["result"] == "Funcionou!" and s["bandage"] == ["Curativo (9)", "Não está ferido", true] and
			not d["injured"] and d["fatigue"] == 0, "cured", s) and ok
	# pressing it again (the button is disabled, but its signal may be on its way) spends nothing
	panel.get_node("%Bandage").pressed.emit()
	ok = _check(core.snapshot()["stock"]["bandages"] == 9 and panel.shown()["result"] == "Não está ferido", "again",
			panel.shown()) and ok
	panel.get_node("%Pet").pressed.emit()
	s = panel.shown()
	ok = _check(s["result"] == "Koromon gostou" and s["pet"][1] == "Já está recebendo carinho" and s["pet"][2], "pet", s) and ok
	panel.get_node("%Back").pressed.emit()
	ok = _check(menu.shown()["state"] == "Saudável" and menu.shown()["bond"] == "2", "sheet", menu.shown()) and ok
	menu.free()
	core.free()
	return ok


func test_medicine_runs_out_and_the_shop_is_named() -> bool:
	TranslationServer.set_locale("pt")
	var core := _core("care_sick", {'"sick": false': '"sick": true', '"injured": false': '"injured": true', '"stress": 0': '"stress": 40',
		'"medicine": 10': '"medicine": 1'})
	var menu := await _sheet(core)
	menu.open_care()
	var panel: CarePanel = menu.get_node("%CarePanel")
	var both: bool = String(panel.shown()["status"]).begins_with("Ferido · Doente · Estresse 40") and \
			not panel.get_node("%Result").visible
	panel.get_node("%Medicine").pressed.emit()
	var s := panel.shown()
	var d: Dictionary = core.snapshot()["digimon"][0]
	var worked: bool = s["result"] == "Funcionou!" and s["medicine"][1] == "Não está doente" and d["stress"] == 0
	var failed: bool = s["result"] == "Não fez efeito. Estresse +1" and \
			s["medicine"][1] == "Acabaram os remédios: a loja vende" and d["stress"] == 41
	var ok := _check((worked if not d["sick"] else failed) and s["medicine"][0] == "Remédio (0)", "medicine", s)
	ok = _check(both, "every state named", s) and ok
	menu.free()
	core.free()
	return ok


func test_protein_and_rotten_food() -> bool:
	TranslationServer.set_locale("pt")
	var core := _core("care_protein", {'"satiety": 4': '"satiety": 2'})
	var menu := await _sheet(core)
	menu.open_care()
	var panel: CarePanel = menu.get_node("%CarePanel")
	panel.get_node("%Protein").pressed.emit()
	var d: Dictionary = core.snapshot()["digimon"][0]
	var ok := _check(panel.shown()["result"] == "A proteína está no chão" and d["food_on_floor"] == 4 and
			panel.shown()["pet"][1] == "Está comendo agora", "protein", panel.shown())
	menu.free()
	core.free()
	core = _core("care_rotten", {'"food_on_floor": 0': '"food_on_floor": 4', '"food_age": 0': '"food_age": 1440',
		'"satiety": 4': '"satiety": 2'})
	menu = await _sheet(core)
	var feed: Button = menu.get_node("%Feed")
	var clean: Button = menu.get_node("%Clean")
	ok = _check(feed.disabled and feed.tooltip_text == "Há comida estragada no chão: limpe antes" and
			menu.shown()["waste"] == "0 + comida estragada" and not clean.disabled, "rotten", menu.shown()) and ok
	clean.pressed.emit()
	ok = _check(not feed.disabled and clean.disabled and menu.shown()["waste"] == "0", "cleaned", menu.shown()) and ok
	menu.free()
	core.free()
	return ok


# Review Focus 4: neglect takes it back to an egg with the sheet and the panel open
func test_turns_into_an_egg_with_the_panel_open() -> bool:
	TranslationServer.set_locale("pt")
	var core := _core("care_gone", {'"sick": false': '"sick": true', '"near_death": false': '"near_death": true',
		'"untreated": 0': '"untreated": 1200', '"dying": 0': '"dying": 1440'})
	var menu := await _sheet(core)
	var ok := _check(String(menu.shown()["state"]).begins_with("À beira da morte · ovo dia 1, 08:"), "state", menu.shown())
	menu.open_care()
	var seen := []
	core.lost.connect(func(_d: int, _egg: String, neglected: bool) -> void: seen.append(neglected))
	core.advance(5.0)
	menu.refresh(core.snapshot()["digimon"][0], 545, 0)
	var panel: CarePanel = menu.get_node("%CarePanel")
	ok = _check(seen == [true] and not panel.visible and menu.visible and not menu.get_node("%Care").visible, "egg",
			[seen, panel.visible, menu.shown()]) and ok
	menu.free()
	core.free()
	return ok


func test_the_sheet_warns_of_hunger() -> bool:
	TranslationServer.set_locale("pt")
	var core := _core("care_hungry", {'"satiety": 4': '"satiety": 2', '"starving": 0': '"starving": 1100'})
	var menu := await _sheet(core)
	var ok := _check(menu.shown()["state"] == "Com fome · piora dia 1, 11:59", "hungry", menu.shown())
	menu.free()
	core.free()
	return ok


func test_notices() -> bool:
	TranslationServer.set_locale("pt")
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	_tree().root.add_child(farm)
	await _tree().process_frame
	var core: FarmCore = farm.get_node("FarmCore")
	var director: FarmDirector = farm.get_node("FarmDirector")
	var name: String = GrowthText.display_name(core.snapshot()["digimon"][0]["name"])
	core.event.emit("sick", 0)
	var ok := _check(director.status_label.text == "%s adoeceu: abra a ficha e escolha Cuidar" % name, "sick",
			director.status_label.text)
	core.event.emit("near_death", 0)
	ok = _check(director.status_label.text == "%s está à beira da morte: precisa de cuidado já" % name, "near death",
			director.status_label.text) and ok
	core.lost.emit(0, "digitama", true)
	ok = _check(director.status_label.text == "%s ficou sem cuidado e voltou a ser um ovo" % name, "neglected",
			director.status_label.text) and ok
	farm.free()
	return ok
