extends SceneTree
## Basic care end to end, driven by remake/tests/care_acceptance.py: the farm on the remake's core at 60 game minutes a
## second, from 08:40 to 09:00 of the next day. A simulated controller feeds at 09:00, 13:00 and 18:00 and cleans
## whenever there is waste, through the Digimon's sheet (Y opens it, left walks to the button, A presses it, B closes).
## Writes summary.json in the folder given: the commands with their minutes, the farm at the end, whether "Day 2" showed,
## the bridge's state and the frame rate.
##     godot --path remake/game -s res://tests/care_acceptance.gd -- --render-1080p --care-dir DIR

const FEEDS := [540, 780, 1080]
const END := 1440 + 540
const TIMEOUT_MS := 120000

var _farm: Node


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var at := args.find("--care-dir")
	if at < 0 or at + 1 >= args.size():
		printerr("care acceptance: --care-dir DIR is required")
		quit(2)
		return
	var dir := args[at + 1]
	TranslationServer.set_locale("en")
	_farm = load("res://scenes/farm.tscn").instantiate()
	_farm.source = "core"
	root.add_child(_farm)
	await process_frame
	var core: FarmCore = _farm.get_node("FarmCore")
	core.minutes_per_second = 60.0
	var sheet: StatusMenu = _farm.get_node("Hud/StatusMenu")
	var day: Label = _farm.get_node("Hud/Day")
	var summary := {"commands": [], "day_banner": "", "sheet_buttons_shown": false}
	var next_feed := 0
	var start_frame := Engine.get_process_frames()
	var start_ms := Time.get_ticks_msec()
	var deadline := start_ms + TIMEOUT_MS
	var minutes := 0
	while Time.get_ticks_msec() < deadline:
		await process_frame
		var s := core.snapshot()
		minutes = int(s["minutes"])
		if day.visible and summary["day_banner"] == "":
			summary["day_banner"] = day.text
		if minutes >= END:
			break
		var d: Dictionary = s["digimon"][0]
		if next_feed < FEEDS.size() and minutes >= FEEDS[next_feed]:
			next_feed += 1
			summary["commands"].append([_use_sheet(sheet, core, "Feed"), "feed"])
		elif int(d["waste"]) > 0:
			summary["commands"].append([_use_sheet(sheet, core, "Clean"), "clean"])
	var seconds := (Time.get_ticks_msec() - start_ms) / 1000.0
	var frames := Engine.get_process_frames() - start_frame
	summary["godot_frames"] = frames
	summary["seconds"] = seconds
	summary["fps"] = frames / seconds if seconds > 0.0 else 0.0
	summary["final"] = core.snapshot()
	var bridge: OracleBridge = _farm.get_node("OracleBridge")
	summary["bridge_error"] = bridge.last_error()
	summary["bridge_snapshot_empty"] = bridge.snapshot().is_empty()
	summary["sheet_buttons_shown"] = summary["sheet_buttons_shown"] or false
	var file := FileAccess.open(dir.path_join("summary.json"), FileAccess.WRITE)
	file.store_string(JSON.stringify(summary, "  "))
	file.close()
	print("care acceptance: %s" % JSON.stringify(summary))
	_farm.free()
	quit(0 if minutes >= END else 1)


## The footer from Close leftwards (status_menu.tscn: Care, Feed, Clean, Rest, Close): how many presses of left reach each.
const STEPS_FROM_CLOSE := {"Rest": 1, "Clean": 2, "Feed": 3}


## Opens the sheet with Y, walks left from Close to `button`, presses A and closes with B, all within this frame;
## returns the core's minute when A was pressed. A walk that lands elsewhere is a Godot error, which fails the test.
func _use_sheet(sheet: StatusMenu, core: FarmCore, button: String) -> int:
	_press(JOY_BUTTON_Y)
	for i in STEPS_FROM_CLOSE[button]:
		_press(JOY_BUTTON_DPAD_LEFT)
	var focused := root.gui_get_focus_owner()
	if focused == null or focused.name != button:
		push_error("care acceptance: walked to %s, not %s" % [focused.name if focused else "nothing", button])
	var minute := int(core.snapshot()["minutes"])
	_press(JOY_BUTTON_A)
	_press(JOY_BUTTON_B)
	return minute


func _press(button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.device = 0
		event.button_index = button
		event.pressed = pressed
		root.push_input(event)
