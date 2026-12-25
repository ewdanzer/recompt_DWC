extends RefCounted
## HuntCore and FarmCore's hunt (docs/plano-remake-caca.md, tasks 9 and 16), on the invented layers of hunt_layers.gd.

const Layers := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const AT_540 := {'"minutes": 520': '"minutes": 540'}


## A Koromon's farm at 09:00 of the new game's day, saved in a fresh folder; `rank` written over the new game's.
func _core(name: String, rank := 0) -> FarmCore:
	var edits := AT_540.duplicate()
	edits['"rank": 0'] = '"rank": %d' % rank
	return Layers.core_as(Files._fresh("hunt_" + name), "koromon", 2, edits)


## The fight with `wild` played to its end (Skip) and told to the hunt: finish_fight's answer, {} when refused.
static func fight_through(hunt: HuntCore, wild: int) -> Dictionary:
	var battle := hunt.fight(wild)
	if battle == null:
		return {}
	battle.skip()
	var end := hunt.finish_fight(battle)
	battle.free()
	return end


func test_gates_listed() -> bool:
	var core := _core("gates")
	var gates := core.gates()
	var ok: bool = gates.size() == 3 and gates[0]["id"] == "gate_0" and gates[0]["open"] and not gates[0]["night"]
	ok = ok and gates[0]["name"] == "Meadow" and gates[0]["terrain"] == "Grass" and gates[0]["minutes"] == 480
	ok = ok and not gates[1]["open"] and gates[1]["unlock"] == "rank" and gates[1]["value"] == 2
	ok = ok and gates[2]["unlock"] == "title" and gates[2]["title_name"] == "Bloom Cup"
	ok = ok and core.can_hunt("gate_0") == "" and core.can_hunt("gate_1") == "closed"
	ok = ok and core.can_hunt("gate_9") == "no_such_gate"
	if not ok:
		push_error("gates: %s" % [gates])
	core.free()
	return ok


func test_begin_pauses_and_charges() -> bool:
	var core := _core("begin", 2)
	var hunt := core.begin_hunt("gate_1")
	var ok: bool = hunt != null and core.paused and core.snapshot()["money"] == 10000 - 300
	var s: Dictionary = hunt.snapshot() if hunt else {}
	ok = ok and s.get("gate", "") == "gate_1" and s["wild"].size() > 0 and s["minutes_left"] == 480
	ok = ok and s["capacity"] == 96 and s["capacity_used"] == 12 and s["card_slots"] == 5 and s["card_used"] == 0
	ok = ok and s["wild"][0]["name"] != "" and s["wild"][0]["sprite_base"].begins_with("m_")
	# rank 2 takes up to stage 4: the hills' Numemon and Monzaemon are none too strong
	ok = ok and s["wild"].all(func(w: Dictionary) -> bool: return not w["too_strong"] and not w["down"])
	ok = ok and s["wild"].all(func(w: Dictionary) -> bool: return w["can_fight"])
	ok = ok and s["partner"]["index"] == 0 and s["partner"]["species"] == "koromon" and not s["partner"]["down"]
	ok = ok and s["partner"]["tp"] == 11 and s["partner"]["sprite_base"] == "m_koromon" and not s["fighting"]
	if not ok:
		push_error("begin: %s" % [s])
	core.finish_hunt(hunt, PackedInt32Array())
	if hunt:
		hunt.free()
	core.free()
	return ok


func test_fight_and_scan() -> bool:
	var dir := Files._fresh("hunt_capture")
	var edits := AT_540.duplicate()
	edits.merge(Layers.STRONG)
	var core := Layers.core_as(dir, "koromon", 2, edits)
	var hunt := core.begin_hunt("gate_0")
	var ok: bool = hunt.action(0) == {"fight": "", "scan": "not_down"} and hunt.scan(0) == "not_down"
	var minutes: int = hunt.snapshot()["minutes_left"]
	var battle := hunt.fight(0)
	ok = ok and battle != null and not battle.is_replay() and hunt.snapshot()["fighting"]
	var fighters: Array = battle.snapshot()["fighters"] if battle else []
	ok = ok and fighters.size() == 2 and fighters[0]["species"] == "koromon" and fighters[0]["hp"] == 9000
	hunt.advance(10.0)  # the hunt's clock waits for the fight
	ok = ok and hunt.snapshot()["minutes_left"] == minutes
	if battle:
		battle.skip()
	var fought := hunt.finish_fight(battle)
	ok = ok and fought.get("refusal", "?") == "" and fought["won"] and fought["wild"] == 0 and fought["wild_hp"] == 0
	ok = ok and fought["down"] and not fought["partner_down"] and not fought["over"] and not hunt.snapshot()["fighting"]
	ok = ok and hunt.snapshot()["minutes_left"] == minutes - 10 and hunt.snapshot()["wild"][0]["down"]
	ok = ok and hunt.action(0) == {"fight": "down", "scan": ""}
	ok = ok and hunt.scan(0) == ""
	var s := hunt.snapshot()
	ok = ok and s["card"] == [0] and s["wild"][0]["caught"] and s["card_used"] == 12
	var species: String = s["wild"][0]["species"]
	var end := core.finish_hunt(hunt, PackedInt32Array([0]))
	ok = ok and end.get("refusal", "?") == "" and end["arrived"] == [1]
	ok = ok and core.snapshot()["digimon"].size() == 2 and core.snapshot()["digimon"][1]["species"] == species
	ok = ok and not core.paused
	var saved: Variant = JSON.parse_string(Files._read(dir.path_join("farm.json")))
	ok = ok and saved is Dictionary and saved["farm"]["digimon"].size() == 2
	ok = ok and end["events"].any(func(e: Dictionary) -> bool: return e["kind"] == "caught" and e["digimon"] == 1)
	if not ok:
		push_error("capture: %s %s" % [s, end])
	hunt.free()
	core.free()
	return ok


# Review Focus 2: the bridge's calls out of order
func test_out_of_order() -> bool:
	var core := _core("order")
	var hunt := core.begin_hunt("gate_0")
	var ok: bool = hunt.scan(0) == "not_down" and hunt.scan(-1) == "no_such_wild"
	var stray := BattleCore.new()
	ok = ok and hunt.finish_fight(stray)["refusal"] == "no_fight" and hunt.finish_fight(null)["refusal"] == "no_fight"
	var fight := hunt.fight(0)
	ok = ok and fight != null and hunt.fight(1) == null and hunt.last_refusal() == "busy"
	ok = ok and hunt.scan(1) == "busy" and hunt.action(1) == {"fight": "busy", "scan": "busy"}
	ok = ok and hunt.finish_fight(stray)["refusal"] == "no_fight"
	ok = ok and hunt.finish_fight(fight)["refusal"] == "not_over" and hunt.snapshot()["fighting"]
	if fight:
		fight.skip()
	ok = ok and hunt.finish_fight(fight)["refusal"] == "" and hunt.finish_fight(fight)["refusal"] == "no_fight"
	stray.free()
	if fight:
		fight.free()
	ok = ok and core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray()) == null
	ok = ok and core.last_error() == "busy" and core.can_hunt("gate_0") == "busy"
	ok = ok and core.begin_hunt("gate_0") == null and core.last_error() == "busy"
	var other := HuntCore.new()
	ok = ok and core.finish_hunt(other, PackedInt32Array())["refusal"] == "no_hunt"
	ok = ok and core.finish_hunt(hunt, PackedInt32Array([3]))["refusal"] == "bad_keep" and core.paused
	ok = ok and core.finish_hunt(hunt, PackedInt32Array())["refusal"] == ""
	ok = ok and core.finish_hunt(hunt, PackedInt32Array())["refusal"] == "no_hunt"
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	ok = ok and battle != null and core.begin_hunt("gate_0") == null and core.last_error() == "busy"
	core.abandon_battle(battle)
	if battle:
		battle.free()
	other.free()
	hunt.free()
	core.free()
	return ok


# Review Focus 1: a save in the middle of a hunt keeps the fee paid and the clock of before it; the hunt still ends
func test_save_mid_hunt() -> bool:
	var dir := Files._fresh("hunt_save")
	var edits := AT_540.duplicate()
	edits['"rank": 0'] = '"rank": 2'
	var core := Layers.core_as(dir, "koromon", 2, edits)
	var hunt := core.begin_hunt("gate_1")
	hunt.tick(60)
	var ok: bool = core.save()
	var again := Layers.core_on(dir)
	again.start(dir)
	var s := again.snapshot()
	ok = ok and s["money"] == 9700 and s["minute_of_day"] == 540 and not again.paused
	again.free()
	var end := core.finish_hunt(hunt, PackedInt32Array())
	ok = ok and end["refusal"] == "" and core.snapshot()["minute_of_day"] == 600
	if not ok:
		push_error("save mid hunt: %s %s" % [s, end])
	hunt.free()
	core.free()
	return ok


# Review Focus 4 of the revision: a farm with no Digimon that can fight hunts nothing (and pays nothing)
func test_partner_listed() -> bool:
	var core := _core("partner")
	var listed := core.partners()
	var ok: bool = listed.size() == 1 and listed[0]["index"] == 0 and listed[0]["species"] == "koromon"
	ok = ok and listed[0]["name"] != "" and listed[0]["sprite_base"] == "m_koromon"
	ok = ok and core.can_hunt("gate_0", 0) == "" and core.can_hunt("gate_0", 5) == "no_partner"
	core.free()
	var baby := Layers.core_as(Files._fresh("hunt_baby"), "botamon", 1, AT_540)
	ok = ok and baby.partners().is_empty() and baby.can_hunt("gate_0") == "no_partner"
	ok = ok and baby.begin_hunt("gate_0") == null and baby.last_error() == "no_partner" and not baby.paused
	ok = ok and baby.can_hunt("gate_1") == "closed"
	if not ok:
		push_error("partner: %s" % [listed])
	baby.free()
	return ok
