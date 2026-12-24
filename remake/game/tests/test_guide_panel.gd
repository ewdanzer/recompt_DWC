extends RefCounted
## GuidePanel: the cards of a species' paths, what they reveal, and walking from stage to stage.

const Growth := preload("res://tests/growth_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _panel(core: FarmCore, species := "") -> GuidePanel:
	var panel: GuidePanel = load("res://ui/guide_panel.tscn").instantiate()
	_tree().root.add_child(panel)
	await _tree().process_frame
	panel.open(core, 0, species)
	return panel


## A farm saved with Holy at `holy` (the save edited by hand: it loads with a warning).
func _core_with_holy(name: String, holy: int) -> FarmCore:
	var dir: String = Files._fresh(name)
	var paths := Growth.write(dir.path_join("layers"))
	var maker := FarmCore.new()
	maker.species_json = paths["species"]
	maker.set_growth_json(paths["evolutions"], paths["facilities"], paths["rules"])
	maker.start(dir)
	maker.save()
	maker.free()
	var text: String = Files._read(dir.path_join("farm.json"))
	Files._write(dir.path_join("farm.json"), text.replace('"holy": 0', '"holy": %d' % holy))
	var core := FarmCore.new()
	core.species_json = paths["species"]
	core.set_growth_json(paths["evolutions"], paths["facilities"], paths["rules"])
	core.start(dir)
	return core


func test_three_cards_on_the_botamon() -> bool:
	TranslationServer.set_locale("pt")
	var core := Growth.core("user://test_guide_panel_three")
	var panel := await _panel(core)
	var cards := panel.cards()
	var ok: bool = panel.title_text() == "Guia de evolução: Botamon" and cards.size() == 3
	ok = ok and cards.all(func(c: Dictionary) -> bool: return c["name"] == "???" and not c["seen"])
	ok = ok and cards.all(func(c: Dictionary) -> bool: return c["picture"] == "silhouette")
	ok = ok and cards[0]["lines"] == ["Sagrado: 0 / ??"] and cards[1]["lines"] == ["Trevas: 0 / ??"]
	ok = ok and cards[2]["chips"].has("padrão") and cards[2]["lines"] == []
	ok = ok and panel.deadline_text().begins_with("Evolui no dia 3 por volta das 07:00")
	if not ok:
		print("guide cards: %s; %s; %s" % [panel.title_text(), cards, panel.deadline_text()])
	panel.free()
	core.free()
	return ok


func test_holy_20_shows_the_value() -> bool:
	TranslationServer.set_locale("pt")
	var core := _core_with_holy("guide_holy", 20)
	var panel := await _panel(core)
	var cards := panel.cards()
	var ok: bool = cards.size() == 3 and cards[0]["lines"] == ["Sagrado: 20 / 20 ✓"]
	if not ok:
		print("guide with Holy 20: %s" % [cards])
	panel.free()
	core.free()
	return ok


func test_rank_on_the_champion() -> bool:
	TranslationServer.set_locale("pt")
	var core := Growth.core("user://test_guide_panel_rank")
	var panel := await _panel(core, "numemon")
	var cards := panel.cards()
	var ok: bool = cards.size() == 1 and cards[0]["chips"].has("Requer rank 2") and panel.deadline_text() == ""
	ok = ok and cards[0]["lines"] == ["Batalhas: 0 / ??"]
	if not ok:
		print("guide from the Rookie: %s" % [cards])
	panel.free()
	core.free()
	return ok


func test_seen_card_opens_the_next_stage_and_back_returns() -> bool:
	TranslationServer.set_locale("pt")
	var core := Growth.core("user://test_guide_panel_walk", 30)
	for i in 20:
		core.advance(12.5)  # it becomes a Koromon (seen)
	var panel := await _panel(core, "botamon")
	var closed := [0]
	panel.closed.connect(func() -> void: closed[0] += 1)
	var cards := panel.cards()
	var ok: bool = cards.size() == 3 and cards[2]["seen"] and cards[2]["name"] == "Koromon"
	ok = ok and cards[2]["chips"].has("percorrido")
	panel.choose(2)
	panel.back()
	ok = ok and cards.size() == 3 and cards[2]["name"] == "Koromon"  # a copy: walking the guide leaves it alone
	cards[0]["name"] = "changed"
	ok = ok and panel.cards()[0]["name"] == "???"
	panel.choose(0)  # Tokomon: not seen, stays
	ok = ok and panel.title_text() == "Guia de evolução: Botamon"
	panel.choose(2)
	ok = ok and panel.title_text() == "Guia de evolução: Koromon" and panel.cards() == []
	ok = ok and panel.empty_text() == "Nenhum caminho conhecido daqui"
	panel.back()
	ok = ok and panel.title_text() == "Guia de evolução: Botamon" and closed[0] == 0
	panel.back()
	ok = ok and not panel.visible and closed[0] == 1
	if not ok:
		print("guide walk: %s %s" % [panel.title_text(), panel.cards()])
	panel.free()
	core.free()
	return ok


## The Botamon with five paths (the most a species of the base layer has): the cards fit on the screen.
func test_five_paths_fit_on_screen() -> bool:
	TranslationServer.set_locale("pt")
	var dir := "user://test_guide_panel_five"
	var paths := Growth.write(dir)
	var species := [Growth._species("digitama", 1, 0, 60, 0, 0), Growth._species("botamon", 14, 1, 1440, 1, 1)]
	var evolutions := []
	var targets := ["koromon", "tokomon", "pagumon", "bukamon", "yokomon"]
	var needs := ["", "holy", "dark", "aquatic", "insect_plant"]
	for i in targets.size():
		species.append(Growth._species(targets[i], 21 + i, 2, 5760, 2, 2, 2))
		var requirements := [] if needs[i].is_empty() else [{"kind": "affinity", "affinity": needs[i], "min": 20}]
		evolutions.append(Growth._path("botamon", targets[i], 10 + i, needs[i].is_empty(), requirements))
	for pair in [["species", {"layer": "base", "format": 1, "extractor": 4, "species": species}],
			["evolutions", {"layer": "base", "format": 2, "extractor": 4, "evolutions": evolutions}]]:
		var f := FileAccess.open(paths[pair[0]], FileAccess.WRITE)
		f.store_string(JSON.stringify(pair[1]))
		f.close()
	var core := FarmCore.new()
	core.species_json = paths["species"]
	core.set_growth_json(paths["evolutions"], paths["facilities"], paths["rules"])
	core.start_new()
	var panel := await _panel(core)
	await _tree().process_frame
	var screen := panel.get_viewport().get_visible_rect()
	var ok: bool = panel.cards().size() == 5 and screen.encloses(panel.panel_rect())
	if not ok:
		print("five cards: %d, panel %s on %s; %s" % [panel.cards().size(), panel.panel_rect(), screen,
				core.last_error()])
	panel.free()
	core.free()
	return ok


## From a Numemon at rank 0 the guide does not promise an evolution: its deadline turns it back into an egg.
func test_rookie_at_rank_0_goes_back_to_an_egg() -> bool:
	TranslationServer.set_locale("pt")
	var core := Growth.core_as(Files._fresh("guide_rookie"), "numemon", 3)
	var panel := await _panel(core)
	var at: Dictionary = core.snapshot()["digimon"][0]["deadline"]
	var minute := int(at["minute_of_day"])
	var expected := "Sem um caminho que possa seguir, volta a ser ovo no dia %d por volta das %02d:%02d" % [
			int(at["day"]), minute / 60, minute % 60]
	var ok: bool = panel.title_text().contains("Numemon") and panel.deadline_text() == expected
	if not ok:
		print("guide of the Rookie: %s / %s" % [panel.title_text(), panel.deadline_text()])
	panel.free()
	core.free()
	return ok
