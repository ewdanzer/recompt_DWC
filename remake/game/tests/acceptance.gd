extends SceneTree
## The vertical slice's acceptance run, driven by remake/tests/slice_acceptance.py: the farm follows the recompiled
## game through the bridge at 16x until 21:30 of the game's clock. Pictures at 12:00, 18:00 and 21:00; at 12:00 a
## controller's Y button opens the sheet, and Esc closes it a second later. Writes log.jsonl (FarmDirector),
## shot_HHMM.png and summary.json in the folder given.
##     godot --path remake/game -s res://tests/acceptance.gd -- --render-1080p --acceptance-dir DIR

const SHOTS := [720, 1080, 1260]
const OPEN_SHEET_AT := 720
const END := 1290
const TIMEOUT_MS := 180000

var _dir := ""
var _farm: Node
var _director: FarmDirector


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var at := args.find("--acceptance-dir")
	if at < 0 or at + 1 >= args.size():
		printerr("acceptance: --acceptance-dir DIR is required")
		quit(2)
		return
	_dir = args[at + 1]
	TranslationServer.set_locale("en")
	_farm = load("res://scenes/farm.tscn").instantiate()
	_farm.source = "oracle"  # the slice follows the recompiled game
	var bridge: OracleBridge = _farm.get_node("OracleBridge")
	bridge.speed = 16
	root.add_child(_farm)
	await process_frame
	_director = _farm.get_node("FarmDirector")
	_director.start_log(_dir.path_join("log.jsonl"))
	var sheet: StatusMenu = _farm.get_node("Hud/StatusMenu")
	var summary := {"sheet_opened_by_controller": false, "sheet_opened_minute": -1}
	var taken := {}
	var close_at_frame := -1
	var start_frame := -1
	var start_ms := 0
	var deadline := Time.get_ticks_msec() + TIMEOUT_MS
	var minute := -1
	while Time.get_ticks_msec() < deadline:
		await process_frame
		if _director.last_snapshot.is_empty() or int(_director.last_snapshot.get("scene", 0)) != 3:
			continue
		if start_frame < 0:  # the farm is up: the measured run starts here
			start_frame = Engine.get_process_frames()
			start_ms = Time.get_ticks_msec()
		minute = int(_director.last_snapshot.get("minutes", 0)) % 1440
		for shot in SHOTS:
			if minute >= shot and not taken.has(shot):
				taken[shot] = true
				await RenderingServer.frame_post_draw
				var image := root.get_texture().get_image()
				image.save_png(_dir.path_join("shot_%02d%02d.png" % [shot / 60, shot % 60]))
				if shot == OPEN_SHEET_AT:
					_press_joypad(JOY_BUTTON_Y)
					await process_frame
					summary["sheet_opened_by_controller"] = sheet.visible
					summary["sheet_opened_minute"] = minute
					close_at_frame = Engine.get_process_frames() + 60
		if close_at_frame >= 0 and Engine.get_process_frames() >= close_at_frame:
			close_at_frame = -1
			_press_key(KEY_ESCAPE)
		if minute >= END:
			break
	var seconds := (Time.get_ticks_msec() - start_ms) / 1000.0
	var frames := Engine.get_process_frames() - start_frame
	summary["godot_frames"] = frames
	summary["seconds"] = seconds
	summary["fps"] = frames / seconds if seconds > 0.0 else 0.0
	summary["last_minute"] = minute
	summary["bridge_error"] = _farm.get_node("OracleBridge").last_error()
	var file := FileAccess.open(_dir.path_join("summary.json"), FileAccess.WRITE)
	file.store_string(JSON.stringify(summary, "  "))
	file.close()
	print("acceptance: %s" % JSON.stringify(summary))
	_farm.free()  # stops the bridge and the game behind it
	quit(0 if minute >= END else 1)


func _press_joypad(button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.device = 0
		event.button_index = button
		event.pressed = pressed
		event.set_meta("test", true)  # or launch.gd takes it for the person's
		Input.parse_input_event(event)


func _press_key(keycode: Key) -> void:
	for pressed in [true, false]:
		var event := InputEventKey.new()
		event.keycode = keycode
		event.pressed = pressed
		event.set_meta("test", true)  # or launch.gd takes it for the person's
		Input.parse_input_event(event)
