extends RefCounted
## BattleCore and FarmCore's battle (docs/plano-remake-batalha.md, task 16), on the invented layers of
## battle_layers.gd.

const Layers := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _koromon(name: String, edits := {}) -> FarmCore:
	return Layers.core_as(Files._fresh("battle_" + name), "koromon", 2, edits)


## Plays the battle to its end with skip (speed 0) or advance at `speed`, frame by frame: its events and battle_over.
func _play(battle: BattleCore, speed := 0) -> Dictionary:
	var events := []
	var over := []
	battle.battle_event.connect(func(e: Dictionary) -> void: events.append(e))
	battle.battle_over.connect(func(r: Dictionary) -> void: over.append(r))
	if speed == 0:
		battle.skip()
	else:
		battle.speed = speed
		for frame in 7300:
			if battle.is_over():
				break
			battle.advance(1.0 / 60.0)
	return {"events": events, "over": over}


func test_offers_on_a_title_day() -> bool:
	var core := _koromon("offers")
	var offers := core.offers()
	var spring: Dictionary = {}
	var free := 0
	for o: Dictionary in offers:
		if o["id"] == "title_0":
			spring = o
		elif String(o["id"]).begins_with("free:"):
			free += 1
	var ok: bool = spring.get("title", false) and spring["name"] == "Spring Cup" and spring["fee"] == 100
	ok = ok and spring["prize"] == 1000 and spring["team"] == PackedInt32Array([0]) and spring["refusal"] == ""
	ok = ok and free > 0 and not offers.any(func(o: Dictionary) -> bool: return o["id"] == "title_1")
	var rivals: Array = spring.get("rivals", [])
	ok = ok and rivals.size() == 3 and rivals[0]["species"] == "koromon" and rivals[0]["name"] == "KOROMON"
	ok = ok and rivals[2]["sprite_base"] == "m_pagumon"
	core.free()
	return ok


func test_without_battle_layers_there_are_no_offers() -> bool:
	var paths := Layers.write(Files._fresh("battle_none").path_join("layers"))
	var core := FarmCore.new()
	core.species_json = paths["species"]
	core.set_growth_json(paths["evolutions"], paths["facilities"], paths["rules"])
	core.start_new()
	var ok := core.offers().is_empty() and not core.last_error().is_empty()
	ok = ok and core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray()) == null
	ok = ok and core.last_error() == "no_data" and core.can_enter("title_0", PackedInt32Array([0])) == "no_data"
	core.free()
	return ok


func test_an_invalid_team_is_refused() -> bool:
	var core := _koromon("refused")
	var ok := core.begin_battle("title_0", PackedInt32Array([5]), PackedStringArray()) == null
	ok = ok and core.last_error() == "no_such_digimon"
	ok = ok and core.begin_battle("title_1", PackedInt32Array([0]), PackedStringArray()) == null
	ok = ok and core.last_error() == "not_today"
	ok = ok and core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray(["bold"])) == null
	ok = ok and core.last_error().contains("bold")
	ok = ok and core.can_enter("title_0", PackedInt32Array([0, 0])) == "repeated"
	ok = ok and core.can_enter("title_0", PackedInt32Array()) == "no_team" and not core.paused
	core.free()
	# a Botamon cannot fight (stage 1): the offer says so
	var botamon := Layers.core_on(Layers.write(Files._fresh("battle_botamon").path_join("layers")))
	botamon.start_new()
	var spring: Array = botamon.offers().filter(func(o: Dictionary) -> bool: return o["id"] == "title_0")
	ok = ok and spring.size() == 1 and spring[0]["refusal"] == "stage" and spring[0]["team"].is_empty()
	botamon.free()
	return ok


## The same battle played to the end at once and at 4× frame by frame: the same events and the same end. Abandoning
## the first leaves the farm as it was, so the second begin_battle gives the same battle.
func test_skip_and_4x_give_the_same_battle() -> bool:
	var core := _koromon("same")
	var first := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray(["special"]))
	var ok := first != null and core.paused
	if not ok:
		core.free()
		return false
	var a := _play(first)
	core.abandon_battle(first)
	ok = ok and not core.paused
	var second := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray(["special"]))
	var b := _play(second, 4)
	ok = ok and a["over"].size() == 1 and b["over"].size() == 1 and a["over"] == b["over"]
	ok = ok and not a["events"].is_empty() and a["events"] == b["events"]
	var end: Dictionary = a["over"][0]
	ok = ok and end.has("won") and end["fighters"].size() == 1 and end["fighters"][0]["digimon"] == 0

	core.abandon_battle(second)
	first.free()
	second.free()
	core.free()
	return ok


## The move's element rides on each event (the scene's particles): the fixture's specials are heat, the normal
## moves have none. TP 200 and HP 9999 make a battle long enough for the TP budget to pay for a special (30 each;
## the budget is a share of the max TP that grows with the phase).
func test_events_carry_the_element() -> bool:
	var core := _koromon("element", {'"tp": 11,': '"tp": 200,', '"max_tp": 11,': '"max_tp": 200,',
		'"hp": 320,': '"hp": 9999,', '"max_hp": 320,': '"max_hp": 9999,'})
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray(["special"]))
	var events: Array = _play(battle)["events"]
	var blast: Array = events.filter(func(e: Dictionary) -> bool: return e["move"] == "koromon_special")
	var plain: Array = events.filter(func(e: Dictionary) -> bool: return e["move"] == "koromon_normal")
	var ok := not blast.is_empty() and blast.all(func(e: Dictionary) -> bool: return e.get("element") == "heat")
	ok = ok and not plain.is_empty() and plain.all(func(e: Dictionary) -> bool: return e.get("element") == "none")
	if not ok:
		print("elements: %d specials, %d normal" % [blast.size(), plain.size()])
	core.abandon_battle(battle)
	battle.free()
	core.free()
	return ok


func test_snapshot_and_speed() -> bool:
	var core := _koromon("snapshot")
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	var s := battle.snapshot()
	var fighters: Array = s.get("fighters", [])
	var ok: bool = s["ticks"] == 0 and s["seconds_left"] == 120 and not s["over"] and fighters.size() == 4
	var me: Dictionary = fighters[0] if fighters.size() > 0 else {}
	for key in ["side", "slot", "species", "sprite_base", "name", "x", "y", "hp", "tp", "max_hp", "max_tp", "anim",
			"down", "status", "buff", "strategy"]:
		ok = ok and me.has(key)
	ok = ok and me["species"] == "koromon" and me["name"] == "KOROMON" and me["sprite_base"] == "m_koromon"
	ok = ok and me["x"] is float and me["side"] == 0 and fighters[1]["side"] == 1 and me["strategy"] == "normal"
	battle.speed = 3  # not 1, 2 or 4: unchanged
	ok = ok and battle.speed == 1
	battle.speed = 2
	battle.advance(0.5)  # 60 ticks
	ok = ok and battle.snapshot()["ticks"] == 60
	core.abandon_battle(battle)
	battle.free()
	core.free()
	return ok


func test_finish_changes_the_record_and_saves() -> bool:
	var dir := Files._fresh("battle_finish")
	var core := Layers.core_as(dir, "koromon", 2)
	var events := []
	core.event.connect(func(kind: String, digimon: int) -> void: events.append([kind, digimon]))
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	var end := core.finish_battle(battle)  # not over: played to the end first
	var won: bool = end.get("won", false)
	var ok: bool = end.get("refusal", "?") == "" and battle.is_over() and not core.paused
	var f: Dictionary = end["fighters"][0] if end.get("fighters", []).size() == 1 else {}
	ok = ok and f.get("digimon", -1) == 0 and f["battles"] == 1 and f["wins"] == (1 if won else 0)
	ok = ok and end["fee"] == 100 and end["prize"] == (1000 if won else 0)
	ok = ok and end["title"] == ("title_0" if won else "") and events.has(["fought", 0])
	var s := core.snapshot()
	ok = ok and s["digimon"][0]["battles"] == 1 and s["money"] == 10000 - 100 + (1000 if won else 0)
	ok = ok and s["titles_won"].size() == (1 if won else 0)
	ok = ok and Files._read(dir.path_join("farm.json")).contains('"battles": 1')
	# the same battle cannot be finished twice
	ok = ok and core.finish_battle(battle)["refusal"] == "no_battle"
	battle.free()
	core.free()
	return ok


# Review Focus 4: the deadline falls inside the battle's minutes (the Koromon's 5760, stage clock at 5755): the
# Digimon evolves or goes back to an egg after the result, and the result still reports what the battle did to it
# (one battle more), not the new form's counters
func test_finish_reports_the_battle_when_the_deadline_falls_inside() -> bool:
	var core := _koromon("deadline", {'"stage_clock": 13,': '"stage_clock": 5755,'})
	var events := []
	core.event.connect(func(kind: String, digimon: int) -> void: events.append(kind))
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	var end := core.finish_battle(battle)
	var won: bool = end.get("won", false)
	var f: Dictionary = end["fighters"][0] if end.get("fighters", []).size() == 1 else {}
	var ok: bool = end.get("refusal", "?") == "" and (events.has("evolved") or events.has("lost"))
	ok = ok and f.get("battles", -1) == 1 and f.get("wins", -1) == (1 if won else 0)
	ok = ok and core.snapshot()["digimon"][0]["battles"] == 0  # the new form (or the egg) starts again
	if not ok:
		push_error("deadline in battle: %s %s %s" % [events, f, core.snapshot()["digimon"][0].get("battles")])
	battle.free()
	core.free()
	return ok


# Review Focus 4: a battle left half way changes nothing: farm.json byte for byte, and the next begin_battle is the
# same battle.
func test_abandon_changes_nothing() -> bool:
	var dir := Files._fresh("battle_abandon")
	var core := Layers.core_as(dir, "koromon", 2)
	var saved := FileAccess.get_file_as_bytes(dir.path_join("farm.json"))
	var before := core.snapshot()
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	var events := []
	battle.battle_event.connect(func(e: Dictionary) -> void: events.append(e))
	for frame in 300:
		battle.advance(1.0 / 60.0)
	core.abandon_battle(battle)
	var ok := not core.paused and FileAccess.get_file_as_bytes(dir.path_join("farm.json")) == saved
	ok = ok and core.snapshot() == before
	var again := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	var replay := []
	again.battle_event.connect(func(e: Dictionary) -> void: replay.append(e))
	for frame in 300:
		again.advance(1.0 / 60.0)
	ok = ok and not events.is_empty() and replay == events
	core.abandon_battle(again)
	battle.free()
	again.free()
	core.free()
	return ok


func test_one_battle_at_a_time() -> bool:
	var core := _koromon("busy")
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	var ok := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray()) == null
	ok = ok and core.last_error() == "busy"
	core.abandon_battle(battle)
	var next := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	ok = ok and next != null
	core.abandon_battle(next)
	battle.free()
	next.free()
	core.free()
	return ok


func test_rest_and_wake() -> bool:
	var core := _koromon("rest", {'"hp": 320,': '"hp": 100,'})
	var events := []
	core.event.connect(func(kind: String, digimon: int) -> void: events.append([kind, digimon]))
	var ok := core.wake(0) == "not_resting" and core.rest(0) == "" and events.has(["rested", 0])
	ok = ok and core.snapshot()["digimon"][0]["resting"] and core.rest(0) == "resting"
	ok = ok and core.can_enter("title_0", PackedInt32Array([0])) == "resting"
	ok = ok and core.wake(0) == "" and events.has(["woke", 0]) and not core.snapshot()["digimon"][0]["resting"]
	ok = ok and core.rest(7) == "no_such_digimon"
	core.free()
	return ok
