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
