extends RefCounted
## FarmCore's practice battle (docs/plano-remake-treino.md, task 3), on the invented layers of hunt_layers.gd: two
## Koromon copies of the new game's record (type 0: the fixture's field 1 favors them, field 2 hinders them).

const Layers := preload("res://tests/hunt_layers.gd")
const Battle := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _two(name: String) -> FarmCore:
	return Layers.core_with(Files._fresh("practice_" + name), 2)


func _practice_offer(core: FarmCore) -> Dictionary:
	var offers := core.offers()
	return offers[offers.size() - 1] if not offers.is_empty() else {}


func test_the_practice_offer() -> bool:
	var core := _two("offer")
	var o := _practice_offer(core)
	var ok: bool = o.get("id", "") == "practice" and o.get("practice", false) and o.get("fields", 0) == 3
	ok = ok and o.get("blue") == PackedInt32Array([0]) and o.get("red") == PackedInt32Array([1])
	ok = ok and o.get("refusal", "?") == ""
	core.free()
	var one := Battle.core_as(Files._fresh("practice_one"), "koromon", 2)
	var lone := _practice_offer(one)
	ok = ok and lone.get("id", "") == "practice" and lone.get("red") == PackedInt32Array()
	ok = ok and lone.get("refusal", "") == "no_team"
	if not ok:
		push_error("practice offer: %s / %s" % [o, lone])
	one.free()
	return ok


func test_refusals() -> bool:
	var core := _two("refusals")
	var ok: bool = core.can_practice(PackedInt32Array([0]), PackedInt32Array([1]), 0) == ""
	ok = ok and core.can_practice(PackedInt32Array([0]), PackedInt32Array([0]), 0) == "repeated"
	ok = ok and core.can_practice(PackedInt32Array([0]), PackedInt32Array([1]), 3) == "no_such_field"
	ok = ok and core.can_practice(PackedInt32Array([0]), PackedInt32Array([1]), -1) == "no_such_field"
	ok = ok and core.can_practice(PackedInt32Array(), PackedInt32Array([1]), 0) == "no_team"
	core.free()
	return ok


func test_field_marks() -> bool:
	var core := _two("marks")
	var ok: bool = core.field_marks(1) == PackedInt32Array([1, 1])
	ok = ok and core.field_marks(2) == PackedInt32Array([-1, -1])
	ok = ok and core.field_marks(0) == PackedInt32Array([0, 0])
	if not ok:
		push_error("marks: %s %s %s" % [core.field_marks(0), core.field_marks(1), core.field_marks(2)])
	core.free()
	return ok


func test_a_practice_to_the_end() -> bool:
	var core := _two("end")
	var money: int = core.snapshot()["money"]
	var battle := core.begin_practice(PackedInt32Array([0]), PackedInt32Array([1]), PackedStringArray(["special"]),
		PackedStringArray(), 1)
	var ok := battle != null
	if not ok:
		push_error("begin_practice: %s" % core.last_error())
		core.free()
		return false
	ok = ok and core.paused and battle.snapshot()["fighters"].size() == 2
	battle.skip()
	var end := core.finish_battle(battle)
	var fighters: Array = end.get("fighters", [])
	ok = ok and end["refusal"] == "" and end.get("practice", false) and fighters.size() == 2
	if fighters.size() == 2:
		ok = ok and fighters[0]["team"] == 0 and fighters[1]["team"] == 1
		ok = ok and fighters[0]["battles"] == 1 and fighters[1]["battles"] == 1
		ok = ok and int(fighters[0]["wins"]) + int(fighters[1]["wins"]) == 1
		ok = ok and (fighters[0]["wins"] == 1) == bool(end["won"])
	ok = ok and end["fee"] == 0 and end["prize"] == 0 and core.snapshot()["money"] == money and not core.paused
	ok = ok and core.last_battle().get("offer", "") == "practice"
	if not ok:
		push_error("practice end: %s" % [end])
	battle.free()
	core.free()
	return ok


# Review Focus 1 and 2: a save in the middle keeps the farm of before; begin_* during a practice, or a practice during
# a hunt, is busy and changes nothing
func test_busy_and_save() -> bool:
	var dir := Files._fresh("practice_busy")
	var core := Layers.core_with(dir, 2)
	var blue := PackedInt32Array([0])
	var red := PackedInt32Array([1])
	var battle := core.begin_practice(blue, red, PackedStringArray(), PackedStringArray(), 0)
	var ok := battle != null
	ok = ok and core.begin_battle("free:0", blue, PackedStringArray()) == null and core.last_error() == "busy"
	ok = ok and core.begin_practice(blue, red, PackedStringArray(), PackedStringArray(), 0) == null
	ok = ok and core.last_error() == "busy"
	ok = ok and core.save()
	var again := Layers.core_on(dir)
	again.start(dir)
	var records: Array = again.snapshot()["digimon"]
	ok = ok and records.size() == 2 and records[0]["battles"] == 0 and records[1]["battles"] == 0
	again.free()
	core.abandon_battle(battle)
	battle.free()
	var next := core.begin_practice(blue, red, PackedStringArray(), PackedStringArray(), 0)
	ok = ok and next != null
	if next != null:
		core.abandon_battle(next)
		next.free()
	var hunt := core.begin_hunt("gate_0", 0)
	ok = ok and hunt != null
	ok = ok and core.begin_practice(blue, red, PackedStringArray(), PackedStringArray(), 0) == null
	ok = ok and core.last_error() == "busy"
	if not ok:
		push_error("busy and save: %s %s" % [records, core.last_error()])
	if hunt != null:
		hunt.free()
	core.free()
	return ok


# Review Focus 4: the replay of a practice leaves the farm as it is
func test_replay_changes_nothing() -> bool:
	var core := _two("replay")
	var battle := core.begin_practice(PackedInt32Array([0]), PackedInt32Array([1]), PackedStringArray(),
		PackedStringArray(), 0)
	battle.skip()
	core.finish_battle(battle)
	battle.free()
	var before := core.snapshot()
	var replay := core.replay_battle()
	var ok: bool = replay != null and replay.is_replay()
	if replay != null:
		replay.skip()
		ok = ok and core.finish_battle(replay)["refusal"] == "no_battle"
		replay.free()
	var after := core.snapshot()
	ok = ok and after["digimon"] == before["digimon"] and after["minute_of_day"] == before["minute_of_day"]
	core.free()
	return ok
