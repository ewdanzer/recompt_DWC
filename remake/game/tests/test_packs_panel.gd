extends RefCounted
## The packs' menu (docs/desenho-remake-menu-pacotes.md): the order and what is off, a .zip installed, and the panel in
## the options. Every pack is made here, in user://test_packs_<name>/.

const Packs := preload("res://tests/test_art_packs.gd")

var _help := Packs.new()


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("packs: %s" % [what])
	return ok


func _press(action: String) -> void:
	for down in [true, false]:
		var event := InputEventAction.new()
		event.action = action
		event.pressed = down
		_tree().root.push_input(event)
	await _tree().process_frame


func _folders(packs: ArtPacks) -> Array:
	return packs.packs.map(func(p: Dictionary) -> String: return p["folder"])


func _scanned() -> ArtPacks:
	var packs := ArtPacks.new()
	packs.scan()
	return packs


func test_the_order_and_what_is_off() -> bool:
	var dir := _help._fresh("menu_order")
	for folder: String in ["a", "b", "c"]:
		_help._write_manifest(folder, ["botamon"])
	var ok := _check(_folders(_scanned()) == ["a", "b", "c"], "by name")
	ok = _check(ArtPacks.move("c", -1) and ArtPacks.move("c", -1) and not ArtPacks.move("c", -1), "move") and ok
	ok = _check(ArtPacks.set_on("a", false), "off") and ok
	_help._write_manifest("aa_new", ["botamon"])
	var packs := _scanned()
	ok = _check(_folders(packs) == ["c", "b", "aa_new"], _folders(packs)) and ok
	ok = _check(packs.found.map(func(p: Dictionary) -> String: return p["folder"]) == ["c", "a", "b", "aa_new"], packs.found) and ok
	ArtPacks.set_on("a", true)
	ok = _check(_folders(_scanned()) == ["c", "a", "b", "aa_new"], "on again") and ok
	for strange: String in ["[]", "{", '{"order": 3, "off": [1, null]}', '{"order": ["../x", "b"]}']:
		_help._write_text(ArtPacks.packs_dir.path_join(".packs.json"), strange)
		ok = _check(_scanned().packs.size() == 4, strange) and ok
	return _help._done(dir, ok)


func test_a_broken_pack_that_is_off_says_nothing() -> bool:
	var dir := _help._fresh("menu_broken")
	_help._write_text(ArtPacks.packs_dir.path_join("bad/pack.json"), "{")
	var ok := _check(_scanned().problems.size() == 1 and _scanned().found[0].has("error"), "on")
	ArtPacks.set_on("bad", false)
	ok = _check(_scanned().problems.is_empty() and _scanned().found.size() == 1, "off") and ok
	return _help._done(dir, ok)


## A .zip at `dir`/`name` with `files`: name -> bytes.
func _zip(dir: String, name: String, files: Dictionary) -> String:
	var zip := ZIPPacker.new()
	zip.open(dir.path_join(name))
	for file: String in files:
		zip.start_file(file)
		zip.write_file(files[file])
		zip.close_file()
	zip.close()
	return dir.path_join(name)


func _manifest(species: String) -> PackedByteArray:
	return ('{"format": 1, "name": "Zip", "version": "1", "author": "T", "license": "CC0-1.0", "species": ["%s"]}' % species).to_utf8_buffer()


## A pack with all it lists.
func _whole(species: String) -> Dictionary:
	return {"pack.json": _manifest(species), "species/%s/albedo.png" % species: _help._sheet(2, 1, Color.RED).save_png_to_buffer(),
		"species/%s/anim.json" % species: _help._anim_text(2, 1).to_utf8_buffer()}


func _installed(panel: PacksPanel) -> bool:
	for i in 500:
		if not panel.busy():
			return true
		await _tree().process_frame
	return false


func test_a_zip_is_installed() -> bool:
	var dir := _help._fresh("menu_zip")
	var png := _help._sheet(2, 1, Color.RED).save_png_to_buffer()
	var anim := _help._anim_text(2, 1).to_utf8_buffer()
	var inside := {"soft/pack.json": _manifest("botamon"), "soft/species/botamon/albedo.png": png,
		"soft/species/botamon/anim.json": anim, "soft/species/botamon/normal.png": png, "soft/species/botamon/other.png": png, "soft/run.gd": png, "../out.txt": png, "__MACOSX/soft/._pack.json": png}
	var ok := _check(ArtPacks.install(_zip(dir, "x.zip", inside)) == "", "folder")
	var packs := _scanned()
	ok = _check(_folders(packs) == ["soft"] and packs.from_packs("botamon").get("source") == "pack", packs.problems) and ok
	ok = _check(not FileAccess.file_exists(ArtPacks.packs_dir.path_join("soft/run.gd")) and
			not FileAccess.file_exists(ArtPacks.packs_dir.path_join("soft/species/botamon/other.png")) and
			not FileAccess.file_exists(dir.path_join("out.txt")), "only what it lists") and ok
	ok = _check((packs.from_packs("botamon")["textures"] as ArtPacks.Textures).relief != null, "with its relief") and ok
	ok = _check(ArtPacks.install(_zip(dir, "x.zip", inside)) == "exists", "again") and ok
	ok = _check(ArtPacks.install(_zip(dir, "..my pack.zip", _whole("koromon"))) == "", "root") and ok
	ok = _check(_folders(_scanned()) == ["my pack", "soft"], _folders(_scanned())) and ok
	ok = _check(not DirAccess.dir_exists_absolute(ArtPacks.packs_dir.path_join(".installing")), "nothing left") and ok
	return _help._done(dir, ok)


func test_zips_that_do_not_serve() -> bool:
	var dir := _help._fresh("menu_bad_zip")
	_help._write_text(dir.path_join("text.zip"), "not a zip")
	var ok := _check(ArtPacks.install(dir.path_join("gone.zip")) == "not_pack" and ArtPacks.install(dir.path_join("text.zip")) == "not_pack", "no zip")
	ok = _check(ArtPacks.install(_zip(dir, "two.zip", {"a/pack.json": _manifest("a"), "b/pack.json": _manifest("b")})) == "not_pack", "two") and ok
	ok = _check(ArtPacks.install(_zip(dir, "bad.zip", {"pack.json": "{".to_utf8_buffer()})) == "broken", "json") and ok
	ok = _check(ArtPacks.install(_zip(dir, "id.zip", {"pack.json": _manifest("../../x")})) == "broken", "id") and ok
	var big := PackedByteArray()
	big.resize(ArtPacks.MAX_TEXT_BYTES + 1)
	var files := _whole("botamon")
	files["species/botamon/anim.json"] = big
	ok = _check(ArtPacks.install(_zip(dir, "big.zip", files)) == "large", "large") and ok
	ok = _check(_scanned().found.is_empty(), "nothing in") and ok
	return _help._done(dir, ok)


func test_the_panel_with_a_controller() -> bool:
	TranslationServer.set_locale("pt")
	var dir := _help._fresh("menu_panel")
	_help._write_manifest("a", ["botamon", "koromon"])
	_help._write_manifest("b", ["botamon"])
	var menu: OptionsMenu = load("res://ui/options_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.open()
	menu.get_node("%PacksButton").pressed.emit()
	await _tree().process_frame
	var panel: PacksPanel = menu.get_node("%Packs")
	var ok := _check(panel.visible and panel.shown()["lines"].size() == 2 and "Pack a" in panel.shown()["lines"][0], panel.shown())
	await _press("ui_right")  # down
	ok = _check("Pack b" in panel.shown()["lines"][0] and _folders(_scanned()) == ["b", "a"], panel.shown()) and ok
	await _press("ui_accept")  # the focus went with it
	ok = _check(_folders(_scanned()) == ["b"], panel.shown()) and ok
	await _press("ui_cancel")
	ok = _check(not panel.visible and menu.visible and (menu.get_node("%PacksButton") as Button).has_focus(), "back") and ok
	menu.get_node("%PacksButton").pressed.emit()
	panel.install(_zip(dir, "new.zip", _whole("koromon")))
	ok = _check(await _installed(panel), "ends") and ok
	ok = _check(panel.shown()["lines"].size() == 3 and "Zip" in panel.shown()["hint"], panel.shown()) and ok
	panel.install(dir.path_join("gone.zip"))
	ok = _check(await _installed(panel), "ends") and ok
	ok = _check(panel.shown()["hint"] == tr("PACK_NOT_PACK"), panel.shown()) and ok
	menu.free()
	return _help._done(dir, ok)


func _panel(at_root: Node) -> PacksPanel:
	var panel: PacksPanel = load("res://ui/packs_panel.tscn").instantiate()
	at_root.add_child(panel)
	return panel


func _key(code: Key, echo := false) -> void:
	var event := InputEventKey.new()
	event.keycode = code
	event.physical_keycode = code
	event.pressed = true
	event.echo = echo
	_tree().root.push_input(event)
	await _tree().process_frame


## To the system's trash, asked twice; whatever else is done in between takes the question back.
func test_a_pack_is_removed() -> bool:
	TranslationServer.set_locale("pt")
	var dir := _help._fresh("menu_remove")
	for folder: String in ["a", "b", "c"]:
		_help._write_manifest(folder, ["botamon"])
	ArtPacks.set_on("b", false)
	var system := ArtPacks.trash
	var trashed := []
	ArtPacks.trash = func(path: String) -> Error:
		trashed.append(path)
		return DirAccess.rename_absolute(path, dir.path_join("trash_" + path.get_file()))
	var panel := _panel(_tree().root)
	await _tree().process_frame
	panel.open()
	await _press("ui_down")
	await _key(KEY_DELETE)
	var ok := _check(trashed.is_empty() and "Pack b" in panel.shown()["hint"], panel.shown())
	ok = _check((panel.get_node("%Hint") as Label).modulate != Color.WHITE, "a question stands out") and ok
	await _key(KEY_DELETE, true)  # held down
	ok = _check(trashed.is_empty(), "held") and ok
	await _press("ui_down")
	await _press("ui_up")
	await _key(KEY_DELETE)
	ok = _check(trashed.is_empty(), "asked again after going away") and ok
	await _press("ui_cancel")
	ok = _check(panel.visible and trashed.is_empty() and panel.shown()["hint"] == Settings.say("HINT_PACK_LINE"), "Cancel answers no") and ok
	var pad := InputEventJoypadButton.new()
	pad.button_index = JOY_BUTTON_X
	pad.pressed = true
	for i in 2:
		_tree().root.push_input(pad)
		await _tree().process_frame
	ok = _check(trashed == [ProjectSettings.globalize_path(ArtPacks.packs_dir.path_join("b"))], trashed) and ok
	ok = _check(_folders(_scanned()) == ["a", "c"] and panel.shown()["lines"].size() == 2 and "Pack b" in panel.shown()["hint"], panel.shown()) and ok
	ok = _check(_tree().root.gui_get_focus_owner() == panel._buttons[1], "the next one has the focus") and ok
	ArtPacks.trash = func(_path: String) -> Error: return FAILED
	for i in 2:
		await _key(KEY_DELETE)
	ok = _check(_scanned().found.size() == 2 and panel.shown()["hint"] == tr("PACK_NOT_REMOVED"), panel.shown()) and ok
	ArtPacks.trash = func(path: String) -> Error: return DirAccess.rename_absolute(path, dir.path_join("trash_" + path.get_file()))
	for i in 4:
		await _key(KEY_DELETE)
	ok = _check(_scanned().found.is_empty() and panel.shown()["hint"] == tr("PACKS_NONE"), panel.shown()) and ok
	ok = _check(not ArtPacks.remove("../save") and not ArtPacks.remove(""), "only a pack") and ok
	_help._write_manifest("b", ["botamon"])
	ok = _check(_folders(_scanned()) == ["b"], "put back, it is on") and ok
	ArtPacks.trash = system
	panel.free()
	return _help._done(dir, ok)


func _button(index: JoyButton) -> void:
	var event := InputEventJoypadButton.new()
	event.button_index = index
	event.pressed = true
	_tree().root.push_input(event)
	event = event.duplicate()
	event.pressed = false
	_tree().root.push_input(event)
	await _tree().process_frame


## A player whose Confirm is X turns a pack off with it, and removes with the button that Remove has now.
func test_removing_follows_the_players_buttons() -> bool:
	var dir := _help._fresh("menu_buttons")
	_help._write_manifest("a", ["botamon"])
	var system := ArtPacks.trash
	var trashed := []
	ArtPacks.trash = func(path: String) -> Error:
		trashed.append(path)
		return FAILED
	var x := InputEventJoypadButton.new()
	x.button_index = JOY_BUTTON_X
	x.pressed = true
	var path: String = Settings.settings_path
	Settings.settings_path = ""
	Settings.assign("ui_accept", x)
	var panel := _panel(_tree().root)
	await _tree().process_frame
	panel.open()
	await _button(JOY_BUTTON_X)
	var ok := _check(_folders(_scanned()).is_empty(), "off")
	await _button(JOY_BUTTON_X)
	ok = _check(_folders(_scanned()) == ["a"] and trashed.is_empty(), "and on") and ok
	await _button(JOY_BUTTON_A)  # the two swapped
	await _button(JOY_BUTTON_A)
	ok = _check(trashed.size() == 1, "removed") and ok
	Settings.restore_controls()
	Settings.settings_path = path
	ArtPacks.trash = system
	panel.free()
	return _help._done(dir, ok)


## Far down a list, and with a folder that somebody deleted meanwhile.
func test_the_focus_after_a_removal() -> bool:
	var dir := _help._fresh("menu_far")
	for i in 14:
		_help._write_manifest("p%02d" % i, ["botamon"])
	var system := ArtPacks.trash
	ArtPacks.trash = func(path: String) -> Error: return DirAccess.rename_absolute(path, dir.path_join("trash_" + path.get_file()))
	var panel := _panel(_tree().root)
	await _tree().process_frame
	panel.open()
	await _tree().process_frame
	panel._buttons[10].grab_focus()
	for i in 2:
		await _key(KEY_DELETE)
	for i in 3:
		await _tree().process_frame
	var ok := _check(panel._buttons[10].has_focus() and _inside(panel, panel._buttons[10]), "in view")
	panel._buttons[12].grab_focus()
	DirAccess.rename_absolute(ArtPacks.packs_dir.path_join("p13"), dir.path_join("gone"))
	for i in 2:
		await _key(KEY_DELETE)
	ok = _check(panel._buttons.size() == 12 and panel._buttons[11].has_focus(), "the last one") and ok
	ok = _check(panel.shown()["hint"] != tr("PACK_NOT_REMOVED"), "it is gone") and ok
	ArtPacks.trash = system
	panel.free()
	return _help._done(dir, ok)


func _inside(panel: PacksPanel, line: Control) -> bool:
	return (panel.get_node("%Scroll") as Control).get_global_rect().grow(1).encloses(line.get_global_rect())


## The cross: one click asks, a second one that comes too soon is the same double click.
func test_the_cross_and_a_file_dropped() -> bool:
	var dir := _help._fresh("menu_cross")
	for folder: String in ["a", "b"]:
		_help._write_manifest(folder, ["botamon"])
	var system := ArtPacks.trash
	var trashed := []
	ArtPacks.trash = func(path: String) -> Error:
		trashed.append(path.get_file())
		return FAILED
	var panel := _panel(_tree().root)
	await _tree().process_frame
	panel.open()
	var cross := panel._buttons[1].get_parent().get_child(3) as Button
	cross.pressed.emit()
	cross.pressed.emit()
	var ok := _check(trashed.is_empty() and "Pack b" in panel.shown()["hint"], panel.shown())
	panel._asked_at -= 1000
	cross.pressed.emit()
	ok = _check(trashed == ["b"], trashed) and ok
	cross.pressed.emit()
	panel.install(dir.path_join("gone.zip"))
	ok = _check((panel.get_node("%Hint") as Label).modulate == Color.WHITE and await _installed(panel), "no question any more") and ok
	ArtPacks.trash = system
	panel.free()
	return _help._done(dir, ok)


## The pictures of the pack in focus, on or off, and nothing of the others.
func test_the_art_of_a_pack_is_shown() -> bool:
	var dir := _help._fresh("menu_art")
	var many := []
	for i in 8:
		many.append("mon%d" % i)
	_help._write_manifest("a", many)
	for id: String in many:
		_help._write_art("a", id, 2, 1, Color.RED)
	_help._write_text(ArtPacks.packs_dir.path_join("a/species/mon1/albedo.png"), "not a picture")
	_help._write_manifest("b", ["mon0"])
	_help._write_art("b", "mon0", 2, 1, Color.BLUE)
	_help._write_text(ArtPacks.packs_dir.path_join("c/pack.json"), "{")
	ArtPacks.set_on("b", false)
	var panel := _panel(_tree().root)
	await _tree().process_frame
	panel.open()
	var ok := _check(await _drawn(panel, "a") and panel.pictures().size() == PacksPanel.PICTURES, panel.pictures().size())
	ok = _check(_is(panel.pictures()[0], Color.RED), "red") and ok
	await _press("ui_down")
	ok = _check(await _drawn(panel, "b") and panel.pictures().size() == 1 and _is(panel.pictures()[0], Color.BLUE), "off, and seen") and ok
	await _press("ui_down")
	ok = _check(await _drawn(panel, "c") and panel.pictures().is_empty(), "one that cannot be read") and ok
	await _press("ui_up")
	await _press("ui_up")
	ok = _check(await _drawn(panel, "a") and _is(panel.pictures()[0], Color.RED), "back") and ok
	_help._write_art("a", "mon0", 2, 1, Color.GREEN)
	panel.close()
	panel.open()
	ok = _check(await _drawn(panel, "a") and _is(panel.pictures()[0], Color.GREEN), "read again") and ok
	# another pack in the same folder, put there while the panel is open
	DirAccess.rename_absolute(ArtPacks.packs_dir.path_join("a"), dir.path_join("old"))
	panel.install(_zip(dir, "a.zip", _whole("mon0")))
	ok = _check(await _installed(panel) and await _drawn(panel, "a") and panel.pictures().size() == 1, "the new one's") and ok
	_help._write_manifest("d", ["big"])
	var wide := Image.create_empty(600, 200, false, Image.FORMAT_RGBA8)
	_help._write_text(ArtPacks.packs_dir.path_join("d/species/big/anim.json"), '{"scale_hd": 1, "cells": [{"x": 0, "y": 0, "w": 600, "h": 200, "origin_x": 300, "origin_y": 199}], "animations": [{"frames": [{"cell": 0, "duration": 8}]}]}')
	_help._write_map("d", "big", "albedo.png", wide)
	ok = _check(ArtPacks.pictures(PackReader.read_manifest(_bytes(ArtPacks.packs_dir.path_join("d/pack.json"))).merged({"folder": "d"}), 6,
			func() -> bool: return true)[0].get_size() == Vector2i(192, 64), "made small") and ok
	await _press("ui_down")
	panel.free()  # while it reads
	return _help._done(dir, ok)


func _is(picture: Texture2D, color: Color) -> bool:
	var image := picture.get_image()
	for y in image.get_height():
		for x in image.get_width():
			var c := image.get_pixel(x, y)
			if c.a > 0.5:
				return c.is_equal_approx(color)
	return false


func _drawn(panel: PacksPanel, folder: String) -> bool:
	for i in 500:
		if panel.drawn == folder:
			return true
		await _tree().process_frame
	return false


func _bytes(path: String) -> PackedByteArray:
	return FileAccess.get_file_as_bytes(path)


func _keep(path: String, bytes: PackedByteArray) -> String:
	var file := FileAccess.open(path, FileAccess.WRITE)
	file.store_buffer(bytes)
	file.close()
	return path


## Where the directory of a .zip made here (no comment) begins.
func _directory(zip: PackedByteArray) -> int:
	return zip.decode_u32(zip.size() - 6)


## The relief and the glow are extras: a wrong one stays behind, and the pack comes.
func test_a_zip_with_a_wrong_map() -> bool:
	var dir := _help._fresh("menu_wrong_map")
	var files := _whole("botamon")
	files["species/botamon/normal.png"] = PackedByteArray()
	var ok := _check(ArtPacks.install(_zip(dir, "empty.zip", files)) == "", "empty")
	ok = _check(not FileAccess.file_exists(ArtPacks.packs_dir.path_join("empty/species/botamon/normal.png")), "left behind") and ok
	files["species/botamon/normal.png"] = files["species/botamon/albedo.png"]
	files["species/botamon/emissive.png"] = Crypto.new().generate_random_bytes(500)
	var zip := _bytes(_zip(dir, "torn.zip", files))
	var name_at := zip.hex_encode().find("species/botamon/emissive.png".to_utf8_buffer().hex_encode()) / 2
	zip[name_at + 28 + 40] ^= 0xFF  # inside its data: the sum of the file is not right any more
	var why := ArtPacks.install(_keep(dir.path_join("torn.zip"), zip))
	ok = _check(why == "" and FileAccess.file_exists(ArtPacks.packs_dir.path_join("torn/species/botamon/normal.png")), why) and ok
	return _help._done(dir, ok)


## Its directory says one size to who checks and another to who unpacks: data before the .zip, and two directories.
func test_a_zip_with_two_directories() -> bool:
	var dir := _help._fresh("menu_two_lists")
	var files := _whole("botamon")
	var small := _bytes(_zip(dir, "small.zip", files))
	var big := PackedByteArray()
	big.resize(ArtPacks.MAX_TEXT_BYTES * 3)
	files["species/botamon/anim.json"] = big
	var real := _bytes(_zip(dir, "real.zip", files))
	var list := small.slice(_directory(small), small.size() - 22)
	list.resize(real.size() - 22 - _directory(real))  # as long as the real one
	var ok := _check(ArtPacks.install(_keep(dir.path_join("trick.zip"), small.slice(_directory(small), small.size() - 22) + real)) != "", "before")
	# the end record points at the false list, at the front
	var prefix := list
	var body := real.duplicate()
	body.encode_u32(body.size() - 6, 0)
	ok = _check(ArtPacks.install(_keep(dir.path_join("trick2.zip"), prefix + body)) == "not_pack", "points away") and ok
	ok = _check(ArtPacks.zip_sizes(dir.path_join("trick2.zip")).is_empty(), "sizes") and ok
	ok = _check(_scanned().found.is_empty(), "nothing in") and ok
	return _help._done(dir, ok)


func test_a_damaged_or_incomplete_zip() -> bool:
	var dir := _help._fresh("menu_damaged")
	var files := _whole("botamon")
	files.erase("species/botamon/anim.json")
	var ok := _check(ArtPacks.install(_zip(dir, "less.zip", files)) == "incomplete", "missing file")
	var zip := _bytes(_zip(dir, "bad.zip", _whole("botamon")))
	var name := "species/botamon/anim.json".to_utf8_buffer()
	for at in zip.size() - name.size():
		if zip[at] == name[0] and zip.slice(at, at + name.size()) == name:
			for i in range(at + name.size() + 2, at + name.size() + 40):
				zip[i] = 0xFF  # its packed bytes, after the first name
			break
	ok = _check(ArtPacks.install(_keep(dir.path_join("bad.zip"), zip)) == "incomplete", "damaged") and ok
	ok = _check(_scanned().found.is_empty(), "nothing in") and ok
	return _help._done(dir, ok)


func test_installed_again_it_comes_on() -> bool:
	var dir := _help._fresh("menu_again")
	var zip := _zip(dir, "again.zip", _whole("botamon"))
	var ok := _check(ArtPacks.install(zip) == "", "first")
	ArtPacks.set_on("again", false)
	_help._remove_tree(ArtPacks.packs_dir.path_join("again"))
	ok = _check(ArtPacks.install(zip) == "" and _scanned().found[0]["on"], "on") and ok
	return _help._done(dir, ok)


## What stopped halfway is cleared, but a link in it is only a link.
func test_a_link_in_what_was_left() -> bool:
	var dir := _help._fresh("menu_link")
	_help._write_text(dir.path_join("mine/keep.txt"), "x")
	DirAccess.make_dir_recursive_absolute(ArtPacks.packs_dir.path_join(".installing"))
	DirAccess.open(dir).create_link(ProjectSettings.globalize_path(dir.path_join("mine")), ArtPacks.packs_dir.path_join(".installing/l"))
	var ok := _check(ArtPacks.install(_zip(dir, "x.zip", _whole("botamon"))) == "", "installed")
	ok = _check(FileAccess.file_exists(dir.path_join("mine/keep.txt")), "kept") and ok
	return _help._done(dir, ok)


func test_a_long_list_and_tab() -> bool:
	var dir := _help._fresh("menu_long")
	for i in 30:
		_help._write_manifest("p%02d" % i, ["botamon"])
	var panel: PacksPanel = load("res://ui/packs_panel.tscn").instantiate()
	_tree().root.add_child(panel)
	await _tree().process_frame
	panel.open()
	await _tree().process_frame
	for i in 15:
		await _press("ui_down")
	var ok := true
	for action: String in ["ui_accept", "ui_right"]:
		await _press(action)
		await _tree().process_frame
		await _tree().process_frame
		var line := panel.get_viewport().gui_get_focus_owner()
		var room: Rect2 = (panel.get_node("%Lines").get_parent() as Control).get_global_rect()
		ok = _check(line is Button and room.grow(2).encloses(line.get_global_rect()), [action, room, line.get_global_rect()]) and ok
	var outside := Button.new()
	panel.add_sibling(outside)
	(panel.get_node("%Back") as Button).grab_focus()
	await _press("ui_focus_next")
	ok = _check(panel.is_ancestor_of(panel.get_viewport().gui_get_focus_owner()) and not (panel.get_node("%Back") as Button).has_focus(), "tab") and ok
	outside.free()
	panel.free()
	return _help._done(dir, ok)
