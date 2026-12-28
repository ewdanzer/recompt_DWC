extends SceneTree
## Runs one of the tests that are a SceneTree of their own (the acceptances, perf.gd):
##   godot --path remake/game -s res://tests/launch.gd -- --script res://tests/<x>.gd ...
## Godot compiles the script of -s before the autoloads exist, and every script it names with it: "Sound" would not be
## found and the window would stay grey for ever. This one names nothing, and becomes the other once they exist. A test
## that does not load ends at once with exit code 1.


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var at := args.find("--script")
	var path := args[at + 1] if at >= 0 and at + 1 < args.size() else ""
	_become.call_deferred(path)


func _become(path: String) -> void:
	var script := load(path) as GDScript if ResourceLoader.exists(path) else null
	if script == null or not script.can_instantiate():
		printerr("ERROR: the test does not load: '%s'" % path)
		quit(1)
		return
	# The person's own mouse, keyboard and controller stay out of the window: one pixel of the mouse over a list takes the
	# focus from the test, and one key typed for another program opens a menu. What a test sends with push_input does not
	# come this way; what it sends with Input.parse_input_event does, with the meta "test".
	# (`window`, not `root`: this script is about to be replaced.)
	var window := root
	DisplayServer.window_set_input_event_callback(func(event: InputEvent) -> void:
		if event.has_meta("test"):
			window.push_input(event))
	set_script.call_deferred(script)
	call_deferred("_initialize")
