extends RefCounted
## OracleBridge: the recompiled game's farm in Godot. The live test needs the ROM, dwc-native and the slice save
## (remake/tools/make_slice_save.sh) under the repository.


func _repo() -> String:
	return ProjectSettings.globalize_path("res://").path_join("../..").simplify_path()


func test_bad_path_fails_cleanly() -> bool:
	var bridge := OracleBridge.new()
	bridge.dwc_native_path = "/nonexistent/dwc-native"
	var ok := not bridge.start() and bridge.last_error().contains("/nonexistent/dwc-native")
	ok = ok and bridge.snapshot().is_empty()
	bridge.free()
	return ok


func test_farm_within_10_seconds() -> Variant:
	for file in ["build/dev/dwc-native", "rom/YDIE.nds", "build/dev/remake/slice.sav"]:
		if not FileAccess.file_exists(_repo().path_join(file)):
			return "skip: missing " + file
	var tree := Engine.get_main_loop() as SceneTree
	var bridge := OracleBridge.new()
	tree.root.add_child(bridge)
	var updates := [0]
	bridge.snapshot_updated.connect(func(_s: Dictionary) -> void: updates[0] += 1)
	if not bridge.start():
		printerr(bridge.last_error())
		bridge.queue_free()
		return false
	var s := {}
	var end := Time.get_ticks_msec() + 10000
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		s = bridge.snapshot()
		if not s.get("digimon", []).is_empty() and s["digimon"][0]["name"] == "BOTAMON":
			break
	bridge.stop()
	bridge.queue_free()
	print("bridge: frame %s minute_of_day %s digimon %s" % [s.get("frame"), s.get("minute_of_day"), s.get("digimon")])
	return (not s.get("digimon", []).is_empty() and s["digimon"][0]["name"] == "BOTAMON"
		and s["scene"] == 3 and s["minute_of_day"] == s["minutes"] % 1440 and updates[0] > 0)
