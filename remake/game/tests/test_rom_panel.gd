extends RefCounted
## RomPanel and RomCache.use_rom, the first use (docs/desenho-remake-pacote-linux.md). The files are made up, except in
## the last test, which takes the developer's ROM when there is one. The player's cache and path are never touched.

const ROOT := "user://test_rom_panel"

var _env := OS.get_environment("DWC_ROM")
var _cache := RomCache.cache_dir
var _file := RomCache.rom_file
var _unzipped := RomCache.unzipped


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("rom: %s" % [what])
	return ok


func _remove(path: String) -> void:
	if not path.begins_with(ROOT) or not DirAccess.dir_exists_absolute(path):
		return
	for sub in DirAccess.get_directories_at(path):
		_remove(path.path_join(sub))
	for file in DirAccess.get_files_at(path):
		DirAccess.remove_absolute(path.path_join(file))
	DirAccess.remove_absolute(path)


## A computer where the remake never ran: no cache, and a ROM that is nowhere.
func _begin() -> void:
	TranslationServer.set_locale("pt")
	_remove(ROOT)
	DirAccess.make_dir_recursive_absolute(ROOT.path_join("near"))
	RomCache.cache_dir = ROOT.path_join("cache")
	RomCache.rom_file = ROOT.path_join("rom.txt")
	RomCache.unzipped = ROOT.path_join("rom.nds")
	OS.set_environment("DWC_ROM", "/nowhere/game.nds")


func _end() -> void:
	RomCache.cache_dir = _cache
	RomCache.rom_file = _file
	RomCache.unzipped = _unzipped
	RomPanel.beside = ""
	if _env.is_empty():
		OS.unset_environment("DWC_ROM")
	else:
		OS.set_environment("DWC_ROM", _env)
	_remove(ROOT)


func _write(name: String, text: String) -> String:
	var file := FileAccess.open(ROOT.path_join(name), FileAccess.WRITE)
	file.store_string(text)
	file.close()
	return ROOT.path_join(name)


func _panel() -> RomPanel:
	var panel: RomPanel = load("res://ui/rom_panel.tscn").instantiate()
	_tree().root.add_child(panel)
	await _tree().process_frame
	return panel


func _until(what: Callable) -> bool:
	for i in 1500:
		if what.call():
			return true
		await _tree().create_timer(0.02).timeout
	return false


func test_the_title_asks_first() -> bool:
	_begin()
	var title: Title = load("res://scenes/title.tscn").instantiate()
	var root := Title.save_dir
	Title.save_dir = ROOT.path_join("save")
	_tree().root.add_child(title)
	await _tree().process_frame
	title.get_node("%NewGame").pressed.emit()
	await _tree().process_frame
	var panel: RomPanel = title.get_node("%Rom")
	var ok := _check(RomCache.needs_rom() and panel.visible and panel.shown()["choose"], panel.shown())
	panel.close()
	ok = _check(not panel.visible and (title.get_node("%NewGame") as Button).has_focus(), "back") and ok
	title.free()
	Title.save_dir = root
	_end()
	return ok


func test_files_that_do_not_serve() -> bool:
	_begin()
	var zip := ZIPPacker.new()
	zip.open(ROOT.path_join("no.zip"))
	zip.start_file("readme.txt")
	zip.write_file("x".to_utf8_buffer())
	zip.close_file()
	zip.close()
	var ok := _check(RomCache.use_rom(ROOT.path_join("gone.nds")) == "not_found", "gone")
	if FileAccess.file_exists(RomCache.extract_path()):
		ok = _check(RomCache.use_rom(ROOT.path_join("no.zip")) == "zip", "zip") and ok
		ok = _check(RomCache.use_rom(_write("bad.zip", "not a zip")) == "zip", "bad zip") and ok
		var panel := await _panel()
		panel.open()
		panel.use(_write("other.nds", "x".repeat(0x4000)))
		ok = _check(not panel.shown()["back"], "checking") and ok
		ok = await _until(func() -> bool: return panel.shown()["choose"]) and ok
		var text: String = panel.shown()["text"]
		ok = _check(text.begins_with(tr("ROM_WRONG")), text) and ok
		ok = _check(not FileAccess.file_exists(RomCache.rom_file) and RomCache.needs_rom(), "kept") and ok
		panel.free()
	_end()
	return ok


## With the developer's ROM: beside the game it is taken alone, the bar moves, Play now goes on, and later the
## path is known.
func test_the_first_use() -> Variant:
	var rom := RomCache.rom_path()
	if not RomCache.can_extract():
		return "skip: " + RomCache.last_error
	_begin()
	OS.unset_environment("DWC_ROM")  # it would win over the chosen file
	DirAccess.open(ROOT).create_link(rom, ROOT.path_join("near/game.nds"))
	RomPanel.beside = ROOT.path_join("near")
	var panel := await _panel()
	var ended := []
	panel.done.connect(func() -> void: ended.append(true))
	panel.open()
	var ok := _check(await _until(func() -> bool: return panel.shown()["play"]), panel.shown())
	ok = _check(await _until(func() -> bool: return panel.shown()["bar"] > 0.0), panel.shown()) and ok
	panel.get_node("%Play").pressed.emit()
	ok = _check(await _until(func() -> bool: return not ended.is_empty()), "play") and ok
	ok = _check(not RomCache.needs_rom() and RomCache.rom_path().ends_with("near/game.nds"), RomCache.rom_path()) and ok
	var missing := RomCache.missing_sets().size()
	ok = _check(missing > 0 and missing < 224 and RomCache.audio_ready(), missing) and ok
	panel.free()
	_end()
	return ok


## No name is a command to a shell: each of these is only a file's.
func test_names_with_marks() -> Variant:
	var rom := RomCache.rom_path()
	if not RomCache.can_extract():
		return "skip: " + RomCache.last_error
	_begin()
	var ok := true
	var sign := ProjectSettings.globalize_path(ROOT.path_join("sign"))
	for name: String in ['a"b.nds', "a$(echo b).nds", "a`echo b`.nds", "é o jogo's.nds"]:
		DirAccess.open(ROOT).create_link(rom, ROOT.path_join(name))
		ok = _check(RomCache.use_rom(ROOT.path_join(name)) == "", [name, RomCache.last_error]) and ok
	# a command that would leave a file behind
	OS.set_environment("ROM_SIGN", sign)
	DirAccess.open(ROOT).create_link(rom, ROOT.path_join("x$(touch $ROM_SIGN).nds"))
	ok = _check(RomCache.use_rom(ROOT.path_join("x$(touch $ROM_SIGN).nds")) == "", RomCache.last_error) and ok
	ok = _check(not FileAccess.file_exists(sign), "a command ran") and ok
	OS.unset_environment("ROM_SIGN")
	_end()
	return ok


func test_paths_and_zips() -> bool:
	var ok := _check(RomCache.absolute("game.nds").begins_with("/") and RomCache.absolute("/a/b.nds") == "/a/b.nds" and
		RomCache.absolute("user://b.nds").begins_with("/"), RomCache.absolute("game.nds"))
	ok = _check(RomCache.game_in(PackedStringArray(["__MACOSX/._Game.nds", "d/Game.NDS", "d/._x.nds", "a.txt"])) == "d/Game.NDS", "mac") and ok
	return _check(RomCache.game_in(PackedStringArray(["a.nds", "b.nds"])) == "", "two") and ok


## The tables are there but the ROM went away before all the sprites were out: it asks, and one can play all the same.
func test_a_rom_that_went_away() -> Variant:
	if not RomCache.can_extract():
		return "skip: " + RomCache.last_error
	_begin()
	OS.unset_environment("DWC_ROM")
	var ok := _check(RomCache.ensure(PackedStringArray(["m007_botamon"])), RomCache.last_error)
	OS.set_environment("DWC_ROM", "/nowhere/game.nds")
	ok = _check(RomCache.needs_rom(), "asks") and ok
	var panel := await _panel()
	var ended := []
	panel.done.connect(func() -> void: ended.append(true))
	panel.open()
	ok = _check(panel.shown()["choose"] and panel.shown()["play"], panel.shown()) and ok
	panel.get_node("%Play").pressed.emit()
	ok = _check(ended.size() == 1, "played") and ok
	# a file chosen after the panel closed does nothing
	panel.close()
	panel.use(_write("late.nds", "x"))
	ok = _check(panel._thread == null and ended.size() == 1, "late") and ok
	panel.free()
	_end()
	return ok


## Asked from the list of saves: the list behind takes no focus, and has it again on Back, on the same slot.
func test_asked_over_the_slots() -> bool:
	_begin()
	var root := Title.save_dir
	Title.save_dir = ROOT.path_join("save")
	var core := FarmCore.new()
	var ok := _check(core.start_new_game(Title.slot_dir(2, Title.save_dir)), "a save")
	core.free()
	var title: Title = load("res://scenes/title.tscn").instantiate()
	_tree().root.add_child(title)
	await _tree().process_frame
	title.get_node("%Load").pressed.emit()
	var slots: SlotsMenu = title.get_node("%Slots")
	var panel: RomPanel = title.get_node("%Rom")
	slots.choose(2)
	for i in 3:
		await _tree().process_frame
	ok = _check(panel.visible and slots.visible, "both") and ok
	for control: Control in panel.find_children("*", "Control", true, false):
		if not control.is_visible_in_tree() or control.get_focus_mode_with_override() != Control.FOCUS_ALL:
			continue
		for side: Side in [SIDE_LEFT, SIDE_TOP, SIDE_RIGHT, SIDE_BOTTOM]:
			var to := control.find_valid_focus_neighbor(side)
			ok = _check(to == null or panel.is_ancestor_of(to), [control.name, side, to]) and ok
	panel.close()
	var owner := _tree().root.gui_get_focus_owner()
	ok = _check(owner != null and slots.is_ancestor_of(owner) and slots._lines[1] == owner, owner) and ok
	title.free()
	Title.save_dir = root
	_end()
	return ok
