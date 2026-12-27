extends RefCounted
## The farm's clock at the player's pace (docs/desenho-remake-conforto.md, "Relógio da fazenda"): FarmCore.time_scale
## and skip.


func _farm() -> FarmCore:
	var core := FarmCore.new()
	core.start_new()
	core.minutes_per_second = 60.0
	return core


func _minutes(core: FarmCore) -> int:
	return int(core.snapshot()["minutes"])


func test_the_speed_multiplies_the_step_and_zero_stops_it() -> bool:
	var core := _farm()
	var begin := _minutes(core)
	core.time_scale = 2.0
	core.advance(0.1)
	var ok := _minutes(core) == begin + 12
	core.time_scale = 0.5
	core.advance(0.2)
	ok = ok and _minutes(core) == begin + 18
	core.time_scale = 0.0
	core.advance(1.0)
	ok = ok and _minutes(core) == begin + 18
	core.time_scale = NAN
	ok = ok and core.time_scale == 0.0
	core.time_scale = 1000.0
	ok = ok and core.time_scale == 8.0
	core.free()
	return ok


## Plays one minute at a time until something Skip stops at; [the event, the minute].
func _first_stop(core: FarmCore) -> Array:
	var kinds := []
	core.event.connect(func(kind: String, digimon: int) -> void:
		if kind != "hungry" or int(core.snapshot()["digimon"][digimon]["satiety"]) <= 2:
			kinds.append(kind))
	core.minutes_per_second = 1.0
	for i in 2000:
		core.advance(1.0)
		for kind: String in kinds:
			if kind not in ["ate", "cleaned"]:
				return [kind, _minutes(core)]
	return []


func test_skip_stops_at_the_minute_of_what_happens() -> bool:
	var slow := _farm()
	var want := _first_stop(slow)
	slow.free()
	var ok := want.size() == 2
	for frame: float in [1.0 / 60.0, 0.1, 10.0]:
		var core := _farm()
		var told := []
		core.skip_ended.connect(func(kind: String, digimon: int) -> void: told.append([kind, digimon]))
		core.time_scale = 0.0  # Skip goes on from the player's pause, and back to it
		ok = ok and core.skip() and core.skipping()
		for i in 1000:
			core.advance(frame)
			if not core.skipping():
				break
		ok = ok and told.size() == 1 and told[0][0] == want[0] and _minutes(core) == want[1]
		core.advance(1.0)
		ok = ok and _minutes(core) == want[1]
		core.free()
	return ok


func test_skipping_again_goes_on_to_the_next_day() -> bool:
	var core := _farm()
	var told := []
	core.skip_ended.connect(func(kind: String, _digimon: int) -> void: told.append(kind))
	for stop in 40:
		core.skip()
		for i in 1000:
			core.advance(0.1)
			if not core.skipping():
				break
		if "day_started" in told:
			break
	var ok := told.has("day_started") and _minutes(core) / 1440 == 1 and _minutes(core) % 1440 == 420
	core.free()
	return ok


func test_a_menu_or_the_player_interrupts_skip() -> bool:
	var core := _farm()
	var told := []
	core.skip_ended.connect(func(kind: String, _digimon: int) -> void: told.append(kind))
	core.skip()
	core.advance(0.02)
	core.stop_skip()
	var ok := told == [""] and not core.skipping()
	core.stop_skip()
	core.skip()
	core.paused = true
	core.advance(0.1)
	ok = ok and told == ["", ""] and not core.skipping() and not core.skip()
	core.free()
	var none := FarmCore.new()
	ok = ok and not none.skip()  # no farm yet
	none.free()
	return ok


# The farm's bar and keys --------------------------------------------------------------------------------------------

const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _press(action: String) -> void:
	for down in [true, false]:
		var event := InputEventAction.new()
		event.action = action
		event.pressed = down
		_tree().root.push_input(event)
	await _tree().process_frame
	await _tree().process_frame


func _open_farm(source := "core", dir := "") -> Node:
	TranslationServer.set_locale("pt")
	Settings.load_settings()
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = source
	farm.save_dir = dir
	_tree().root.add_child(farm)
	farm.core.minutes_per_second = 0.0
	await _tree().process_frame
	return farm


func _close_farm(farm: Node) -> void:
	farm.free()
	Settings.load_settings()


func test_the_keys_change_the_speed_and_hold_the_clock() -> bool:
	var farm := await _open_farm()
	var ok: bool = farm.clock_bar.visible and farm.clock_bar.shown() == {"time": "Dia 1 · 08:40", "speed": "1×"}
	await _press("clock_faster")
	await _press("clock_faster")
	await _press("clock_faster")
	ok = ok and farm.core.time_scale == 4.0 and farm.clock_bar.shown()["speed"] == "4×"
	farm.open_status()
	await _tree().process_frame
	await _tree().process_frame
	ok = ok and farm.core.time_scale == 1.0
	farm.status_menu.close()
	farm.open_match()
	await _tree().process_frame
	await _tree().process_frame
	ok = ok and farm.core.time_scale == 1.0
	await _press("clock_slower")  # a menu is open: nothing
	ok = ok and Settings.clock_speed == 4.0
	farm.match_menu.close()
	await _press("clock_pause")
	ok = ok and farm.core.time_scale == 0.0 and farm.clock_bar.shown()["speed"] == "Parado" and Settings.clock_speed == 4.0
	await _press("clock_slower")
	ok = ok and farm.core.time_scale == 2.0 and not farm.held
	farm.clock_bar.get_node("%Slower").pressed.emit()
	farm.clock_bar.get_node("%Slower").pressed.emit()
	await _tree().process_frame
	await _tree().process_frame
	ok = ok and farm.core.time_scale == 0.5 and farm.clock_bar.shown()["speed"] == "½×"
	_close_farm(farm)
	return ok


func test_skip_on_the_farm_and_what_ends_it() -> bool:
	var farm := await _open_farm()
	var kinds := []
	farm.core.skip_ended.connect(func(k: String, d: int) -> void: kinds.append([k, d]))
	await _press("clock_skip")
	var ok: bool = kinds == [["letter", -1]]  # a new farm's first letter comes in its first minute
	await _press("clock_skip")
	ok = ok and farm.core.skipping() and farm.clock_bar.shown()["speed"] == "Pulando"
	await _press("clock_skip")
	ok = ok and not farm.core.skipping()
	await _press("clock_skip")
	farm.open_status()  # it does not stop the clock, but ends the hurry
	await _tree().process_frame
	await _tree().process_frame
	ok = ok and not farm.core.skipping()
	farm.status_menu.close()
	farm._on_skip_ended("hungry", 0)
	ok = ok and farm.director.status_label.text.ends_with("está com fome")
	_close_farm(farm)
	return ok


func test_the_pictures_farm_has_no_clock() -> bool:
	var farm := await _open_farm("offline")
	await _press("clock_faster")
	var ok: bool = not farm.clock_bar.visible and Settings.clock_speed == 1.0
	_close_farm(farm)
	return ok


func test_the_options_over_the_farm_and_the_way_out() -> bool:
	var dir := Files._fresh("clock_leave")
	var farm := await _open_farm("core", dir)
	await _press("ui_cancel")
	var ok: bool = farm.options_menu.visible and farm.core.paused and farm.options_menu.shown()["leave"]
	await _press("ui_cancel")
	ok = ok and not farm.options_menu.visible and not farm.core.paused
	await _press("ui_cancel")
	Title.save_dir = dir
	var before := _tree().current_scene
	farm.options_menu.get_node("%Leave").pressed.emit()
	ok = ok and not farm.is_processing()  # nor asks for its song over the title's
	await _tree().process_frame
	var title := _tree().current_scene as Title
	ok = ok and title != null and FileAccess.file_exists(dir.path_join("farm.json")) and title.has_save()
	Title.save_dir = "user://save"
	if title != null:
		title.free()
	if before != null and is_instance_valid(before):
		_tree().current_scene = before
	Files._fresh("clock_leave")
	return ok


## Two messes in the minute that ends a clean floor are news all the same (a farm that was dirty already is not).
func test_skip_stops_when_two_make_a_mess_in_one_minute() -> bool:
	var dir := Files._fresh("clock_two")
	var core := _twins(dir)
	var told := []
	core.skip_ended.connect(func(kind: String, _d: int) -> void: told.append(kind))
	for stop in 30:
		core.skip()
		for i in 1000:
			core.advance(0.1)
			if not core.skipping():
				break
		if _messes(core) > 0:
			break
	var ok: bool = told.size() > 0 and told[-1] == "soiled" and _messes(core) == 2
	if not ok:
		print("two messes: %s %s" % [told, _messes(core)])
	core.free()
	Files._remove_tree(dir)
	return ok


## A farm with the same Digimon twice: they do everything in the same minute.
func _twins(dir: String) -> FarmCore:
	var save: Dictionary = JSON.parse_string(Files._save_text("clock_twins", 0))
	var list: Array = save["farm"]["digimon"]
	list.append(list[0].duplicate(true))
	var whole := RegEx.create_from_string("(\\d)\\.0\\b")  # GDScript's JSON has only floats, the save only whole numbers
	Files._write(dir.path_join("farm.json"), whole.sub(JSON.stringify(save), "$1", true))
	var core := FarmCore.new()
	core.start(dir)
	core.minutes_per_second = 60.0
	return core


func _messes(core: FarmCore) -> int:
	return int(core.snapshot()["digimon"][0]["waste"])  # its home's, whoever made them: the two share it


func test_the_way_out_stays_on_the_farm_when_it_cannot_save() -> bool:
	var dir := Files._fresh("clock_no_leave")
	var farm := await _open_farm("core", dir)
	DirAccess.make_dir_recursive_absolute(dir.path_join("farm.json.tmp"))  # what save() writes first
	var before := _tree().current_scene
	await _press("ui_cancel")
	farm.options_menu.get_node("%Leave").pressed.emit()
	await _tree().process_frame
	var ok: bool = is_instance_valid(farm) and farm.is_processing() and _tree().current_scene == before
	ok = ok and not farm.options_menu.visible and not farm.core.paused
	_close_farm(farm)
	Files._remove_tree(dir)
	return ok
