extends SceneTree
## Headless test runner for the remake:
##   godot --headless --path remake/game -s res://tests/run_tests.gd [-- test_file_prefix...]
## Runs every res://tests/test_*.gd. Each file extends RefCounted; each method named test_* takes no arguments and
## returns true (pass) or false (fail). It may await. A test that cannot run here (a missing ROM, no display) returns
## a String that starts with "skip", with the reason. The exit code is the number of failures.


func _initialize() -> void:
	# No test reads the player's art packs: a folder that does not exist, unless a test points elsewhere.
	ArtPacks.packs_dir = "user://test_packs_none"
	_run_all()


func _run_all() -> void:
	await process_frame  # the root is in the tree from here on
	var filters := Array(OS.get_cmdline_user_args())
	var passed := 0
	var failed := 0
	var skipped := 0
	for file in _test_files():
		if not filters.is_empty() and not filters.any(func(f: String) -> bool: return file.begins_with(f)):
			continue
		var script := load("res://tests/" + file) as GDScript
		if script == null or not script.can_instantiate():
			printerr("FAIL %s: the script does not load" % file)
			failed += 1
			continue
		var suite: Object = script.new()
		for method in script.get_script_method_list():
			var name: String = method["name"]
			if not name.begins_with("test_"):
				continue
			var result: Variant = await suite.call(name)
			if result is String and (result as String).begins_with("skip"):
				print("SKIP %s::%s (%s)" % [file, name, result])
				skipped += 1
			elif result is bool and result:
				print("PASS %s::%s" % [file, name])
				passed += 1
			else:
				printerr("FAIL %s::%s (returned %s)" % [file, name, result])
				failed += 1
	print("remake tests: %d passed, %d failed, %d skipped" % [passed, failed, skipped])
	quit(mini(failed, 255))


func _test_files() -> PackedStringArray:
	var files := PackedStringArray()
	for file in DirAccess.get_files_at("res://tests"):
		if file.begins_with("test_") and file.ends_with(".gd"):
			files.append(file)
	files.sort()
	return files
