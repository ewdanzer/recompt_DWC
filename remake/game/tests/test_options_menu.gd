extends RefCounted
## The Options screen (OptionsMenu), opened from the title: the volumes and the mute, with the controller, and why there
## is no sound (docs/desenho-remake-som.md). Sound writes into this test's own file.

const FILE := "user://test_sound_options/settings.cfg"


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _press(action: String) -> void:
	for down in [true, false]:
		var event := InputEventAction.new()
		event.action = action
		event.pressed = down
		_tree().root.push_input(event)
	await _tree().process_frame


func _menu() -> OptionsMenu:
	DirAccess.make_dir_recursive_absolute(FILE.get_base_dir())
	if FileAccess.file_exists(FILE):
		DirAccess.remove_absolute(FILE)
	Sound.settings_path = FILE
	Sound.load_settings()
	var menu: OptionsMenu = load("res://ui/options_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.open()
	return menu


func _done(menu: Node, problem: String) -> void:
	menu.free()
	DirAccess.remove_absolute(FILE)
	Sound.load_settings()
	Sound.problem = problem


func test_the_controller_changes_and_keeps_the_volumes() -> bool:
	TranslationServer.set_locale("pt")
	var problem := Sound.problem
	var menu := await _menu()
	var ok: bool = menu.shown()["values"] == ["100 %", "100 %", "100 %"] and not menu.shown()["muted"]
	await _press("ui_left")
	await _press("ui_left")
	await _press("ui_down")
	await _press("ui_left")
	ok = ok and menu.shown()["values"] == ["90 %", "95 %", "100 %"] and is_equal_approx(Sound.volume("general"), 0.9)
	await _press("ui_down")
	await _press("ui_down")
	await _press("ui_accept")
	ok = ok and Sound.muted and menu.shown()["muted"]
	var closed := [0]
	menu.closed.connect(func() -> void: closed[0] += 1)
	await _press("ui_cancel")
	ok = ok and closed[0] == 1 and not menu.visible
	Sound.load_settings()  # from the file
	ok = ok and Sound.muted and is_equal_approx(Sound.volume("music"), 0.95)
	_done(menu, problem)
	return ok


func test_it_says_why_there_is_no_sound() -> bool:
	TranslationServer.set_locale("pt")
	var problem := Sound.problem
	var menu := await _menu()
	var ok := true
	for p in ["loading", "no_rom", "failed", "no_output"]:
		Sound.problem = p
		menu.refresh()
		var said: String = menu.shown()["problem"]
		ok = ok and not said.is_empty() and not said.begins_with("SOUND_")
	Sound.problem = ""
	menu.refresh()
	ok = ok and menu.shown()["problem"] == ""
	_done(menu, problem)
	return ok


func test_the_title_opens_it_and_takes_the_focus_back() -> bool:
	Title.save_dir = "user://test_title_none"
	var title: Title = load("res://scenes/title.tscn").instantiate()
	title.open_farm = false
	_tree().root.add_child(title)
	await _tree().process_frame
	(title.get_node("%OptionsButton") as Button).pressed.emit()
	var menu: OptionsMenu = title.get_node("%Options")
	var ok := menu.visible
	await _press("ui_cancel")
	ok = ok and not menu.visible and title.get_viewport().gui_get_focus_owner() == title.get_node("%OptionsButton")
	title.free()
	Title.save_dir = "user://save"
	return ok
