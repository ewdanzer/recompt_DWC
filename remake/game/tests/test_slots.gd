extends RefCounted
## The three saves (docs/desenho-remake-conforto.md, "Espaços de save"): slot 1 is the folder of always; Continue opens
## the last saved; Load and New game choose. Own folders, user://test_save_slots_<name>/.

const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


## A save after `hours` of play that says it was written at `saved_at`; the checksum does not match any more, so it loads
## as edited: enough for its place in the list.
func _put(dir: String, slot: int, hours: int, saved_at: String) -> String:
	var text := Files._save_text("slots_making", hours)
	var at := text.find("\"saved_at\"")
	var from := text.find("\"", at + 10) + 1
	text = text.substr(0, from) + saved_at + text.substr(text.find("\"", from))
	var folder := Title.slot_dir(slot, dir)
	DirAccess.make_dir_recursive_absolute(folder)
	Files._write(folder.path_join("farm.json"), text)
	return text


func _title(dir: String) -> Title:
	TranslationServer.set_locale("pt")
	Title.save_dir = dir
	var title: Title = load("res://scenes/title.tscn").instantiate()
	title.open_farm = false
	_tree().root.add_child(title)
	await _tree().process_frame
	return title


func _done(title: Title, dir: String) -> void:
	Title.save_dir = "user://save"
	title.free()
	Files._remove_tree(dir)


func _press(action: String) -> void:
	for down in [true, false]:
		var event := InputEventAction.new()
		event.action = action
		event.pressed = down
		_tree().root.push_input(event)
	await _tree().process_frame


func test_the_first_slot_is_the_save_of_always() -> bool:
	return Title.slot_dir(1, "user://save") == "user://save" and Title.slot_dir(2, "user://save") == "user://save/slot_2" \
			and Title.slot_dir(3, "user://save") == "user://save/slot_3"


func test_continue_opens_the_last_saved() -> bool:
	var dir := Files._fresh("slots_latest")
	var first := _put(dir, 1, 2, "2026-12-01T10:00:00")
	_put(dir, 3, 5, "2026-12-02T09:00:00")
	var title := await _title(dir)
	var ok: bool = title.farm_dir == dir.path_join("slot_3") and title.get_node("%Continue").text.contains("13:40")
	ok = ok and title.get_node("%Load").visible
	title.get_node("%Continue").pressed.emit()
	ok = ok and title.farm_dir == dir.path_join("slot_3") and Files._read(dir.path_join("farm.json")) == first
	_done(title, dir)
	return ok


func test_load_shows_the_three_and_opens_one() -> bool:
	var dir := Files._fresh("slots_load")
	_put(dir, 1, 2, "2026-12-01T10:00:00")
	_put(dir, 2, 5, "2026-12-02T09:00:00")
	var title := await _title(dir)
	var opened := []
	title.farm_requested.connect(func() -> void: opened.append(title.farm_dir))
	title.get_node("%Load").pressed.emit()
	await _tree().process_frame
	var menu: SlotsMenu = title.get_node("%Slots")
	var lines: Array = menu.shown()["lines"]
	var ok: bool = menu.visible and lines.size() == 3 and String(lines[0]).contains("Dia 1, 10:40") \
			and String(lines[1]).contains("Dia 1, 13:40") and String(lines[2]).contains("Vazio")
	menu.choose(3)  # empty: nothing to load
	ok = ok and opened.is_empty() and menu.visible
	menu.get_node("%Slot1").grab_focus()
	await _press("ui_accept")
	ok = ok and opened == [dir]
	_done(title, dir)
	return ok


func test_a_new_game_in_an_empty_slot_and_over_a_taken_one() -> bool:
	var dir := Files._fresh("slots_new")
	var first := _put(dir, 1, 2, "2026-12-01T10:00:00")
	var title := await _title(dir)
	var opened := []
	title.farm_requested.connect(func() -> void: opened.append(title.farm_dir))
	title.get_node("%NewGame").pressed.emit()
	await _tree().process_frame
	var menu: SlotsMenu = title.get_node("%Slots")
	var confirm: ConfirmationDialog = title.get_node("%Confirm")
	var ok: bool = menu.visible and (menu.get_node("%Slot2") as Button).has_focus()  # the first empty one
	await _press("ui_cancel")
	ok = ok and not menu.visible and title.get_node("%NewGame").has_focus() and opened.is_empty()
	title.get_node("%NewGame").pressed.emit()
	menu.choose(2)
	ok = ok and not confirm.visible and opened == [dir.path_join("slot_2")] and Files._read(dir.path_join("farm.json")) == first
	menu.choose(1)
	ok = ok and confirm.visible and opened.size() == 1
	confirm.get_cancel_button().pressed.emit()
	await _tree().process_frame
	ok = ok and Files._read(dir.path_join("farm.json")) == first
	menu.choose(1)
	confirm.get_ok_button().pressed.emit()
	ok = ok and opened[-1] == dir and Files._read(dir.path_join("farm.bak.json")) == first
	_done(title, dir)
	return ok


func test_a_broken_first_slot_does_not_hide_the_second() -> bool:
	var dir := Files._fresh("slots_broken")
	Files._write(dir.path_join("farm.json"), "{\"vers")
	_put(dir, 2, 5, "2026-12-02T09:00:00")
	var title := await _title(dir)
	var ok: bool = title.has_save() and title.farm_dir == dir.path_join("slot_2") and title.get_node("%Continue").has_focus()
	title.get_node("%Load").pressed.emit()
	await _tree().process_frame
	var menu: SlotsMenu = title.get_node("%Slots")
	ok = ok and String(menu.shown()["lines"][0]).contains("estragado")
	menu.choose(1)
	ok = ok and menu.visible and Files._read(dir.path_join("farm.json")) == "{\"vers"
	_done(title, dir)
	return ok


func test_a_new_game_over_a_restored_save_keeps_the_good_backup() -> bool:
	var dir := Files._fresh("slots_restored")
	var good := _put(dir, 1, 2, "2026-12-01T10:00:00")
	DirAccess.rename_absolute(dir.path_join("farm.json"), dir.path_join("farm.bak.json"))
	Files._write(dir.path_join("farm.json"), "{\"vers")
	var title := await _title(dir)
	title.get_node("%NewGame").pressed.emit()
	title.get_node("%Slots").choose(1)
	title.get_node("%Confirm").get_ok_button().pressed.emit()
	var ok: bool = Files._read(dir.path_join("farm.bak.json")) == good \
			and Files._read(dir.path_join("farm.broken-1.json")) == "{\"vers"
	_done(title, dir)
	return ok
