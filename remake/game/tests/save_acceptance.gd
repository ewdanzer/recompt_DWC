extends SceneTree
## The save end to end, driven by remake/tests/save_acceptance.py: Godot with a window, from the title screen.
##   --run first: no save yet; New game with the controller (A on the focused button), the farm at 60 game minutes a
##     second until the first day_started (the autosave), then the farm stands still and the window is closed (the
##     close request saves too).
##   --run second: the title shows Continue with "Dia 2"; A on it opens the farm, which starts as it was saved.
## Writes <run>.json in the folder given: what the title showed, the farm's snapshot, and the save as it was on disk.
##     godot --path remake/game -s res://tests/save_acceptance.gd -- --render-1080p --save-dir DIR --run first|second
##         --out DIR

const TIMEOUT_MS := 120000


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var run := _arg(args, "--run")
	var out := _arg(args, "--out")
	if run not in ["first", "second"] or out.is_empty() or _arg(args, "--save-dir").is_empty():
		printerr("save acceptance: --save-dir DIR, --run first|second and --out DIR are required")
		quit(2)
		return
	TranslationServer.set_locale("pt")
	var title: Title = load("res://scenes/title.tscn").instantiate()
	root.add_child(title)
	current_scene = title
	await process_frame
	var summary := {"run": run, "save_dir": Title.save_dir}
	var continue_button: Button = title.get_node("%Continue")
	summary["continue_visible"] = continue_button.visible
	summary["continue_text"] = continue_button.text if continue_button.visible else ""
	summary["focus"] = String(title.get_viewport().gui_get_focus_owner().name) if title.get_viewport().gui_get_focus_owner() else ""
	summary["warning"] = title.get_node("%Warning").text
	_press(JOY_BUTTON_A)
	var farm := await _wait_for_farm()
	if farm == null:
		printerr("save acceptance: the farm did not open")
		quit(1)
		return
	var core: FarmCore = farm.get_node("FarmCore")
	if run == "second":
		core.paused = true
		summary["snapshot"] = core.snapshot()
	else:
		var kinds := []
		var stop_at_day := func(kind: String, _digimon: int) -> void:
			kinds.append(kind)
			if kind == "day_started":
				core.paused = true  # the step that started the day still saves at its end
		core.event.connect(stop_at_day)
		core.minutes_per_second = 60.0
		var deadline := Time.get_ticks_msec() + TIMEOUT_MS
		while Time.get_ticks_msec() < deadline and not "day_started" in kinds:
			await process_frame
		await process_frame
		summary["day_started"] = "day_started" in kinds
		summary["autosave"] = _read(Title.save_dir.path_join("farm.json"))
		summary["snapshot"] = core.snapshot()
		root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
		summary["at_close"] = _read(Title.save_dir.path_join("farm.json"))
	var file := FileAccess.open(out.path_join(run + ".json"), FileAccess.WRITE)
	file.store_string(JSON.stringify(summary, "  "))
	file.close()
	print("save acceptance %s: %s" % [run, JSON.stringify(summary["snapshot"])])
	farm.free()
	quit(0)


func _arg(args: PackedStringArray, name: String) -> String:
	var at := args.find(name)
	return args[at + 1] if at >= 0 and at + 1 < args.size() else ""


func _read(path: String) -> String:
	return FileAccess.get_file_as_string(path) if FileAccess.file_exists(path) else ""


## The farm the title opened (its root is named Farm), within a few seconds; null otherwise.
func _wait_for_farm() -> Node:
	var deadline := Time.get_ticks_msec() + 10000
	while Time.get_ticks_msec() < deadline:
		await process_frame
		var farm := root.get_node_or_null("Farm")
		if farm != null and farm.is_node_ready():
			return farm
	return null


func _press(button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.device = 0
		event.button_index = button
		event.pressed = pressed
		root.push_input(event)
