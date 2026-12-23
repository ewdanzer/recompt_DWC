extends RefCounted
## FarmCore: the remake's own farm (remake/core/) in Godot, in place of the recompiled game's.


func _core() -> FarmCore:
	var core := FarmCore.new()
	core.start_new()
	return core


func test_snapshot_has_the_bridge_keys() -> bool:
	var core := _core()
	var s := core.snapshot()
	var demo: Dictionary = FarmDirector.DEMO_SNAPSHOT
	var ok: bool = s.get("frame", 0) == -1 and s.get("minutes", 0) == 520 and s.get("minute_of_day", 0) == 520
	for key in demo.keys():
		ok = ok and s.has(key)
	var d: Dictionary = s.get("digimon", [{}])[0]
	for key in demo["digimon"][0].keys():
		ok = ok and d.has(key)
	for key in ["max_satiety", "food_on_floor", "eating", "waste"]:
		ok = ok and d.has(key)
	var stock: Dictionary = s.get("stock", {})
	ok = ok and stock == {"food": 50, "protein": 10, "bandages": 10, "medicine": 10}
	ok = ok and d["satiety"] == 4 and d["max_satiety"] == 6 and d["species"] == 14 and d["name"] == ""
	core.free()
	return ok


func test_no_food_is_refused_and_changes_nothing() -> bool:
	var core := _core()
	var ok := true
	for i in 50:
		ok = ok and core.feed(0) == ""
	var before := core.snapshot()
	ok = ok and before["stock"]["food"] == 0 and before["digimon"][0]["food_on_floor"] == 200
	ok = ok and core.feed(0) == "no_food" and core.snapshot() == before
	core.free()
	return ok


func test_other_refusals() -> bool:
	var core := _core()
	var before := core.snapshot()
	var ok := core.clean(0) == "nothing_to_clean" and core.feed(5) == "no_such_digimon"
	ok = ok and core.clean(5) == "no_such_digimon" and core.snapshot() == before
	core.free()
	return ok


func test_feed_then_ate() -> bool:
	var core := _core()
	var events := []
	core.event.connect(func(kind: String, digimon: int) -> void: events.append([kind, digimon]))
	var ok := core.feed(0) == ""
	for i in 10:
		core.advance(1.0)  # 48 minutes: the first point comes 40 minutes after the food is down
	var s := core.snapshot()
	ok = ok and events.has(["ate", 0]) and s["digimon"][0]["satiety"] == 5 and s["stock"]["food"] == 49
	core.free()
	return ok


func test_remainder_is_kept() -> bool:
	var core := _core()
	core.advance(2.0)  # 9.6 minutes: 9 now, 0.6 kept
	var ok: bool = core.snapshot()["minutes"] == 529
	core.advance(0.1)  # 0.6 + 0.48
	ok = ok and core.snapshot()["minutes"] == 530
	core.free()
	return ok


# Review Focus 5: a long frame plays at most 60 minutes, and what went past them is dropped, not played later.
func test_long_frame_is_capped_at_60_minutes() -> bool:
	var core := _core()
	var updates := [0]
	core.snapshot_updated.connect(func(_s: Dictionary) -> void: updates[0] += 1)
	core.advance(30.0)  # 144 minutes
	var ok: bool = core.snapshot()["minutes"] == 580
	core.advance(0.0)
	ok = ok and core.snapshot()["minutes"] == 580 and updates[0] == 1
	core.free()
	return ok


# A stall of hours (the computer slept with the game open) does not fast-forward the farm through days.
func test_long_stall_does_not_fast_forward() -> bool:
	var core := _core()
	core.advance(8 * 3600.0)
	var ok: bool = core.snapshot()["minutes"] == 580
	for i in 3:
		core.advance(1.0 / 60.0)
	ok = ok and core.snapshot()["minutes"] == 580
	if not ok:
		print("stall: the farm went on to minute %d" % core.snapshot()["minutes"])
	core.free()
	return ok


func test_same_deltas_same_farm() -> bool:
	var a := _core()
	var b := _core()
	a.feed(0)
	b.feed(0)
	for delta in [0.016, 0.5, 3.0, 0.033, 20.0, 1.25, 0.0, 7.7]:
		a.advance(delta)
		b.advance(delta)
	var ok: bool = a.snapshot() == b.snapshot() and a.snapshot()["minutes"] > 520
	a.free()
	b.free()
	return ok


func test_paused_clock_stays() -> bool:
	var core := _core()
	core.paused = true
	core.advance(5.0)
	var ok: bool = core.snapshot()["minutes"] == 520
	core.paused = false
	core.advance(0.0)
	ok = ok and core.snapshot()["minutes"] == 520
	core.free()
	return ok


func test_names_from_the_species_table() -> bool:
	var path := OS.get_user_data_dir().path_join("test_farm_core_species.json")
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string('[{"index": 14, "name": "TESTMON", "sprite_base": "m000_test", "stage": 1}]')
	f.close()
	var core := FarmCore.new()
	core.species_json = path
	core.start_new()
	var d: Dictionary = core.snapshot()["digimon"][0]
	var ok: bool = d["name"] == "TESTMON" and d["sprite_base"] == "m000_test"
	core.free()
	DirAccess.remove_absolute(path)
	return ok
