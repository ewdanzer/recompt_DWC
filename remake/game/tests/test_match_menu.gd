extends RefCounted
## MatchMenu: today's battles, the team and its strategies, and Fight (docs/plano-remake-batalha.md, task 17), on the
## invented layers of battle_layers.gd.

const Layers := preload("res://tests/battle_layers.gd")
const Hunt := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _koromon(name: String, edits := {}) -> FarmCore:
	return Layers.core_as(Files._fresh("match_" + name), "koromon", 2, edits)


func _menu(core: FarmCore) -> MatchMenu:
	var menu: MatchMenu = load("res://ui/match_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.open(core)
	return menu


func _press(menu: MatchMenu, button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.device = 0
		event.button_index = button
		event.pressed = pressed
		menu.get_viewport().push_input(event)


func _line(menu: MatchMenu, id: String) -> Dictionary:
	for o: Dictionary in menu.shown()["offers"]:
		if o["id"] == id:
			return o
	return {}


func test_the_days_list() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("list")
	var menu := await _menu(core)
	var s := menu.shown()
	var spring := _line(menu, "title_0")
	var ok: bool = menu.visible and s["page"] == "offers" and s["offers"].size() == core.offers().size()
	ok = ok and s["title"] == "Lutas do dia" and spring.get("text", "").begins_with("Spring Cup")
	ok = ok and spring["text"].contains("3 VS 3") and spring["text"].contains("De Baby II a Mega")
	ok = ok and spring["text"].contains("Inscrição: 100 bits") and spring["text"].contains("Prêmio: 1000 bits")
	ok = ok and spring["refusal"] == "" and not spring["won"]
	var focus := menu.get_viewport().gui_get_focus_owner()
	ok = ok and focus is Button and (focus as Button).text == spring["text"]
	if not ok:
		print("match menu: %s, focus %s" % [s, focus])
	menu.free()
	core.free()
	return ok


func test_a_title_won_this_year_is_marked() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("won", {'"titles_won": []': '"titles_won": [{"id": "title_0", "year": 0}]'})
	var menu := await _menu(core)
	var spring := _line(menu, "title_0")
	var ok: bool = spring.get("won", false) and spring["text"].contains("★ Vencido este ano")
	if not ok:
		print("match menu won: %s" % [menu.shown()])
	menu.free()
	core.free()
	return ok


func test_a_closed_title_tells_why() -> bool:
	TranslationServer.set_locale("pt")
	var poor := _koromon("poor", {'"money": 10000': '"money": 0'})
	var menu := await _menu(poor)
	var ok: bool = _line(menu, "title_0").get("refusal", "") == "Bits insuficientes"
	menu.free()
	poor.free()
	var hurt := _koromon("hurt", {'"injured": false': '"injured": true'})
	menu = await _menu(hurt)
	ok = ok and _line(menu, "title_0").get("refusal", "") == "Digimon ferido ou doente"
	menu.free()
	hurt.free()
	var botamon := Layers.core_on(Layers.write(Files._fresh("match_botamon").path_join("layers")))
	botamon.start_new()
	menu = await _menu(botamon)
	ok = ok and _line(menu, "title_0").get("refusal", "") == "De Baby II a Mega"
	if not ok:
		print("match menu refusals: %s" % [menu.shown()])
	menu.free()
	botamon.free()
	return ok


func test_a_team_of_one_in_a_3_vs_3() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("team")
	var menu := await _menu(core)
	menu.choose("title_0")
	var s := menu.shown()
	var ok: bool = s["page"] == "team" and s["team"] == [0] and s["members"] == ["Koromon"]
	ok = ok and s["strategies"] == ["Normal"] and not s["fight_disabled"]
	ok = ok and s["rivals"] == ["Koromon", "Tokomon", "Pagumon"] and s["field"] == "Campo 2"
	if not ok:
		print("match menu team: %s" % [s])
	menu.free()
	core.free()
	return ok


func test_the_strategy_goes_into_the_battle() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("strategy")
	var menu := await _menu(core)
	menu.choose("title_0")
	menu.cycle_strategy(0)
	var ok: bool = menu.shown()["strategies"] == ["Especial"]
	menu.cycle_strategy(0)
	menu.cycle_strategy(0)
	menu.cycle_strategy(0)
	ok = ok and menu.shown()["strategies"] == ["Especial"]  # Normal, Especial, Suporte and round
	var started := []
	menu.battle_started.connect(func(battle: BattleCore, offer: Dictionary) -> void: started.append([battle, offer]))
	menu.get_node("%Fight").pressed.emit()
	ok = ok and started.size() == 1 and not menu.visible and core.paused
	if started.size() == 1:
		var battle: BattleCore = started[0][0]
		ok = ok and started[0][1]["id"] == "title_0" and battle.snapshot()["fighters"][0]["strategy"] == "special"
		core.abandon_battle(battle)
		battle.free()
	menu.free()
	core.free()
	return ok


func test_fight_is_disabled_without_a_valid_team() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("invalid")
	var menu := await _menu(core)
	menu.choose("title_0")
	menu.toggle(0)
	var fight: Button = menu.get_node("%Fight")
	var ok: bool = menu.shown()["team"] == [] and fight.disabled and fight.tooltip_text == "Nenhum Digimon escolhido"
	menu.toggle(0)
	ok = ok and menu.shown()["team"] == [0] and not fight.disabled
	menu.free()
	core.free()
	return ok


## A picks the offer in focus, B goes back to the list and then closes the menu.
func test_controller_navigation() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("pad")
	var menu := await _menu(core)
	var closed := [0]
	menu.closed.connect(func() -> void: closed[0] += 1)
	_press(menu, JOY_BUTTON_A)
	await _tree().process_frame
	var ok: bool = menu.shown()["page"] == "team" and menu.shown()["offer"] == "title_0"
	_press(menu, JOY_BUTTON_B)
	await _tree().process_frame
	ok = ok and menu.shown()["page"] == "offers" and menu.visible and closed[0] == 0
	_press(menu, JOY_BUTTON_B)
	await _tree().process_frame
	ok = ok and not menu.visible and closed[0] == 1
	if not ok:
		print("match menu pad: %s" % [menu.shown()])
	menu.free()
	core.free()
	return ok


func test_replay_last_appears_after_a_battle() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("replay")
	var menu := await _menu(core)
	var ok: bool = not menu.shown()["replay_last"]
	menu.close()
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	battle.skip()
	core.finish_battle(battle)
	battle.free()
	menu.open(core)
	ok = ok and menu.shown()["replay_last"]
	var started := []
	menu.replay_started.connect(func(b: BattleCore) -> void: started.append(b))
	menu.replay_last()
	ok = ok and started.size() == 1 and started[0] != null and started[0].is_replay() and not menu.visible
	if not ok:
		print("replay last: %s %s" % [menu.shown(), started])
	for b in started:
		if b != null:
			b.free()
	menu.free()
	core.free()
	return ok


## docs/plano-remake-campeonato.md, task 7: the event of autumn day 5 in the list, with its rounds and, without the
## classification, why it is closed.
func test_the_event_row() -> bool:
	TranslationServer.set_locale("pt")
	var edits := {'"minutes": 520,': '"minutes": %d,' % ((2 * 8 + 4) * 1440 + 480), '"classification": 0':
		'"classification": 1'}
	var core := _koromon("event_row", edits)
	var menu := await _menu(core)
	var line := _line(menu, "event_qualifiers")
	var ok: bool = String(line.get("text", "")).contains("3 lutas") and line.get("refusal", "x") == ""
	ok = ok and not String(line.get("text", "")).contains("Inscrição")
	menu.free()
	core.free()
	edits.erase('"classification": 0')
	var closed := _koromon("event_row_closed", edits)
	menu = await _menu(closed)
	ok = ok and _line(menu, "event_qualifiers").get("refusal", "") == "Ainda não classificado"
	if not ok:
		print("event row: %s" % [menu.shown()])
	menu.free()
	closed.free()
	return ok


## core_as's Koromon copied to `count` Digimon (hunt_layers.gd): the practice battle's farms (docs/plano-remake-treino.md,
## task 4). The Koromon is of type 0: the fixture's field 1 ("Campo 2") favors it.
func _koromons(name: String, count := 2) -> FarmCore:
	return Hunt.core_with(Files._fresh("match_" + name), count)


func test_the_practice_row() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromons("practice_row")
	var menu := await _menu(core)
	var offers: Array = menu.shown()["offers"]
	var row: Dictionary = offers[offers.size() - 1]
	var ok: bool = row["id"] == "practice" and String(row["text"]).begins_with(tr("MATCH_PRACTICE"))
	ok = ok and row["refusal"] == ""
	menu.free()
	core.free()
	var one := _koromon("practice_one")
	var lone := await _menu(one)
	var only: Dictionary = _line(lone, "practice")
	ok = ok and only.get("refusal", "") == tr("PRACTICE_NO_TEAM")
	if not ok:
		print("practice row: %s / %s" % [row, only])
	lone.free()
	one.free()
	return ok


func test_the_practice_page() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromons("practice_page")
	var menu := await _menu(core)
	menu.choose("practice")
	var fight: Button = menu.get_node("%Fight")
	var s := menu.shown()
	var ok: bool = s["page"] == "practice" and s["blue"] == [0] and s["red"] == [1] and not fight.disabled
	ok = ok and s["teams"] == tr("PRACTICE_TEAMS") % ["Koromon", "Koromon"]
	menu.cycle_team(0)
	s = menu.shown()
	ok = ok and s["blue"] == [] and s["red"] == [0, 1] and fight.disabled
	ok = ok and fight.tooltip_text == tr("PRACTICE_NO_TEAM")
	menu.cycle_team(0)
	ok = ok and menu.shown()["blue"] == [] and menu.shown()["red"] == [1]
	menu.cycle_team(0)
	ok = ok and menu.shown()["blue"] == [0] and menu.shown()["red"] == [1] and not fight.disabled
	if not ok:
		print("practice page: %s" % [menu.shown()])
	menu.free()
	core.free()
	return ok


func test_a_full_team_is_skipped() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromons("practice_full", 5)
	var menu := await _menu(core)
	menu.choose("practice")
	menu.cycle_team(2)
	menu.cycle_team(3)
	menu.cycle_team(4)
	var s := menu.shown()
	var ok: bool = s["blue"] == [0, 2, 3] and s["red"] == [1, 4]
	if not ok:
		print("full team: %s" % [s])
	menu.free()
	core.free()
	return ok


func test_the_field_and_its_marks() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromons("practice_field")
	var menu := await _menu(core)
	menu.choose("practice")
	var ok: bool = menu.shown()["practice_field"] == tr("FIELD_N") % 1 and menu.shown()["marks"] == ["", ""]
	menu.cycle_field()
	ok = ok and menu.shown()["practice_field"] == tr("FIELD_N") % 2 and menu.shown()["marks"] == ["▲", "▲"]
	menu.cycle_field()
	ok = ok and menu.shown()["marks"] == ["▼", "▼"]
	menu.cycle_field()
	ok = ok and menu.shown()["practice_field"] == tr("FIELD_N") % 1
	if not ok:
		print("field: %s" % [menu.shown()])
	menu.free()
	core.free()
	return ok


func test_practice_fight_starts_the_battle() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromons("practice_fight")
	var menu := await _menu(core)
	menu.choose("practice")
	menu.cycle_strategy(0)
	var started := []
	menu.battle_started.connect(func(battle: BattleCore, offer: Dictionary) -> void: started.append([battle, offer]))
	menu.get_node("%Fight").pressed.emit()
	var ok: bool = started.size() == 1 and not menu.visible and core.paused
	if started.size() == 1:
		var battle: BattleCore = started[0][0]
		var fighters: Array = battle.snapshot()["fighters"]
		ok = ok and started[0][1]["id"] == "practice" and fighters.size() == 2
		ok = ok and fighters[0]["strategy"] == "special" and fighters[1]["strategy"] == "normal"
		core.abandon_battle(battle)
		battle.free()
	menu.free()
	core.free()
	return ok


## Down to the practice row and A open its page; A on a team button turns it; B goes back to the list.
func test_practice_controller() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromons("practice_pad")
	var menu := await _menu(core)
	for k in menu.shown()["offers"].size() - 1:
		_press(menu, JOY_BUTTON_DPAD_DOWN)
		await _tree().process_frame
	_press(menu, JOY_BUTTON_A)
	await _tree().process_frame
	var ok: bool = menu.shown()["page"] == "practice"
	_press(menu, JOY_BUTTON_A)
	await _tree().process_frame
	ok = ok and menu.shown()["blue"] == [] and menu.shown()["red"] == [0, 1]
	_press(menu, JOY_BUTTON_B)
	await _tree().process_frame
	ok = ok and menu.shown()["page"] == "offers" and menu.visible
	if not ok:
		print("practice pad: %s" % [menu.shown()])
	menu.free()
	core.free()
	return ok


## Final review: a Baby I put in a team; Fight off with the stage's reason, as the free battle gives it
func test_a_baby_in_a_team_says_why() -> bool:
	TranslationServer.set_locale("pt")
	var dir := Files._fresh("match_practice_baby")
	var made := Hunt.core_with(dir, 3)
	made.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	var at := text.rfind('"species": "koromon"')  # the third Koromon becomes a Botamon
	var stage := text.find('"stage": 2', at)
	text = text.substr(0, stage) + '"stage": 1' + text.substr(stage + '"stage": 2'.length())
	text = text.substr(0, at) + '"species": "botamon"' + text.substr(at + '"species": "koromon"'.length())
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	var core := Hunt.core_on(dir)
	core.start(dir)
	var menu := await _menu(core)
	menu.choose("practice")
	menu.cycle_team(2)  # into Blue
	var fight: Button = menu.get_node("%Fight")
	var ok: bool = core.snapshot()["digimon"][2]["species"] == "botamon" and menu.shown()["blue"] == [0, 2]
	ok = ok and fight.disabled and fight.tooltip_text == tr("OFFER_STAGE_FROM") % tr("STAGE_2")
	if not ok:
		print("baby in a team: %s, tooltip '%s'" % [menu.shown(), fight.tooltip_text])
	menu.free()
	core.free()
	return ok
