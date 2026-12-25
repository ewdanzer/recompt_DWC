extends RefCounted
## FarmCore's events (docs/plano-remake-campeonato.md, task 6): the qualifiers and the championship through the bridge,
## on the invented layers of battle_layers.gd (rounds of 2, 2 and 1 teams; prize 5 000).

const Layers := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
## a Koromon too strong to lose (as test_battle_core's test_abandoned_battle_is_not_the_last)
const STRONG := {'"hp": 320,': '"hp": 9999,', '"max_hp": 320,': '"max_hp": 9999,', '"attack": 10,': '"attack": 400,',
	'"defense": 11,': '"defense": 400,', '"speed": 11,': '"speed": 400,'}
const EVENT_DAY_MINUTES := (2 * 8 + 4) * 1440 + 480  ## autumn day 5 at 08:00


## The farm's folder and a FarmCore whose Koromon is strong, on autumn day 5 of `year` with `classification`.
func _farm(name: String, year := 0, classification := 1) -> Array:
	var dir := Files._fresh("event_" + name)
	var edits := STRONG.duplicate()
	edits['"minutes": 520,'] = '"minutes": %d,' % EVENT_DAY_MINUTES  # the new game's clock (nothing else is at 520)
	edits['"year": 0'] = '"year": %d' % year
	edits['"classification": 0'] = '"classification": %d' % classification
	return [dir, Layers.core_as(dir, "koromon", 2, edits)]


func _offer(core: FarmCore, id: String) -> Dictionary:
	for o: Dictionary in core.offers():
		if o["id"] == id:
			return o
	return {}


func _saved_farm(dir: String) -> Dictionary:
	var saved: Variant = JSON.parse_string(FileAccess.get_file_as_string(dir.path_join("farm.json")))
	return saved["farm"] if saved is Dictionary else {}


func test_an_event_through_the_bridge() -> bool:
	var core: FarmCore = _farm("bridge")[1]
	var offer := _offer(core, "event_qualifiers")
	var ok: bool = offer.get("event", false) == true and int(offer.get("rounds", 0)) == 3 and offer["refusal"] == ""
	ok = ok and offer["rivals"] == [] and int(core.snapshot().get("classification", -1)) == 1
	var battle := core.begin_event("event_qualifiers", PackedInt32Array([0]), PackedStringArray())
	ok = ok and battle != null and core.paused
	var states := []
	var last := {}
	for round in 3:
		if battle == null:
			break
		var r := core.finish_round(battle)
		battle.free()
		battle = null
		ok = ok and r["refusal"] == "" and r["won"] and int(r["round"]) == round and int(r["rounds"]) == 3
		ok = ok and r["fighters"].size() == 1
		if round < 2:
			var state := core.event_state()
			states.append(state)
			ok = ok and not r["over"] and int(state.get("round", -1)) == round + 1 and core.paused
			ok = ok and String(state.get("next", {}).get("name", "")).begins_with("Team ")
			ok = ok and state.get("team", []).size() == 1 and int(state["team"][0]["max_hp"]) == 9999
			battle = core.next_round()
			ok = ok and battle != null
		else:
			last = r
	ok = ok and last.get("over", false) and int(last.get("prize", 0)) == 5000
	ok = ok and last.get("qualified", "") == "championship" and last.get("champion", true) == false
	ok = ok and int(core.snapshot()["classification"]) == 2 and not core.paused and core.event_state().is_empty()
	ok = ok and core.last_battle().get("offer", "") == "event_qualifiers"
	if not ok:
		print("bridge: offer %s states %s last %s" % [offer, states, last])
	core.free()
	return ok


## Review Focus 2: calls out of order are refused and change nothing.
func test_out_of_order_calls() -> bool:
	var core: FarmCore = _farm("order")[1]
	var ok: bool = core.give_up().get("refusal", "") == "no_event" and core.next_round() == null
	ok = ok and core.last_error() == "no_event"
	var battle := core.begin_event("event_qualifiers", PackedInt32Array([0]), PackedStringArray())
	ok = ok and battle != null
	ok = ok and core.begin_event("event_qualifiers", PackedInt32Array([0]), PackedStringArray()) == null
	ok = ok and core.last_error() == "busy"
	ok = ok and core.begin_battle("free:0", PackedInt32Array([0]), PackedStringArray()) == null
	ok = ok and core.last_error() == "busy"
	ok = ok and core.next_round() == null and core.last_error() == "busy"  # its round is under way
	ok = ok and core.finish_battle(battle)["refusal"] == "no_battle" and core.paused  # not a finish_battle's battle
	var r := core.finish_round(battle)
	ok = ok and r["refusal"] == "" and not r["over"]
	ok = ok and core.finish_round(battle)["refusal"] == "no_battle"
	battle.free()
	var next := core.next_round()
	ok = ok and next != null and core.event_state()["round"] == 1
	var up := core.give_up()
	ok = ok and up["refusal"] == "" and up["over"] and not core.paused
	ok = ok and core.next_round() == null and core.last_error() == "no_event"
	ok = ok and core.give_up()["refusal"] == "no_event" and core.finish_round(next)["refusal"] == "no_battle"
	if next != null:
		next.free()
	core.free()
	return ok


## Review Focus 1: the game closed in the middle of the event keeps the farm of before the entry.
func test_saving_in_the_middle() -> bool:
	var made := _farm("middle")
	var dir: String = made[0]
	var core: FarmCore = made[1]
	var before := core.snapshot()
	var battle := core.begin_event("event_qualifiers", PackedInt32Array([0]), PackedStringArray())
	core.finish_round(battle)
	battle.free()
	var ok: bool = core.save()
	var saved := _saved_farm(dir)
	ok = ok and int(saved["clock"]["minutes"]) == int(before["minutes"]) and int(saved["money"]) == int(before["money"])
	ok = ok and int(saved["digimon"][0]["battles"]) == 0 and int(saved["classification"]) == 1
	for round in 2:
		battle = core.next_round()
		core.finish_round(battle)
		battle.free()
	saved = _saved_farm(dir)
	ok = ok and int(saved["classification"]) == 2 and int(saved["digimon"][0]["battles"]) == 3
	ok = ok and int(saved["money"]) == int(before["money"]) + 5000
	if not ok:
		print("middle: before %s saved %s" % [before, saved])
	core.free()
	return ok


func test_giving_up_through_the_bridge() -> bool:
	var core: FarmCore = _farm("give_up")[1]
	var money := int(core.snapshot()["money"])
	var battle := core.begin_event("event_qualifiers", PackedInt32Array([0]), PackedStringArray())
	core.finish_round(battle)
	battle.free()
	var r := core.give_up()
	var ok: bool = r["refusal"] == "" and r["over"] and int(r["prize"]) == 0 and r["qualified"] == ""
	ok = ok and int(r["round"]) == 1 and not core.paused and int(core.snapshot()["money"]) == money
	ok = ok and int(core.snapshot()["classification"]) == 1
	# abandoning a round is giving up
	var next := core.begin_event("event_qualifiers", PackedInt32Array([0]), PackedStringArray())
	core.abandon_battle(next)
	ok = ok and not core.paused and core.event_state().is_empty() and core.next_round() == null
	if next != null:
		next.free()
	core.free()
	return ok


func test_not_qualified() -> bool:
	var core: FarmCore = _farm("not_qualified", 0, 0)[1]
	var ok: bool = core.can_enter("event_qualifiers", PackedInt32Array([0])) == "not_qualified"
	ok = ok and _offer(core, "event_qualifiers").get("refusal", "") == "not_qualified"
	ok = ok and core.begin_event("event_qualifiers", PackedInt32Array([0]), PackedStringArray()) == null
	ok = ok and core.last_error() == "not_qualified"
	core.free()
	return ok
