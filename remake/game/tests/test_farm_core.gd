extends RefCounted
## FarmCore: the remake's own farm (remake/core/) in Godot, in place of the recompiled game's.

const Files := preload("res://tests/test_save_files.gd")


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
	ok = ok and d["satiety"] == 4 and d["max_satiety"] == 6 and d["species"] == "botamon" and d["name"] == ""
	core.free()
	return ok


## What the battle's menus read from the farm (docs/plano-remake-batalha.md, task 16): each Digimon's fatigue, SP (and
## their names, "" without an SP or the battle layer), nature and rest; the farm's rank and titles won.
func test_snapshot_has_the_battle_keys() -> bool:
	var core := _core()
	var s := core.snapshot()
	var d: Dictionary = s.get("digimon", [{}])[0]
	var ok: bool = s.get("rank", -1) == 0 and s.get("titles_won", null) == []
	for key in ["fatigue", "sp", "sp_names", "nature", "resting"]:
		ok = ok and d.has(key)
	ok = ok and d["sp_names"] == ["", ""] and d["nature"] == 3 and not d["resting"]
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
	f.store_string('{"layer": "base", "format": 1, "extractor": 4, "species": [{"id": "botamon", "index": 14, ' +
			'"name": "TESTMON", "sprite_base": "m000_test", "stage": 1, "care": {"max_satiety": 6}, ' +
			'"deadline": 1440, "size": 12, ' +
			'"stat_levels": {"hp": 1, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0, "heat": 1, ' +
			'"cold": 0, "thunder": 0, "light": 0, "darkness": 0}}]}')
	f.close()
	var core := FarmCore.new()
	core.species_json = path
	core.start_new()
	var d: Dictionary = core.snapshot()["digimon"][0]
	var ok: bool = d["name"] == "TESTMON" and d["sprite_base"] == "m000_test"
	core.free()
	DirAccess.remove_absolute(path)
	return ok


func test_unknown_species_is_kept_and_shown_as_unknown() -> bool:
	var dir: String = Files._fresh("unknown")
	var layer := dir.path_join("species.json")
	Files._write(layer, '{"layer": "base", "format": 1, "extractor": 4, "species": [{"id": "botamon", "index": 14, ' +
			'"name": "BOTAMON", "sprite_base": "m007_botamon", "stage": 1, "care": {"max_satiety": 6}, ' +
			'"deadline": 1440, "size": 12, ' +
			'"stat_levels": {"hp": 1, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0, "heat": 1, ' +
			'"cold": 0, "thunder": 0, "light": 0, "darkness": 0}}]}')
	var maker := FarmCore.new()
	maker.species_json = layer
	maker.start(dir)
	maker.save()
	maker.free()
	var text: String = Files._read(dir.path_join("farm.json"))
	var ghost := text.replace('"species": "botamon"', '"species": "ghostmon"').replace('"stage": 1', '"stage": 2')
	Files._write(dir.path_join("farm.json"), ghost)
	var core := FarmCore.new()
	core.species_json = layer
	var r: Dictionary = core.start(dir)
	var d: Dictionary = core.snapshot().get("digimon", [{}])[0]
	var ok: bool = ghost != text and r.get("outcome", "") == "loaded_edited"
	ok = ok and d.get("species", "") == "ghostmon" and d.get("unknown", false) == true and d.get("name", "?") == ""
	ok = ok and d.get("stage", 0) == 2 and core.save() and Files._read(dir.path_join("farm.json")).contains('"ghostmon"')
	core.free()
	return ok


func test_missing_species_layer_is_reported() -> bool:
	var core := FarmCore.new()
	core.species_json = "user://test_save_missing/nothing.json"
	core.start_new()
	var ok: bool = not core.snapshot().is_empty() and core.last_error().contains("nothing.json")
	core.free()
	return ok


const Growth := preload("res://tests/growth_layers.gd")


func test_train_on_the_empty_lot() -> bool:
	var core := Growth.core("user://test_growth_train")
	var trained := []
	core.trained.connect(func(digimon: int, outcome: int, gains: Array) -> void: trained.append([digimon, outcome, gains]))
	var before: Dictionary = core.snapshot()["digimon"][0]
	var r: Dictionary = core.train(0, "empty_lot")
	var after: Dictionary = core.snapshot()["digimon"][0]
	var ok: bool = r.get("refusal", "?") == "" and r.get("outcome", -1) in [0, 1, 2] and trained.size() == 1
	ok = ok and after["hp"] < before["hp"] and after["fatigue"] == 1 and after["satiety"] == before["satiety"] - 1
	ok = ok and trained[0][0] == 0 and trained[0][1] == r["outcome"] and trained[0][2] == r["gains"]
	for g in r.get("gains", []):
		ok = ok and g.has("category") and g.has("amount")
	ok = ok and core.train(0, "waiting_room")["refusal"] == "no_training"
	ok = ok and core.train(0, "volcano")["refusal"] == "no_such_facility"
	ok = ok and core.train(4, "empty_lot")["refusal"] == "no_such_digimon"
	var cages: Array = core.facilities()
	ok = ok and cages.size() == 4 and cages[1]["id"] == "empty_lot" and cages[1]["name"] == "Empty Lot"
	ok = ok and cages[1]["trains"] and not cages[0]["trains"] and cages[2]["name"] == "playground"
	core.free()
	return ok


func test_preview_and_snapshot_growth_keys() -> bool:
	var core := Growth.core("user://test_growth_preview")
	var p: Dictionary = core.preview(0, "empty_lot")
	var outcomes: Array = p.get("outcomes", [])
	var total := 0
	for o in outcomes:
		total += int(o["weight"])
	var ok: bool = p.get("refusal", "?") == "" and outcomes.size() == 3 and total == 100 and p["fail_weight"] == 0
	ok = ok and outcomes[0]["gains"][0]["category"] == "defense" and outcomes[0]["gains"][0]["low"] <= outcomes[0]["gains"][0]["high"]
	ok = ok and p["effects"].size() == 3 and p["effects"][1]["kind"] == "hp"
	ok = ok and core.preview(0, "waiting_room")["refusal"] == "no_training"
	var s: Dictionary = core.snapshot()
	var d: Dictionary = s["digimon"][0]
	ok = ok and s.get("rank", -1) == 0 and d["affinity"].size() == 11 and d["affinity"]["holy"] == 0
	ok = ok and d["heat"] == 13 and d["ranges"]["attack"] == [10, 21] and d["ranges"]["heat"] == [10, 25]
	ok = ok and d["generation"] == 0 and d["battles"] == 0 and d["wins"] == 0 and not d["is_egg"]
	ok = ok and d["deadline"] is Dictionary and d["deadline"]["day"] == 3 and d["deadline"]["minute_of_day"] == 420
	core.free()
	return ok


func test_guide_of_the_botamon() -> bool:
	var core := Growth.core("user://test_growth_guide")
	var g: Dictionary = core.guide(0, "")
	var paths: Array = g.get("paths", [])
	var ok: bool = g.get("species", "") == "botamon" and g.get("name", "") == "BOTAMON" and paths.size() == 3
	ok = ok and paths[0]["to"] == "tokomon" and paths[0]["name"] == "TOKOMON" and not paths[0]["seen"]
	ok = ok and paths[2]["is_default"] and paths[0]["requirements"][0]["value"] == null
	ok = ok and paths[0]["requirements"][0]["kind"] == "affinity" and paths[0]["requirements"][0]["what"] == "holy"
	ok = ok and g["deadline"]["day"] == 3 and paths[0]["needs_rank"] == null
	var numemon: Dictionary = core.guide(0, "numemon")
	ok = ok and numemon["paths"].size() == 1 and numemon["paths"][0]["needs_rank"] == 2 and numemon["deadline"] == null
	ok = ok and numemon["name"] == "NUMEMON" and core.guide(0, "nobody")["name"] == "nobody"
	core.free()
	return ok


func test_short_deadline_evolves() -> bool:
	var core := Growth.core("user://test_growth_evolve", 30)
	var evolved := []
	core.evolved.connect(func(digimon: int, from: String, to: String) -> void: evolved.append([digimon, from, to]))
	for i in 20:
		core.advance(12.5)  # 60 minutes a frame
	var d: Dictionary = core.snapshot()["digimon"][0]
	var ok: bool = evolved == [[0, "botamon", "koromon"]] and d["species"] == "koromon" and d["stage"] == 2
	var g: Dictionary = core.guide(0, "botamon")
	ok = ok and g["paths"][2]["taken"] and g["paths"][2]["seen"]
	core.free()
	return ok


# Review Focus 2: without the growth files (no ROM yet), training says so and the care goes on.
func test_without_growth_data() -> bool:
	var core := _core()
	var before: Dictionary = core.snapshot()
	var ok: bool = core.train(0, "empty_lot")["refusal"] == "no_data"
	ok = ok and core.preview(0, "empty_lot")["refusal"] == "no_data" and core.snapshot() == before
	ok = ok and core.guide(0, "")["paths"] == [] and core.facilities().size() == 4
	core.advance(10.0)
	ok = ok and core.snapshot()["minutes"] == 568 and core.snapshot()["digimon"][0]["species"] == "botamon"
	core.free()
	return ok


## The deadline comes with what it brings: Botamon evolves there (Koromon is its default); a Numemon at rank 0 goes
## back to an egg (Monzaemon is past the rank's stage), in the snapshot and in its guide. Without growth data the
## farm does not evolve, so there is no deadline.
func test_deadline_tells_what_it_brings() -> bool:
	var botamon := Growth.core("user://test_farm_core_brings_botamon")
	var numemon := Growth.core_as(Files._fresh("brings_numemon"), "numemon", 3)
	var plain := FarmCore.new()
	plain.species_json = Growth.write("user://test_farm_core_brings_plain")["species"]
	plain.start_new()
	var b: Dictionary = botamon.snapshot()["digimon"][0]
	var n: Dictionary = numemon.snapshot()["digimon"][0]
	var p: Dictionary = plain.snapshot()["digimon"][0]
	var ok: bool = b["deadline"] is Dictionary and b.get("deadline_outcome", "") == "evolve"
	ok = ok and n["species"] == "numemon" and n["deadline"] is Dictionary and n.get("deadline_outcome", "") == "lose"
	ok = ok and numemon.guide(0, "").get("deadline_outcome", "") == "lose"
	ok = ok and botamon.guide(0, "").get("deadline_outcome", "") == "evolve"
	ok = ok and p.get("deadline") == null and not p.has("deadline_outcome")
	if not ok:
		print("deadline outcome: botamon %s %s, numemon %s %s, no growth %s" % [b.get("deadline"),
				b.get("deadline_outcome"), n.get("deadline"), n.get("deadline_outcome"), p.get("deadline")])
	botamon.free()
	numemon.free()
	plain.free()
	return ok
