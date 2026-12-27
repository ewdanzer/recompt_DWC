extends RefCounted
## AlbumPanel, the Database (docs/desenho-remake-database.md), over the guide: the pages by stage, what is told of a seen
## species and what is not of the others, and the way to the guide and back.

const Layers := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("album: %s" % [what])
	return ok


func _press(button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.button_index = button
		event.pressed = pressed
		_tree().root.push_input(event)
	await _tree().process_frame


## A Koromon farm (stage 2), its guide open.
func _guide(core: FarmCore) -> GuidePanel:
	TranslationServer.set_locale("pt")
	var guide: GuidePanel = load("res://ui/guide_panel.tscn").instantiate()
	_tree().root.add_child(guide)
	await _tree().process_frame
	guide.open(core, 0)
	return guide


func test_the_bridge_keeps_the_unseen_to_itself() -> bool:
	var core := Layers.core_as(Files._fresh("album_bridge"), "koromon", 2)
	var ok := true
	var seen := 0
	for e: Dictionary in core.album():
		ok = _check(int(e["stage"]) > 0 and (e["seen"] or e.size() == 3), e) and ok
		seen += int(e["seen"])
	ok = _check(seen > 0 and seen < core.album().size(), seen) and ok
	core.free()
	return ok


func test_the_pages() -> bool:
	var core := Layers.core_as(Files._fresh("album_pages"), "koromon", 2)
	var guide := await _guide(core)
	var album: AlbumPanel = guide.get_node("%AlbumPanel")
	(guide.get_node("%Album") as Button).pressed.emit()
	await _tree().process_frame
	var list := core.album()
	var known := list.filter(func(e: Dictionary) -> bool: return e["seen"])
	var s := album.shown()
	var ok := _check(s["title"] == "Database: %d de %d vistos" % [known.size(), list.size()], s["title"])
	ok = _check(core.paused and "Baby II" in s["stage"], s["stage"]) and ok
	var names: Array = s["cells"].map(func(c: Dictionary) -> String: return c["name"])
	var page := list.filter(func(e: Dictionary) -> bool: return int(e["stage"]) == 2)
	ok = _check(names.size() == page.size(), names) and ok
	for i in page.size():
		var name: String = GrowthText.display_name(page[i]["name"]) if page[i]["seen"] else "???"
		ok = _check(names[i] == name, [names[i], name]) and ok
	(album.get_node("%Stage") as Button).grab_focus()
	await _press(JOY_BUTTON_DPAD_LEFT)
	ok = _check("Baby I:" in album.shown()["stage"], album.shown()["stage"]) and ok
	await _press(JOY_BUTTON_DPAD_LEFT)
	await _press(JOY_BUTTON_DPAD_RIGHT)
	ok = _check("Baby I:" in album.shown()["stage"], "round") and ok
	await _press(JOY_BUTTON_DPAD_DOWN)
	ok = _check((album.get_node("%Grid").get_child(0) as Button).has_focus() and not album.shown()["detail"].is_empty(), album.shown()) and ok
	await _press(JOY_BUTTON_B)
	ok = _check(not album.visible and guide.visible and not core.paused and (guide.get_node("%Album") as Button).has_focus(), "back") and ok
	guide.free()
	core.free()
	return ok


## A seen one opens its paths on the guide, and Back returns from them; one not seen stays shut.
func test_choosing() -> bool:
	var core := Layers.core_as(Files._fresh("album_choose"), "koromon", 2)
	var guide := await _guide(core)
	var album: AlbumPanel = guide.get_node("%AlbumPanel")
	var before := guide.title_text()
	var ok := true
	var list := core.album()
	for want in [false, true]:
		(guide.get_node("%Album") as Button).pressed.emit()
		var at := -1
		for i in list.size():
			if list[i]["seen"] == want and list[i]["species"] != "koromon":
				at = i
		while not album._page.any(func(e: Dictionary) -> bool: return e["species"] == list[at]["species"]):
			album.turn(1)
		for i in album._page.size():
			if album._page[i]["species"] == list[at]["species"]:
				(album.get_node("%Grid").get_child(i) as Button).grab_focus()
		ok = _check(album.shown()["detail"].begins_with(GrowthText.display_name(list[at]["name"]) if want else "???"), album.shown()["detail"]) and ok
		await _press(JOY_BUTTON_A)
		ok = _check(album.visible != want, want) and ok
		if not want:
			album.close()
	ok = _check(guide.title_text() != before and not core.paused, guide.title_text()) and ok
	await _press(JOY_BUTTON_B)
	ok = _check(guide.visible and guide.title_text() == before, "back to the first") and ok
	guide.free()
	core.free()
	return ok


## The guide of `core`'s farm with the album open on its page of stage 2.
func _album(core: FarmCore) -> AlbumPanel:
	var guide := await _guide(core)
	(guide.get_node("%Album") as Button).pressed.emit()
	await _tree().process_frame
	return guide.get_node("%AlbumPanel")


func _cell_of(album: AlbumPanel, seen: bool) -> Button:
	for i in album._page.size():
		if album._page[i]["seen"] == seen:
			return album.get_node("%Grid").get_child(i)
	return null


func test_the_mouse_reads_a_cell() -> bool:
	var core := Layers.core_as(Files._fresh("album_mouse"), "koromon", 2)
	var album := await _album(core)
	album.turn(-1)  # the Botamon it was
	(album.get_node("%Back") as Button).grab_focus()
	var ok := _check("guia" in album.shown()["hint"], album.shown()["hint"])
	_cell_of(album, true).mouse_entered.emit()
	ok = _check(_cell_of(album, true).has_focus() and not album.shown()["detail"].is_empty(), album.shown()["detail"]) and ok
	album.get_parent().free()
	core.free()
	return ok


## A picture that was not there yet (the farm extracts it as it goes) is looked for again on the next visit.
func test_a_missing_picture_is_asked_again() -> bool:
	var core := Layers.core_as(Files._fresh("album_picture"), "koromon", 2)
	var cache := RomCache.cache_dir
	RomCache.cache_dir = "user://test_no_cache"
	var album := await _album(core)
	album.turn(-1)  # the Botamon it was
	for i in 20:
		await _tree().process_frame
	var ok := _check(album._waiting.is_empty() and album._pictures.has("botamon"), "read")
	album.close()
	album.open(core, "botamon")
	ok = _check(not album._waiting.is_empty(), "again") and ok
	RomCache.cache_dir = cache
	album.get_parent().free()
	core.free()
	return ok


func test_the_panel_holds_still() -> bool:
	var core := Layers.core_as(Files._fresh("album_still"), "koromon", 2)
	var album := await _album(core)
	var panel: Control = album.get_node("%Panel")
	(album.get_node("%Stage") as Button).grab_focus()
	for i in 3:
		await _tree().process_frame
	var before := panel.get_global_rect()
	(album.get_node("%Detail") as Label).text = "Família: Inseto/Planta · ".repeat(6)  # two lines
	for i in 3:
		await _tree().process_frame
	var ok := _check(panel.get_global_rect() == before, [before, panel.get_global_rect()])
	# a turned page starts at its top
	var scroll: ScrollContainer = album.get_node("%Grid").get_parent()
	(album.get_node("%Grid") as Control).custom_minimum_size.y = 2000
	await _tree().process_frame
	await _tree().process_frame
	scroll.scroll_vertical = 300
	ok = _check(scroll.scroll_vertical == 300, "scrolled") and ok
	album.turn(1)
	ok = _check(scroll.scroll_vertical == 0, scroll.scroll_vertical) and ok
	album.get_parent().free()
	core.free()
	return ok


## However many were chosen on the album, one Back is enough to the guide's first species; and a species without paths
## leaves no way up to cards that are gone.
func test_the_way_back_stays_short() -> bool:
	var core := Layers.core_as(Files._fresh("album_back"), "koromon", 2)
	var guide := await _guide(core)
	var album: AlbumPanel = guide.get_node("%AlbumPanel")
	var before := guide.title_text()
	for species in ["botamon", "monzaemon", "botamon", "monzaemon"]:
		album.chosen.emit(species)
	var ok := _check(guide.cards().is_empty(), guide.cards())
	for name in ["%Back", "%Album", "%Fusions"]:
		ok = _check((guide.get_node(name) as Button).focus_neighbor_top.is_empty(), name) and ok
	guide.back()
	ok = _check(guide.visible and guide.title_text() == before, guide.title_text()) and ok
	guide.free()
	core.free()
	return ok
