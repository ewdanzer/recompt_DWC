extends RefCounted
## The title screen (Title): Continue with the save's day and time, New game (asking first over a save), Quit (not in
## the browser), the save's warning line, and the unknown species' silhouette and ID. Each test has its own folder
## user://test_title_<name>/; the player's user://save is never touched.

const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


## The test's folder, empty (the same cleaning as the save tests, under user://test_title_).
func _fresh(name: String) -> String:
	var dir := "user://test_title_" + name
	_remove_tree(dir)
	DirAccess.make_dir_recursive_absolute(dir)
	return dir


func _remove_tree(path: String) -> void:
	if not path.begins_with("user://test_title_") or not DirAccess.dir_exists_absolute(path):
		return
	for sub in DirAccess.get_directories_at(path):
		_remove_tree(path.path_join(sub))
	for file in DirAccess.get_files_at(path):
		DirAccess.remove_absolute(path.path_join(file))
	DirAccess.remove_absolute(path)


## A save at `minutes` (from the new game's 520, in whole hours of play at 600 minutes a second), written into `dir`.
func _save_at(dir: String, minutes: int) -> String:
	var core := FarmCore.new()
	core.start(dir.path_join("making"))
	core.paused = false
	core.minutes_per_second = 600.0
	while int(core.snapshot()["minutes"]) < minutes:
		core.advance(minf(0.1, (minutes - int(core.snapshot()["minutes"])) / 600.0 + 0.0001))
	core.save()
	core.free()
	var text := Files._read(dir.path_join("making/farm.json"))
	for file in DirAccess.get_files_at(dir.path_join("making")):
		DirAccess.remove_absolute(dir.path_join("making").path_join(file))
	DirAccess.remove_absolute(dir.path_join("making"))
	return text


func _title(dir: String, web := false) -> Title:
	Title.save_dir = dir
	Title.web = web
	var title: Title = load("res://scenes/title.tscn").instantiate()
	title.open_farm = false
	_tree().root.add_child(title)
	await _tree().process_frame
	return title


func _done(title: Title) -> void:
	Title.save_dir = "user://save"
	Title.web = false
	title.free()


func test_without_a_save_new_game_has_the_focus() -> bool:
	var title := await _title(_fresh("none"))
	var ok: bool = not title.get_node("%Continue").visible and title.get_node("%NewGame").has_focus()
	ok = ok and title.get_node("%Quit").visible and not title.get_node("%Warning").visible
	ok = ok and title.get_node("%Name").text == "DWC Remake"
	ok = ok and title.get_node("%Hint").text == tr("HINT_FIRST_GAME") and tr("HINT_FIRST_GAME") != "HINT_FIRST_GAME"
	_done(title)
	return ok


func test_continue_shows_the_day_and_time() -> bool:
	var dir := _fresh("continue")
	Files._write(dir.path_join("farm.json"), _save_at(dir, 1440 + 600))
	var title := await _title(dir)
	var button: Button = title.get_node("%Continue")
	var ok: bool = button.visible and button.has_focus() and button.text.contains("2") and button.text.contains("10:00")
	if not ok:
		print("title: continue '%s' visible %s" % [button.text, button.visible])
	_done(title)
	return ok


func test_new_game_over_a_save_asks_first() -> bool:
	var dir := _fresh("new_game")
	var old := _save_at(dir, 700)
	Files._write(dir.path_join("farm.json"), old)
	var title := await _title(dir)
	var opened := []
	title.farm_requested.connect(func() -> void: opened.append(true))
	var confirm: ConfirmationDialog = title.get_node("%Confirm")
	title.get_node("%NewGame").pressed.emit()
	title.get_node("%Slots").choose(1)
	var ok: bool = confirm.visible and opened.is_empty()
	confirm.get_cancel_button().pressed.emit()
	await _tree().process_frame  # the dialog hides itself deferred
	ok = ok and not confirm.visible and opened.is_empty() and Files._read(dir.path_join("farm.json")) == old
	ok = ok and not FileAccess.file_exists(dir.path_join("farm.bak.json"))
	title.get_node("%Slots").choose(1)
	confirm.get_ok_button().pressed.emit()
	var saved: Variant = JSON.parse_string(Files._read(dir.path_join("farm.json")))
	ok = ok and opened.size() == 1 and Files._read(dir.path_join("farm.bak.json")) == old
	ok = ok and saved is Dictionary and int(saved["farm"]["clock"]["minutes"]) == 520
	_done(title)
	return ok


func test_restored_backup_shows_the_warning_with_the_day() -> bool:
	var dir := _fresh("restored")
	Files._write(dir.path_join("farm.bak.json"), _save_at(dir, 1440 + 660))
	Files._write(dir.path_join("farm.json"), '{"vers')
	var title := await _title(dir)
	var warning: Label = title.get_node("%Warning")
	var ok: bool = warning.visible and warning.text.contains("2") and warning.text.contains("11:00")
	ok = ok and title.get_node("%Continue").visible and not FileAccess.file_exists(dir.path_join("farm.broken-1.json"))
	if not ok:
		print("title: warning '%s' visible %s" % [warning.text, warning.visible])
	_done(title)
	return ok


func test_no_quit_in_the_browser() -> bool:
	var title := await _title(_fresh("web"), true)
	var ok: bool = not title.get_node("%Quit").visible and title.get_node("%NewGame").visible
	_done(title)
	return ok


func test_unknown_species_shows_a_silhouette_and_its_id() -> bool:
	var ghost := {"species": "ghostmon", "unknown": true, "name": "", "sprite_base": "", "stage": 2, "satiety": 3,
			"hp": 100, "tp": 5, "max_hp": 100, "max_tp": 5, "attack": 5, "defense": 5, "wisdom": 5, "speed": 5,
			"injured": false, "sick": false, "near_death": false}
	var director := FarmDirector.new()
	director.digimon = DigimonSprite.new()
	director.add_child(director.digimon)
	director.apply_snapshot({"minute_of_day": 600, "minutes": 600, "digimon": [ghost]})
	var ok: bool = director.digimon.silhouette and director.digimon.visible and director.digimon.sprite_frames != null
	director.free()
	var sheet: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(sheet)
	await _tree().process_frame
	sheet.show_digimon(ghost, 600, 0)
	ok = ok and sheet.shown()["name"] == "ghostmon"
	sheet.free()
	return ok


## The options' language (docs/desenho-remake-conforto.md, "Idioma"): the title is written again, on the same line.
func test_the_language_changes_on_the_title() -> bool:
	var dir := _fresh("language")
	TranslationServer.set_locale("en")
	var title := await _title(dir)
	title.get_node("%OptionsButton").pressed.emit()
	var ok: bool = title.get_node("%Options").shown()["language"] == "Language: English"
	title.get_node("%Options").get_node("%Language").pressed.emit()
	await _tree().process_frame
	await _tree().process_frame
	ok = ok and not is_instance_valid(title) and TranslationServer.get_locale().begins_with("pt") and Settings.language == "pt"
	var fresh: Title = null
	for node in _tree().root.get_children():
		if node is Title:
			fresh = node
	ok = ok and fresh != null and not fresh.open_farm and fresh.get_node("%Options").visible
	ok = ok and fresh.get_node("%Options").get_node("%Language").has_focus() and fresh.get_node("%NewGame").text == "Novo jogo"
	ok = ok and fresh.get_node("%Options").shown()["language"] == "Idioma: Português"
	Settings.language = ""
	TranslationServer.set_locale("pt")
	_done(fresh)
	_remove_tree(dir)
	return ok


## Behind the title is a field: by day without a save; with one, its hour and as many of its Digimon as have art.
func test_the_field_behind_the_title() -> bool:
	var title := await _title(_fresh("field"))
	var behind: TitleBackdrop = title.get_node("%Backdrop")
	var ok: bool = behind.get_node("Field").get_meta("night") == false and behind.walkers.is_empty()
	ok = ok and title.get_node_or_null("Background") == null
	_done(title)
	var dir := _fresh("field_night")
	var clock := RegEx.create_from_string("\"minutes\": *[0-9]+")
	Files._write(dir.path_join("farm.json"), clock.sub(_save_at(dir, 600), "\"minutes\": 1320"))  # 22:00
	title = await _title(dir)
	behind = title.get_node("%Backdrop")
	ok = ok and behind.get_node("Field").get_meta("night") == true and title.summary.has("year") and title.summary.has("minutes")
	var sprite := DigimonSprite.new()
	sprite.show_silhouette()
	var before := behind.walkers.size()
	behind.let_in(sprite)
	for i in 600:
		behind._process(0.1)
		ok = ok and absf(sprite.position.x) <= TitleBackdrop.WALK.x and sprite.position.z >= TitleBackdrop.NEAR \
				and sprite.position.z <= TitleBackdrop.NEAR + TitleBackdrop.WALK.y
	var field := behind.get_node("Field")
	title.refresh()  # the same save: the same field
	ok = ok and behind.get_node("Field") == field and behind.walkers.size() == before + 1
	_done(title)
	return ok
