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


func test_where_it_lives() -> bool:
	TranslationServer.set_locale("pt")
	var ok := true
	for want: Array in [[[], "Não aparece na caça"], [[{"gate": "A", "day": 15, "night": 15}], "Vive em: A"],
			[[{"gate": "A", "day": 15, "night": 0}, {"gate": "B", "day": 0, "night": 8}], "Vive em: A (dia), B (noite: inverno)"],
			[[{"gate": "A", "day": 3, "night": 3}], "Vive em: A (primavera, verão)"],
			[[{"gate": "A", "day": 1, "night": 15}], "Vive em: A (dia: primavera; noite)"]]:
		ok = _check(AlbumPanel.lives_text(want[0]) == want[1], AlbumPanel.lives_text(want[0])) and ok
	var dir := Files._fresh("album_lives")
	var core := Layers.core_as(dir, "koromon", 2)
	core.save()
	var text := Files._read(dir.path_join("farm.json"))
	var at := text.find('"seen": [')
	Files._write(dir.path_join("farm.json"), text.substr(0, at) + '"seen": ["botamon", "koromon", "numemon"]' + text.substr(text.find("]", at) + 1))
	core.start(dir)
	var album := await _album(core)
	var seen := false
	for e: Dictionary in core.album():
		if e["seen"]:
			seen = seen or not (e["lives"] as Array).is_empty()
			ok = _check(album._about(e).ends_with("\n" + AlbumPanel.lives_text(e["lives"]) + AlbumPanel.gift_text(e["gift"])), e) and ok
	ok = _check(seen, "one lives somewhere") and ok
	album.get_parent().free()
	core.free()
	return ok


## A seen one opens its paths on the guide, and Back returns from them; one not seen stays shut.
func test_who_comes_by_letter() -> bool:
	return _check(AlbumPanel.gift_text([]) == "" and AlbumPanel.gift_text(["PANDAMON", "MONZAEMON", "KOROMON"])
		== "\nPresente de quem vence Pandamon, Monzaemon e Koromon numa luta com amigo", AlbumPanel.gift_text(["A", "B", "C"]))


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


func _type(text: String) -> void:
	for letter in text:
		var event := InputEventKey.new()
		event.unicode = letter.unicode_at(0)
		event.keycode = OS.find_keycode_from_string(letter.to_upper())
		event.pressed = true
		_tree().root.push_input(event)
	await _tree().process_frame


func _names(album: AlbumPanel) -> Array:
	return album.shown()["cells"].map(func(c: Dictionary) -> String: return c["name"])


func test_the_selections() -> bool:
	var core := Layers.core_as(Files._fresh("album_filter"), "koromon", 2)
	var album := await _album(core)
	var title: String = album.shown()["title"]
	var filter: Button = album.get_node("%Filter")
	(album.get_node("%Stage") as Button).grab_focus()
	await _press(JOY_BUTTON_DPAD_UP)
	var ok := _check(filter.has_focus() and "todas" in filter.text, filter.text)
	for want: Callable in [func(e: Dictionary) -> bool: return e["seen"],
			func(e: Dictionary) -> bool: return e["seen"] and int(e["taken"]) < int(e["paths"])]:
		await _press(JOY_BUTTON_A)
		var there := core.album().filter(want)
		var stages := {}
		for e: Dictionary in there:
			stages[int(e["stage"])] = true
		ok = _check(not there.is_empty() and album._stages.size() == stages.size(), [filter.text, album._stages]) and ok
		for i in stages.size():
			ok = _check(not album._page.is_empty() and album._page.all(want), filter.text) and ok
			album.turn(1)
	ok = _check(album.shown()["title"] == title, "the title counts them all") and ok
	await _press(JOY_BUTTON_A)
	ok = _check("todas" in filter.text and album._through() == core.album(), [filter.text, _names(album), album._stages]) and ok
	album.get_parent().free()
	core.free()
	return ok


## As the hardware tells it: Input knows what is held, which push_input leaves out.
func _real(event: InputEvent) -> void:
	for pressed in [true, false]:
		var e := event.duplicate()
		e.pressed = pressed
		Input.parse_input_event(e)
		Input.flush_buffered_events()
		await _tree().process_frame


func _pad(button: JoyButton) -> void:
	var event := InputEventJoypadButton.new()
	event.button_index = button
	await _real(event)


func _key(code: Key) -> void:
	var event := InputEventKey.new()
	event.keycode = code
	event.physical_keycode = code
	if code >= KEY_A and code <= KEY_Z:
		event.unicode = code + 32
	await _real(event)


func _write_keys(text: String) -> void:
	for letter in text:
		await _key(OS.find_keycode_from_string(letter.to_upper()))


func test_the_search() -> bool:
	var core := Layers.core_as(Files._fresh("album_search"), "koromon", 2)
	var album := await _album(core)
	var search: LineEdit = album.get_node("%Search")
	(album.get_node("%Filter") as Button).grab_focus()
	await _pad(JOY_BUTTON_DPAD_RIGHT)
	await _pad(JOY_BUTTON_A)
	var ok := _check(search.has_focus() and search.is_editing(), "A begins")
	await _write_keys("mon")
	var known := core.album().filter(func(e: Dictionary) -> bool: return e["seen"])
	ok = _check(search.text == "mon" and _names(album).size() == known.size(), [search.text, _names(album)]) and ok
	ok = _check(not _names(album).has("???") and str(known.size()) in album.shown()["stage"], album.shown()["stage"]) and ok
	await _write_keys("zz")
	ok = _check(_names(album).is_empty() and search.has_focus(), _names(album)) and ok
	await _pad(JOY_BUTTON_B)
	ok = _check(album.visible and search.text.is_empty() and _names(album).has("???"), "cleared") and ok
	await _write_keys("botam")
	await _key(KEY_ENTER)
	ok = _check(album.visible and _names(album) == ["Botamon"] and (album.get_node("%Grid").get_child(0) as Button).has_focus(), _names(album)) and ok
	await _pad(JOY_BUTTON_B)
	await _pad(JOY_BUTTON_B)
	ok = _check(not album.visible, "closed") and ok
	album.get_parent().free()
	core.free()
	return ok


## The arrows bring the focus and the letters write, without a mute or a menu on the way; the mouse does not take it.
func test_the_keyboard_writes_at_once() -> bool:
	var core := Layers.core_as(Files._fresh("album_keys"), "koromon", 2)
	var album := await _album(core)
	var search: LineEdit = album.get_node("%Search")
	var muted := Sound.muted
	(album.get_node("%Filter") as Button).grab_focus()
	await _key(KEY_RIGHT)
	await _write_keys("mo")
	var ok := _check(search.text == "mo" and Sound.muted == muted, [search.text, Sound.muted])
	(album.get_node("%Grid").get_child(0) as Button).mouse_entered.emit()
	ok = _check(search.has_focus() and search.is_editing(), "mouse") and ok
	Sound.muted = muted
	album.get_parent().free()
	core.free()
	return ok


## Cancel on a letter, or on Backspace: in the field each is itself; Escape still clears.
func test_cancel_on_a_key_one_writes_with() -> bool:
	var core := Layers.core_as(Files._fresh("album_cancel"), "koromon", 2)
	var album := await _album(core)
	var search: LineEdit = album.get_node("%Search")
	var ok := true
	for code: Key in [KEY_O, KEY_BACKSPACE]:
		var event := InputEventKey.new()
		event.keycode = code
		ok = _check(Settings.assign("ui_cancel", event) == "", code) and ok
		search.grab_focus()
		search.edit()
		await _write_keys("mo")
		ok = _check(album.visible and search.text == "mo", [code, search.text]) and ok
		await _key(KEY_BACKSPACE)
		ok = _check(search.text == "m", [code, search.text]) and ok
		await _key(KEY_ESCAPE)
		ok = _check(album.visible and search.text.is_empty(), "escape") and ok
	Settings.restore_controls()
	album.get_parent().free()
	core.free()
	return ok


## A Koromon farm that has seen every species the fixture's Database counts.
func _whole(name: String) -> FarmCore:
	var core := Layers.core_as(Files._fresh(name), "koromon", 2)
	var ids: Array = core.album().map(func(e: Dictionary) -> String: return '"%s"' % e["species"])
	core.free()
	return Layers.core_as(Files._fresh(name), "koromon", 2, {'"seen": [': '"seen": [%s, ' % ", ".join(ids)})


func test_a_prize_not_reached_yet() -> bool:
	var core := Layers.core_as(Files._fresh("album_prize_far"), "koromon", 2)
	var album := await _album(core)
	var prize: Button = album.get_node("%Prize")
	var money := int(core.snapshot()["money"])
	var all := core.album().size()
	var ok := _check(core.album_prize() == {"seen": all, "money": 300000, "ready": false}, core.album_prize())
	ok = _check(prize.visible and prize.text == "Prêmio com %d vistos: 300000 bits" % all, prize.text) and ok
	(album.get_node("%Back") as Button).grab_focus()
	await _press(JOY_BUTTON_DPAD_LEFT)
	ok = _check(prize.has_focus(), "left of Back") and ok
	await _press(JOY_BUTTON_A)
	ok = _check(int(core.snapshot()["money"]) == money and prize.visible and album.visible, "nothing given") and ok
	await _press(JOY_BUTTON_DPAD_RIGHT)
	ok = _check((album.get_node("%Back") as Button).has_focus(), "right to Back") and ok
	album.get_parent().free()
	core.free()
	return ok


func test_taking_a_prize() -> bool:
	var core := _whole("album_prize")
	var guide := await _guide(core)
	var open: Button = guide.get_node("%Album")
	var ok := _check(open.text == "Database (prêmio)", open.text)
	open.pressed.emit()
	await _tree().process_frame
	var album: AlbumPanel = guide.get_node("%AlbumPanel")
	var prize: Button = album.get_node("%Prize")
	var money := int(core.snapshot()["money"])
	ok = _check(prize.text == "Receber o prêmio: 300000 bits", prize.text) and ok
	prize.grab_focus()
	await _press(JOY_BUTTON_A)
	ok = _check(int(core.snapshot()["money"]) == money + 300000, core.snapshot()["money"]) and ok
	ok = _check(core.album_prize().is_empty() and not prize.visible, "the last one") and ok
	ok = _check((album.get_node("%Back") as Button).has_focus() and "300000" in album.shown()["hint"], album.shown()["hint"]) and ok
	ok = _check(core.claim_album_prize() == 0, "once") and ok
	await _press(JOY_BUTTON_B)
	ok = _check(open.text == "Database", open.text) and ok
	guide.free()
	core.free()
	return ok


## The Digimon's sheet stays behind the Database, with buttons of its own: left and right never reach them.
func test_the_footer_keeps_the_focus() -> bool:
	var ok := true
	for whole: bool in [false, true]:
		var core := _whole("album_footer") if whole else Layers.core_as(Files._fresh("album_footer"), "koromon", 2)
		if whole:
			core.claim_album_prize()  # no prize left: Back is alone
		var album := await _album(core)
		var back: Button = album.get_node("%Back")
		var prize: Button = album.get_node("%Prize")
		var behind: Array[Button] = []
		for x: float in [0.0, album.get_viewport_rect().size.x - 40.0]:
			var button := Button.new()
			_tree().root.add_child(button)
			button.size = Vector2(40, 40)
			button.global_position = Vector2(x, back.global_position.y)
			behind.append(button)
		await _tree().process_frame
		var first := back if whole else prize
		first.grab_focus()
		await _press(JOY_BUTTON_DPAD_LEFT)
		ok = _check(first.has_focus(), ["left", whole]) and ok
		back.grab_focus()
		await _press(JOY_BUTTON_DPAD_RIGHT)
		ok = _check(back.has_focus(), ["right", whole]) and ok
		for button in behind:
			button.free()
		album.get_parent().free()
		core.free()
	return ok
