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
	farm.source = "oracle"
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


## Without --oracle the farm runs on the remake's core: no dwc-native, the Botamon, and a clock that moves.
func test_farm_runs_on_the_core_without_the_game() -> bool:
	var tree := Engine.get_main_loop() as SceneTree
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.get_node("OracleBridge").dwc_native_path = "/nonexistent/dwc-native"  # its error would show if it started
	tree.root.add_child(farm)
	await tree.process_frame
	var director: FarmDirector = farm.get_node("FarmDirector")
	var core: FarmCore = farm.get_node("FarmCore")
	var bridge: OracleBridge = farm.get_node("OracleBridge")
	var before := int(director.last_snapshot.get("minutes", -1))
	var ok: bool = before >= 520 and before < 560 and director.last_snapshot.get("frame", 0) == -1
	core.advance(2.0)
	var moved := int(director.last_snapshot.get("minutes", 0)) - before
	ok = ok and (moved == 9 or moved == 10)
	ok = ok and bridge.last_error() == "" and bridge.snapshot().is_empty()
	ok = ok and not (farm.get_node("Hud/Status") as Label).visible
	if RomCache.can_extract():
		ok = ok and director.current_species == "m007_botamon" and (farm.get_node("Digimon") as Node3D).visible
	if not ok:
		print("farm on the core: before %d, moved %d, bridge error '%s', species '%s'" % [before, moved,
				bridge.last_error(), director.current_species])
	farm.free()
	return ok


func test_day_started_shows_the_day() -> bool:
	TranslationServer.set_locale("pt")
	var tree := Engine.get_main_loop() as SceneTree
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	tree.root.add_child(farm)
	await tree.process_frame
	var core: FarmCore = farm.get_node("FarmCore")
	var day: Label = farm.get_node("Hud/Day")
	var ok := not day.visible
	core.paused = false
	for i in 14:
		core.advance(12.5)  # 60 minutes each: 22:00 passes
	ok = ok and day.visible and day.text == "Dia 2"
	if not ok:
		print("day banner: visible %s, text '%s', farm %s" % [day.visible, day.text, core.snapshot()])
	farm.free()
	return ok


## The days counter of the original does not go up at the end of a season's last day; the banner and the sheet count
## every day (from the minutes): the 8th night (the end of the season's last day) shows "Day 9".
func test_day_counts_the_season_end() -> bool:
	TranslationServer.set_locale("en")
	var tree := Engine.get_main_loop() as SceneTree
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	tree.root.add_child(farm)
	await tree.process_frame
	var core: FarmCore = farm.get_node("FarmCore")
	var day: Label = farm.get_node("Hud/Day")
	core.paused = false
	core.minutes_per_second = 60.0
	while int(core.snapshot()["minutes"]) < 8 * 1440:
		core.advance(1.0)  # 60 minutes each
	var banner := day.text
	farm.open_status()
	var sheet: StatusMenu = farm.get_node("Hud/StatusMenu")
	var clock := String(sheet.shown().get("clock", ""))
	var ok := banner == "Day 9" and clock.begins_with("Day 9,")
	if not ok:
		print("season end: banner '%s', sheet '%s', farm %s" % [banner, clock, core.snapshot()])
	farm.free()
	return ok
