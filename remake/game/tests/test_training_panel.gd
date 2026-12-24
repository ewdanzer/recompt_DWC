extends RefCounted
## TrainingPanel: the facilities that train, the preview of the one in focus, a session, and its refusals.

const Growth := preload("res://tests/growth_layers.gd")
const BattleLayers := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _panel(core: FarmCore) -> TrainingPanel:
	var panel: TrainingPanel = load("res://ui/training_panel.tscn").instantiate()
	_tree().root.add_child(panel)
	await _tree().process_frame
	panel.open(core, 0)
	return panel


func _key(keycode: Key) -> InputEventKey:
	var event := InputEventKey.new()
	event.keycode = keycode
	event.pressed = true
	return event


func test_focus_and_preview() -> bool:
	TranslationServer.set_locale("pt")
	var core := Growth.core("user://test_training_panel_preview")
	var panel := await _panel(core)
	var s := panel.shown()
	var lines: Array = s["preview"]
	var focus := panel.get_viewport().gui_get_focus_owner()
	var ok: bool = panel.visible and s["facilities"] == ["Empty Lot"] and focus is Button and focus.text == "Empty Lot"
	ok = ok and s["title"] == "Treino: Botamon" and lines.size() == 4
	ok = ok and lines[0].begins_with("70 %: Defesa +") and lines[0].contains(" a +") and lines[0].contains(" · Ataque 0")
	ok = ok and lines[1].begins_with("20 %: Inseto/Planta +") and lines[3].begins_with("Custos: Saciedade −1 · HP −")
	ok = ok and lines[3].ends_with("Estresse +1") and not s["accept_disabled"] and s["result"] == ""
	ok = ok and not panel.get_node("%Result").visible
	if not ok:
		print("training panel: %s, focus %s" % [s, focus])
	panel.free()
	core.free()
	return ok


func test_accept_trains_and_shows_the_result() -> bool:
	TranslationServer.set_locale("pt")
	var core := Growth.core("user://test_training_panel_accept")
	var panel := await _panel(core)
	var hp: int = core.snapshot()["digimon"][0]["hp"]
	panel.get_node("%Accept").pressed.emit()
	var s := panel.shown()
	var ok: bool = (s["result"].begins_with("Resultado: ") or s["result"] == "O treino falhou")
	ok = ok and panel.get_node("%Result").visible
	ok = ok and core.snapshot()["digimon"][0]["hp"] < hp and core.snapshot()["digimon"][0]["stress"] == 1
	TranslationServer.set_locale("en")
	panel.open(core, 0)
	ok = ok and panel.shown()["preview"][0].begins_with("70 %: Defense +") and panel.shown()["result"] == "" and not panel.get_node("%Result").visible
	if not ok:
		print("training panel after a session: %s" % [panel.shown()])
	TranslationServer.set_locale("pt")
	panel.free()
	core.free()
	return ok


func test_too_weak_disables_accept_with_the_reason() -> bool:
	TranslationServer.set_locale("pt")
	var core := Growth.core("user://test_training_panel_weak")
	var panel := await _panel(core)
	var accept: Button = panel.get_node("%Accept")
	for i in 10:
		if accept.disabled:
			break
		accept.pressed.emit()
	accept.grab_focus()
	var hint: Label = panel.get_node("%Hint")
	var ok: bool = accept.disabled and accept.tooltip_text == "Fraco demais para treinar: espere o HP voltar"
	ok = ok and hint.text == accept.tooltip_text and core.train(0, "empty_lot")["refusal"] == "too_weak"
	if not ok:
		print("too weak: disabled %s, tooltip %s, hint %s" % [accept.disabled, accept.tooltip_text, hint.text])
	panel.free()
	core.free()
	return ok


# the panel names the Resting refusal (it showed the raw key "resting")
func test_resting_disables_accept_with_the_reason() -> bool:
	TranslationServer.set_locale("pt")
	var core := BattleLayers.core_as(Files._fresh("training_resting"), "koromon", 2, {'"hp": 320,': '"hp": 100,'})
	var ok := core.rest(0) == ""
	var panel := await _panel(core)
	var accept: Button = panel.get_node("%Accept")
	ok = ok and accept.disabled and accept.tooltip_text == "Descansando: acorde-o antes"
	if not ok:
		print("resting accept: disabled %s, tooltip %s" % [accept.disabled, accept.tooltip_text])
	panel.free()
	core.free()
	return ok


func test_back_and_cancel_close() -> bool:
	var core := Growth.core("user://test_training_panel_back")
	var panel := await _panel(core)
	var closed := [0]
	panel.closed.connect(func() -> void: closed[0] += 1)
	panel.get_node("%Back").pressed.emit()
	var ok: bool = not panel.visible and closed[0] == 1
	panel.open(core, 0)
	panel.get_viewport().push_input(_key(KEY_ESCAPE))
	ok = ok and not panel.visible and closed[0] == 2
	panel.free()
	core.free()
	return ok


func test_without_data_says_so() -> bool:
	TranslationServer.set_locale("pt")
	var core := FarmCore.new()
	core.start_new()
	var panel := await _panel(core)
	var s := panel.shown()
	var ok: bool = s["facilities"] == [] and s["accept_disabled"] and s["hint"] == "Ainda sem os dados de crescimento (falta a ROM)"
	if not ok:
		print("no data: %s" % [s])
	panel.free()
	core.free()
	return ok
