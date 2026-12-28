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
	# The person's own mouse stays out of the window: one pixel of it over a list takes the focus from the test. What a
	# test sends with push_input does not come this way. (`window`, not `root`: this script is about to be replaced.)
	var window := root
	DisplayServer.window_set_input_event_callback(func(event: InputEvent) -> void:
		if not event is InputEventMouse:
			window.push_input(event))
	set_script.call_deferred(script)
	call_deferred("_initialize")
