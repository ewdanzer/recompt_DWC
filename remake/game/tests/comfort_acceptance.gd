extends SceneTree
## The comfort end to end (docs/plano-remake-conforto.md, task 7), driven by remake/tests/comfort_acceptance.py, with the
## controller only and the settings in a file of the test's own:
##   --run first: New game in the first slot; the clock at 4x; Skip until something happens; the options over the farm:
##     larger text, safe colours, no orders in a battle, and the shop on another button, which then opens it; back to the title, a new game in
##     the second slot; the window is closed.
##   --run second: Continue opens the second slot, with everything as it was set.
##   --run third: on the title, the second save is copied to the third slot, which is deleted; then the language.
## Writes <run>.json and pictures in the folder given.

const TIMEOUT_MS := 30000

var _out := ""
var _run := ""


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_run = _arg(args, "--run")
	_out = _arg(args, "--out")
	if _run not in ["first", "second", "third"] or _out.is_empty() or _arg(args, "--save-dir").is_empty():
		printerr("comfort acceptance: --save-dir DIR, --run first|second|third and --out DIR are required")
		quit(2)
		return
	TranslationServer.set_locale("pt")
	Settings.settings_path = _out.path_join("settings.cfg")
	Settings.load_settings()
	var title: Title = load("res://scenes/title.tscn").instantiate()
	root.add_child(title)
	current_scene = title
	await process_frame
	var m: Dictionary = (await _first(title)) if _run == "first" else (await _second(title)) if _run == "second" else (await _third(title))
	var file := FileAccess.open(_out.path_join(_run + ".json"), FileAccess.WRITE)
	file.store_string(JSON.stringify(m, "  "))
	file.close()
	quit(0)


func _first(title: Title) -> Dictionary:
	var m := {}
	await _tap(JOY_BUTTON_A)
	var farm := await _farm()
	if farm == null:
		return m
	var core: FarmCore = farm.core
	m["first_dir"] = farm.save_dir
	await _tap(JOY_BUTTON_DPAD_RIGHT)
	await _tap(JOY_BUTTON_DPAD_RIGHT)
	m["speed"] = [core.time_scale, farm.clock_bar.shown()["speed"]]
	await _tap(JOY_BUTTON_DPAD_DOWN)
	m["held"] = [core.time_scale, farm.clock_bar.shown()["speed"]]
	await _tap(JOY_BUTTON_DPAD_DOWN)
	var kinds := []
	core.skip_ended.connect(func(kind: String, _d: int) -> void: kinds.append(kind))
	for i in 2:
		if core.skipping():
			break
		await _tap(JOY_BUTTON_DPAD_UP)
	var from := int(core.snapshot()["minutes"])
	var deadline := Time.get_ticks_msec() + TIMEOUT_MS
	while core.skipping() and Time.get_ticks_msec() < deadline:
		await process_frame
	m["skipped"] = [kinds, int(core.snapshot()["minutes"]) - from, farm.director.status_label.text]
	core.minutes_per_second = 0.0  # still from here on, for the comparison
	await _picture("farm")
	if farm.mail_menu.visible:
		await _tap(JOY_BUTTON_B)
	await _tap(JOY_BUTTON_B)
	var options: OptionsMenu = farm.options_menu
	m["options"] = [options.visible, core.paused]
	await _down_to(options, "%TextSize")
	await _tap(JOY_BUTTON_A)
	await _tap(JOY_BUTTON_A)
	await _down_to(options, "%Colors")
	await _tap(JOY_BUTTON_A)
	await _down_to(options, "%Orders")
	await _tap(JOY_BUTTON_A)
	m["look"] = [options.shown()["text"], options.shown()["colors"], options.shown()["orders"]]
	await _picture("options")
	await _down_to(options, "%ControlsButton")
	await _tap(JOY_BUTTON_A)
	var controls: ControlsMenu = options.get_node("%Controls")
	for i in 30:  # down to the shop's line, wherever it is
		if (controls._cells["open_shop"] as Array).has(root.gui_get_focus_owner()):
			break
		await _tap(JOY_BUTTON_DPAD_DOWN)
	await _tap(JOY_BUTTON_A)
	m["waiting"] = controls.shown()["waiting"]
	await _tap(JOY_BUTTON_LEFT_STICK)
	m["given"] = controls.shown()["open_shop"]
	await _picture("controls")
	await _tap(JOY_BUTTON_B)
	await _tap(JOY_BUTTON_B)
	await _tap(JOY_BUTTON_START)
	m["old_button"] = farm.shop_menu.visible
	await _tap(JOY_BUTTON_LEFT_STICK)
	m["new_button"] = farm.shop_menu.visible
	await _picture("shop")
	await _tap(JOY_BUTTON_B)
	await _tap(JOY_BUTTON_Y)
	await _picture("sheet")
	await _tap(JOY_BUTTON_B)
	await _tap(JOY_BUTTON_X)
	await _picture("battles")
	await _tap(JOY_BUTTON_B)
	m["minutes"] = int(core.snapshot()["minutes"])
	await _tap(JOY_BUTTON_B)
	await _tap(JOY_BUTTON_DPAD_UP)
	await _tap(JOY_BUTTON_DPAD_UP)
	await _tap(JOY_BUTTON_A)  # save and go to the title
	var again := current_scene as Title
	m["title"] = again != null and again.has_save()
	if again == null:
		return m
	m["continue"] = again.get_node("%Continue").text
	await _tap(JOY_BUTTON_DPAD_DOWN)
	await _tap(JOY_BUTTON_DPAD_DOWN)
	await _tap(JOY_BUTTON_A)
	var slots: SlotsMenu = again.get_node("%Slots")
	m["slots"] = slots.shown()
	await _picture("slots")
	await _tap(JOY_BUTTON_A)
	var second := await _farm()
	if second != null:
		m["second_dir"] = second.save_dir
		await create_timer(1.1).timeout  # the saves tell which is the last by the second
		root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
		Settings.save_settings()
	return m


func _second(title: Title) -> Dictionary:
	var m := {"settings": [Settings.clock_speed, Settings.text_size, Settings.safe_colors, Settings.orders]}
	await _tap(JOY_BUTTON_A)
	var farm := await _farm()
	if farm == null:
		return m
	m["dir"] = farm.save_dir
	m["speed"] = farm.clock_bar.shown()["speed"]
	await _tap(JOY_BUTTON_LEFT_STICK)
	m["new_button"] = farm.shop_menu.visible
	return m


func _third(title: Title) -> Dictionary:
	var m := {}
	await _tap(JOY_BUTTON_DPAD_DOWN)
	await _tap(JOY_BUTTON_A)
	var slots: SlotsMenu = title.get_node("%Slots")
	m["before"] = slots.shown()
	await _tap(JOY_BUTTON_DPAD_RIGHT)
	await _picture("slots_care")
	await _tap(JOY_BUTTON_A)
	m["copied"] = [slots.shown(), FileAccess.file_exists(title.save_dir.path_join("slot_3/farm.json"))]
	await _tap(JOY_BUTTON_DPAD_RIGHT)
	await _tap(JOY_BUTTON_A)
	var confirm: ConfirmationDialog = title.get_node("%Confirm")
	m["asked"] = confirm.visible
	await _picture("slots_delete")
	for way: JoyButton in [JOY_BUTTON_DPAD_LEFT, JOY_BUTTON_DPAD_RIGHT]:
		if confirm.get_cancel_button().has_focus():
			await _tap(way)
	await _tap(JOY_BUTTON_A)
	m["deleted"] = [slots.shown(), FileAccess.file_exists(title.save_dir.path_join("slot_3/farm.json"))]
	await _picture("slots_deleted")
	await _tap(JOY_BUTTON_B)
	await _tap(JOY_BUTTON_DPAD_DOWN)
	await _tap(JOY_BUTTON_DPAD_DOWN)
	await _tap(JOY_BUTTON_A)
	await _down_to(title.get_node("%Options"), "%Language")
	await _tap(JOY_BUTTON_A)
	await process_frame
	var english := current_scene as Title
	m["language"] = [english.get_node("%Options").shown()["language"], english.get_node("%NewGame").text]
	await _picture("options_english")
	return m


## The farm that opens after the title; null when it does not in time.
func _farm() -> Node:
	var deadline := Time.get_ticks_msec() + TIMEOUT_MS
	while Time.get_ticks_msec() < deadline:
		await process_frame
		if current_scene != null and not current_scene is Title and current_scene.is_node_ready():
			await process_frame
			await process_frame
			return current_scene
	return null


## Down, with the controller, to a line of the options, wherever it is.
func _down_to(options: OptionsMenu, line: String) -> void:
	for i in 20:
		if options.get_node(line) == root.gui_get_focus_owner():
			return
		await _tap(JOY_BUTTON_DPAD_DOWN)


func _picture(name: String) -> void:
	for i in 5:
		await process_frame
	await RenderingServer.frame_post_draw
	root.get_texture().get_image().save_png(_out.path_join(name + ".png"))


func _tap(button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.device = 0
		event.button_index = button
		event.pressed = pressed
		root.push_input(event)
		await process_frame
	await process_frame


func _arg(args: PackedStringArray, name: String) -> String:
	var at := args.find(name)
	return args[at + 1] if at >= 0 and at + 1 < args.size() else ""
