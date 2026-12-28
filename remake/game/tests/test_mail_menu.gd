extends RefCounted
## MailMenu and the farm's side of it (docs/plano-remake-cartas.md, task 5), on the invented layers of mail_layers.gd.

const Layers := preload("res://tests/mail_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _core(name: String, count: int, letters: Array, edits := {}) -> FarmCore:
	TranslationServer.set_locale("pt")
	return Layers.core_with(Files._fresh("mailmenu_" + name), count, letters, edits)


func _menu(core: FarmCore) -> MailMenu:
	var menu: MailMenu = load("res://ui/mail_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.open(core)
	return menu


func _press(node: Node, button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.button_index = button
		event.pressed = pressed
		node.get_viewport().push_input(event)
	await _tree().process_frame


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("mail menu: %s" % [what])
	return ok


func test_reading_and_closing() -> bool:
	var core := _core("read", 1, [Layers.TIP, Layers.GIFT, {"record": 85, "minutes": 61, "read": false}])
	var menu := await _menu(core)
	var s := menu.shown()
	var ok := _check(core.paused and s["rows"] == ["Elder\nRestam 5 h 00 min", "Elder · nova\nRestam 3 h 20 min",
		"Info · nova\nRestam 1 h 01 min"] and s["sender"] == "Elder" and s["text"] == "Letter 3" and
		s["accept"] == "Certo" and s["refuse"] == "", s)
	await _press(menu, JOY_BUTTON_DPAD_DOWN)
	s = menu.shown()
	ok = _check(s["selected"] == 1 and s["text"] == "Letter 185: Koromon found 10" and s["accept"] == "Receber" and
		s["brings"] == "Vem com a carta: 10 bits", s) and ok
	await _press(menu, JOY_BUTTON_DPAD_DOWN)
	ok = _check((menu.shown()["text"] as String).begins_with("Um Digimon se feriu"), menu.shown()) and ok
	await _press(menu, JOY_BUTTON_B)
	# the plain ones read are gone, the money waits
	ok = _check(not menu.visible and not core.paused and core.mail().size() == 1 and
		core.mail()[0]["record"] == 185, core.mail()) and ok
	menu.open(core)
	await _press(menu, JOY_BUTTON_A)
	ok = _check(core.mail().size() == 1, "A goes to the button first") and ok
	await _press(menu, JOY_BUTTON_A)
	s = menu.shown()
	ok = _check(core.mail() == [] and s["message"] == "Você recebeu 10 bits" and s["accept"] == "" and
		s["text"] == "Nenhuma carta agora.", s) and ok
	await _press(menu, JOY_BUTTON_A)  # the focus is on Back
	ok = _check(not menu.visible, "closed") and ok
	menu.free()
	core.free()
	return ok


func test_closing_keeps_the_unread() -> bool:
	var core := _core("unread", 1, [Layers.TIP, {"record": 6, "minutes": 9, "read": false}])
	var menu := await _menu(core)
	menu.close()
	var ok := _check(core.mail().size() == 1 and core.mail()[0]["record"] == 6, core.mail())
	menu.open(core)
	menu.accept()
	ok = _check(core.mail() == [], "Certo takes it") and ok
	menu.free()
	core.free()
	return ok


func test_selling() -> bool:
	var core := _core("sell", 3, [Layers.OFFER, Layers.OFFER.merged({"digimon": 2, "price": 800}, true)])
	var menu := await _menu(core)
	var left := []
	menu.sold.connect(func(i: int) -> void: left.append(i))
	var gone := []
	core.left.connect(func(i: int) -> void: gone.append(i))
	var s := menu.shown()
	var ok := _check(s["accept"] == "Vender por 900 bits" and s["refuse"] == "Recusar" and
		s["brings"] == "Quer comprar: Koromon (Digimon 2 da fazenda). Vendido, não volta.", s)
	await _press(menu, JOY_BUTTON_A)
	ok = _check(core.snapshot()["digimon"].size() == 3, "not on the first A") and ok
	await _press(menu, JOY_BUTTON_A)
	s = menu.shown()
	ok = _check(core.snapshot()["digimon"].size() == 2 and s["message"] == "Koromon vendido por 900 bits" and
		s["accept"] == "Vender por 800 bits", s) and ok
	menu.refuse()
	ok = _check(core.mail() == [] and core.snapshot()["digimon"].size() == 2, "refused") and ok
	ok = _check(left == [int(Layers.OFFER["digimon"])], ["who left", left]) and ok
	ok = _check(gone == left, ["the core told", gone]) and ok
	menu.free()
	core.free()
	var alone := _core("alone", 1, [Layers.OFFER.merged({"digimon": 0}, true)])
	menu = await _menu(alone)
	menu.accept()
	ok = _check(menu.shown()["message"] == "É o seu único Digimon" and alone.mail().size() == 1, menu.shown()) and ok
	menu.free()
	alone.free()
	return ok


## A famous team's Digimon (docs/desenho-remake-cartas.md, "Presente por vencer um time famoso").
func test_a_digimon_by_letter() -> bool:
	var core := _core("gift", 1, [Layers.DIGIMON])
	var ok := _check(core.mail_due() == 0, "it opens by itself")
	var menu := await _menu(core)
	var s := menu.shown()
	ok = _check(s["accept"] == "Receber" and s["refuse"] == "Recusar" and s["brings"] == "Vem com a carta: Tokomon" and
		s["time"] == "Espera a sua resposta", s) and ok
	menu.close()
	ok = _check(core.mail().size() == 1, "closing does not throw it away") and ok
	menu.open(core, 0)
	menu.accept()
	var farm: Array = core.snapshot()["digimon"]
	ok = _check(farm.size() == 2 and farm[1]["species"] == "tokomon" and core.mail().is_empty() and
		menu.shown()["message"] == "Tokomon agora mora na fazenda", [farm.size(), menu.shown()]) and ok
	menu.free()
	core.free()
	# no room: the letter waits for some
	var full := _core("gift_full", 12, [Layers.DIGIMON])
	menu = await _menu(full)
	menu.accept()
	ok = _check(full.snapshot()["digimon"].size() == 12 and full.mail().size() == 1 and
		menu.shown()["message"] == "Tokomon não cabe na fazenda: abra lugar e volte a esta carta", menu.shown()) and ok
	menu.free()
	full.free()
	return ok


func test_challenge_to_the_team() -> bool:
	var core := _core("team", 2, [Layers.CHALLENGE])
	var menu := await _menu(core)
	var got := []
	menu.challenge_accepted.connect(func(o: Dictionary) -> void: got.append(o))
	var ok := _check(menu.shown()["brings"] == "Ann's Three · 3 VS 2 · Prêmio: 300 bits" and
		menu.shown()["accept"] == "Escolher o time", menu.shown())
	menu.accept()
	ok = _check(not menu.visible and got.size() == 1 and not core.paused, got) and ok
	var match_menu: MatchMenu = load("res://ui/match_menu.tscn").instantiate()
	_tree().root.add_child(match_menu)
	match_menu.open_challenge(core, got[0])
	var s := match_menu.shown()
	ok = _check(core.paused and s["page"] == "team" and s["title"] == "Ann's Three" and s["team"] == [0, 1] and
		s["rivals"].size() == 2 and not s["fight_disabled"], s) and ok
	await _press(match_menu, JOY_BUTTON_B)
	ok = _check(not match_menu.visible and not core.paused and core.mail().size() == 1, "back keeps the letter") and ok
	match_menu.open(core)  # and the day's list is the usual one
	ok = _check(match_menu.shown()["page"] == "offers" and match_menu.shown()["offers"].size() > 1, "list") and ok
	match_menu.close()
	ok = _check(not core.paused, "the list never paused") and ok
	var started := []
	match_menu.battle_started.connect(func(b: BattleCore, o: Dictionary) -> void: started.append([b, o]))
	match_menu.open_challenge(core, got[0])
	match_menu.fight()
	ok = _check(started.size() == 1 and started[0][1]["id"] == "challenge_101" and core.paused, started) and ok
	core.finish_battle(started[0][0])
	ok = _check(not core.paused, "the farm goes on") and ok
	started[0][0].free()
	match_menu.free()
	menu.free()
	core.free()
	return ok


func test_the_farm_and_the_president() -> bool:
	TranslationServer.set_locale("pt")
	var dir := Files._fresh("mailmenu_farm")
	Layers.core_with(dir, 1, [Layers.TIP], {'"classification": 0': '"classification": 3'}).free()
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "core"
	farm.save_dir = dir
	var core: FarmCore = farm.get_node("FarmCore")
	var layers := dir.path_join("layers")
	core.species_json = layers.path_join("species.json")
	core.set_battle_json(layers.path_join("battle.json"), layers.path_join("titles.json"))
	core.set_letters_json(layers.path_join("letters.json"))
	core.minutes_per_second = 0.0
	_tree().root.add_child(farm)
	await _tree().process_frame
	var button: Button = farm.get_node("Hud/MailButton")
	var menu: MailMenu = farm.get_node("Hud/MailMenu")
	var ok := _check(button.visible and button.text == "Cartas (1)" and not menu.visible, button.text)
	await _press(farm, JOY_BUTTON_LEFT_SHOULDER)
	ok = _check(menu.visible, "opened with the shoulder") and ok
	farm.open_shop()
	ok = _check(not (farm.get_node("Hud/ShopMenu") as Control).visible, "one at a time") and ok
	core.paused = false
	core.minutes_per_second = 1.0
	core.advance(1.0)  # the President's arrives; it waits for the menu to close
	core.minutes_per_second = 0.0
	core.paused = true
	menu.close()
	await _tree().process_frame
	await _tree().process_frame
	ok = _check(menu.visible and menu.shown()["sender"] == "Boss" and menu.shown()["time"] == "Espera a sua resposta",
		menu.shown()) and ok
	menu.close()
	await _tree().process_frame
	await _tree().process_frame
	ok = _check(not menu.visible and core.mail().any(func(l: Dictionary) -> bool: return l["record"] == 173),
		"opens once and stays in the box") and ok
	farm.free()
	return ok
