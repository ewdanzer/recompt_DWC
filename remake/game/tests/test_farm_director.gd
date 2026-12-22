extends RefCounted
## FarmDirector: the farm follows the snapshots of the recompiled game (OracleBridge).

const BOTAMON := {"minute_of_day": 530, "minutes": 530, "scene": 3,
		"digimon": [{"species": 14, "name": "BOTAMON", "sprite_base": "m007_botamon", "stage": 1}]}


func _repo() -> String:
	return ProjectSettings.globalize_path("res://").path_join("../..").simplify_path()


func _director() -> FarmDirector:
	var director := FarmDirector.new()
	director.digimon = DigimonSprite.new()
	director.add_child(director.digimon)
	return director


func test_snapshot_sets_species_and_time() -> Variant:
	if not RomCache.can_extract():
		return "skip: " + RomCache.last_error
	var director := _director()
	var minutes := []
	director.time_changed.connect(func(m: int) -> void: minutes.append(m))
	director.apply_snapshot(BOTAMON)
	var ok := director.current_species == "m007_botamon" and minutes == [530] and director.digimon.visible
	ok = ok and director.digimon.sprite_frames != null and director.digimon.is_playing()
	director.free()
	return ok


func test_empty_farm_hides_the_sprite() -> bool:
	var director := _director()
	director.apply_snapshot({"minute_of_day": 600, "minutes": 600, "digimon": []})
	var ok := not director.digimon.visible and director.current_species == ""
	director.free()
	return ok


func test_force_minute_wins_over_the_game() -> bool:
	var director := _director()
	var minutes := []
	director.time_changed.connect(func(m: int) -> void: minutes.append(m))
	director.force_minute = 1200
	director.apply_snapshot({"minute_of_day": 600, "minutes": 600, "digimon": []})
	var ok: bool = not minutes.is_empty() and minutes.back() == 1200 and not minutes.has(600)
	director.free()
	return ok


func test_scene_opens_and_shows_the_bridge_error() -> bool:
	var tree := Engine.get_main_loop() as SceneTree
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.get_node("OracleBridge").dwc_native_path = "/nonexistent/dwc-native"
	tree.root.add_child(farm)
	await tree.process_frame  # the runner starts before the root joins the tree: _ready comes with the first frame
	var label: Label = farm.get_node("Hud/Status")
	var ok := label.visible and label.text.contains("/nonexistent/dwc-native")
	if not ok:
		print("farm status: visible %s, text %s" % [label.visible, label.text])
	farm.free()
	return ok


func test_live_species_within_10_seconds() -> Variant:
	for file in ["build/dev/dwc-native", "rom/YDIE.nds", "build/dev/remake/slice.sav"]:
		if not FileAccess.file_exists(_repo().path_join(file)):
			return "skip: missing " + file
	if not RomCache.can_extract():
		return "skip: " + RomCache.last_error
	var tree := Engine.get_main_loop() as SceneTree
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	tree.root.add_child(farm)
	var director: FarmDirector = farm.get_node("FarmDirector")
	var end := Time.get_ticks_msec() + 10000
	while Time.get_ticks_msec() < end and director.current_species != "m007_botamon":
		await tree.process_frame
	var species := director.current_species
	farm.free()
	print("farm director: species %s" % species)
	return species == "m007_botamon"
