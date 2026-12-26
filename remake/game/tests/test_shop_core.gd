extends RefCounted
## FarmCore's shop and kit and HuntCore's items (docs/plano-remake-loja.md, task 4), on the invented layers of
## hunt_layers.gd.

const Layers := preload("res://tests/hunt_layers.gd")
const Battle := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const AT_540 := {'"minutes": 520': '"minutes": 540'}


func _core(name: String, edits := {}) -> FarmCore:
	var all := AT_540.duplicate()
	all.merge(edits)
	return Layers.core_as(Files._fresh("shop_" + name), "koromon", 2, all)


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("shop core: %s" % [what])
	return ok


func _row(core: FarmCore, id: String) -> Dictionary:
	for r: Dictionary in core.shop():
		if r["id"] == id:
			return r
	return {}


func test_without_a_shop_layer() -> bool:
	var core := Battle.core_as(Files._fresh("shop_none"), "koromon", 2)
	var ok := _check(core.shop() == [] and core.buy("food", 1) == "no_data" and core.kit_choices() == [], core.shop())
	core.set_shop_json("user://no_such_shop.json")
	ok = _check(core.shop() == [] and core.buy("food", 1) == "no_data", "missing file") and ok
	ok = _check(core.set_kit(PackedStringArray()) == "no_data", "kit") and ok
	core.free()
	return ok


func test_the_list() -> bool:
	var core := _core("list")
	var food := _row(core, "food")
	var ok := _check(core.shop().size() == 62 and food == {"id": "food", "name": "Item 0", "shelf": "care", "price": 10,
		"held": 50, "max": 99, "most": 49, "on_sale": true, "unlock": "always", "value": 0, "title_name": ""}, food)
	var rank := _row(core, "shot_b")
	ok = _check(not rank["on_sale"] and rank["unlock"] == "rank" and rank["value"] == 2, rank) and ok
	var title := _row(core, "shot_burst_a")
	ok = _check(not title["on_sale"] and title["title_name"] == "Bloom Cup", title) and ok
	core.free()
	return ok


func test_buy() -> bool:
	var core := _core("buy")
	var told := [0]
	core.snapshot_updated.connect(func(_s: Dictionary) -> void: told[0] += 1)
	var ok := _check(core.buy("food", 3) == "" and core.money() == 10000 - 30 and _row(core, "food")["held"] == 53, "food")
	ok = _check(told[0] == 1 and core.snapshot()["money"] == core.money(), "told %s" % told) and ok
	var again := Layers.core_on("user://test_save_shop_buy")
	again.start("user://test_save_shop_buy")
	ok = _check(again.money() == 9970 and _row(again, "food")["held"] == 53, "saved at once") and ok
	again.free()
	ok = _check(core.buy("ghost", 1) == "no_such_item" and core.buy("shot_b", 1) == "not_on_sale", "refusals") and ok
	ok = _check(core.buy("food", 0) == "bad_quantity" and core.buy("food", -1) == "bad_quantity", "quantity") and ok
	ok = _check(core.buy("food", 47) == "full" and core.buy("memory_card_32", 1) == "full", "full") and ok
	core.free()
	var poor := _core("poor", {'"money": 10000': '"money": 5'})
	ok = _check(poor.buy("food", 1) == "no_money" and poor.money() == 5 and _row(poor, "food")["most"] == 0, "poor") and ok
	poor.free()
	return ok


func test_busy() -> bool:
	var core := _core("busy")
	var hunt := core.begin_hunt("gate_0")
	var ok := _check(core.buy("food", 1) == "busy" and core.set_kit(PackedStringArray()) == "busy", "in a hunt")
	core.finish_hunt(hunt, PackedInt32Array())
	ok = _check(core.buy("food", 1) == "", "after it") and ok
	hunt.free()
	core.free()
	return ok


func test_kit() -> bool:
	var core := _core("kit")
	var ok := _check(core.kit() == [{"id": "shot_a", "name": "Item 16", "held": 20, "ground": "", "length": 0,
		"in_kit": true}], core.kit())
	ok = _check(core.buy("normal_bomb", 2) == "" and core.kit().size() == 2, "bought joins") and ok
	ok = _check(core.set_kit(PackedStringArray(["normal_bomb"])) == "" and core.kit().size() == 1, "set") and ok
	ok = _check(core.kit_choices().map(func(c: Dictionary) -> Array: return [c["id"], c["held"], c["in_kit"]]) ==
		[["shot_a", 20, false], ["normal_meat", 10, false], ["normal_bomb", 2, true]], core.kit_choices()) and ok
	ok = _check(core.set_kit(PackedStringArray(["stun_bomb"])) == "not_held", "not held") and ok
	ok = _check(core.set_kit(PackedStringArray(["shot_a", "shot_a"])) == "repeated", "repeated") and ok
	core.free()
	var again := Layers.core_on("user://test_save_shop_kit")
	again.start("user://test_save_shop_kit")
	ok = _check(again.kit().size() == 1 and again.kit()[0]["id"] == "normal_bomb", "saved") and ok
	again.free()
	return ok


func test_shots_in_the_hunt() -> bool:
	var core := _core("shots")
	var hunt := core.begin_hunt("gate_0")
	var hp: int = hunt.snapshot()["wild"][0]["hp"]
	var may := core.can_use_item(hunt, "shot_a", 0) == "" and core.can_use_item(hunt, "ghost", 0) == "no_item"
	var r := core.use_item(hunt, "shot_a", 0)
	var ok := _check(r["refusal"] == "" and r["bomb"] == "" and r["hits"] ==
		[{"wild": 0, "hp": hp - 10, "down": false, "status": ""}] and may and r["times"] == 1, r)
	ok = _check(hunt.snapshot()["wild"][0]["hp"] == hp - 10 and core.kit()[0]["held"] == 19, "spent") and ok
	ok = _check(core.use_item(hunt, "ghost", 0)["refusal"] == "no_item", "no item") and ok
	ok = _check(core.use_item(hunt, "shot_a", -1)["refusal"] == "no_such_wild", "no wild") and ok
	ok = _check(core.use_item(null, "shot_a", 0)["refusal"] == "no_hunt", "no hunt") and ok
	var battle := hunt.fight(0)
	ok = _check(core.use_item(hunt, "shot_a", 0)["refusal"] == "busy", "in the fight") and ok
	battle.skip()
	hunt.finish_fight(battle)
	battle.free()
	# closing the game in the hunt: the item stays spent, no Digimon came (Review Focus 3); each use saves
	var again := Layers.core_on("user://test_save_shop_shots")
	again.start("user://test_save_shop_shots")
	ok = _check(again.kit()[0]["held"] == 19 and again.snapshot()["digimon"].size() == 1, "saved in the hunt") and ok
	again.free()
	# a hunt that is not the farm's
	core.finish_hunt(hunt, PackedInt32Array())
	ok = _check(core.use_item(hunt, "shot_a", 0)["refusal"] == "no_hunt" and core.kit()[0]["held"] == 19, "old hunt") and ok
	hunt.free()
	core.free()
	return ok


func test_bomb() -> bool:
	var core := _core("bomb", Layers.with_items({"stun_bomb": 2, "sleep_shot_a": 1}))
	var hunt := core.begin_hunt("gate_0")
	var hp: int = hunt.snapshot()["wild"][1]["hp"]
	var r := core.use_item(hunt, "stun_bomb", 0)
	var ok := _check(r["refusal"] == "" and r["bomb"] == "stun_bomb" and r["hits"] == [] and r["status"] == "stun", r)
	ok = _check(hunt.snapshot()["bomb"] == "stun_bomb" and hunt.action(0)["fight"] == "fuse_lit", "lit") and ok
	ok = _check(core.use_item(hunt, "stun_bomb", 0)["refusal"] == "fuse_lit", "one at a time") and ok
	var hits := hunt.explode(PackedInt32Array([1, -1, 900]))
	ok = _check(hits == [{"wild": 1, "hp": hp - 40, "down": false, "status": "stun"}], hits) and ok
	ok = _check(hunt.snapshot()["wild"][1]["status"] == "stun" and hunt.snapshot()["bomb"] == "", "gone off") and ok
	hunt.clear_status(1)
	ok = _check(hunt.snapshot()["wild"][1]["status"] == "", "cleared") and ok
	core.finish_hunt(hunt, PackedInt32Array())
	hunt.free()
	core.free()
	return ok


func test_upgrades() -> bool:
	var core := _core("plain")
	var hunt := core.begin_hunt("gate_0")
	var ok := _check(hunt.wild_info(0) == {} and hunt.radar() == {"on": false, "wild": []} and
		hunt.snapshot()["card_capacity"] == 32, [hunt.wild_info(0), hunt.radar()])
	core.finish_hunt(hunt, PackedInt32Array())
	hunt.free()
	core.free()
	var some := _core("some", Layers.with_items({"family_analyzer": 1, "hp_analyzer": 1, "gen_radar_b": 1,
		"memory_card_64": 1}))
	hunt = some.begin_hunt("gate_0")
	var w: Dictionary = hunt.snapshot()["wild"][0]
	ok = _check(hunt.wild_info(0) == {"families": Battle.KIND[w["species"]][1], "hp": w["hp"], "max_hp": w["max_hp"]},
		hunt.wild_info(0)) and ok
	ok = _check(hunt.wild_info(-1) == {} and hunt.wild_info(900) == {}, "no such wild") and ok
	ok = _check(hunt.radar() == {"on": true, "wild": []} and hunt.snapshot()["card_capacity"] == 64, hunt.radar()) and ok
	some.finish_hunt(hunt, PackedInt32Array())
	hunt.free()
	some.free()
	var all := _core("all", Layers.with_items({"digianalyzer_o": 1, "gen_radar_a": 1}))
	hunt = all.begin_hunt("gate_0")
	var keys := hunt.wild_info(0).keys()
	keys.sort()
	ok = _check(keys == ["attack", "attribute", "defense", "families", "hp", "max_hp", "nature", "size", "speed", "stage",
		"wisdom"], keys) and ok
	w = hunt.snapshot()["wild"][0]
	ok = _check(hunt.wild_info(0)["attribute"] == Battle.KIND[w["species"]][0], "attribute") and ok
	var count: int = hunt.snapshot()["wild"].size()
	ok = _check(hunt.radar()["wild"] == range(count), hunt.radar()) and ok  # all of stage 2
	all.finish_hunt(hunt, PackedInt32Array())
	hunt.free()
	all.free()
	return ok


## The ground items through the bridge (docs/plano-remake-itens-chao.md, task 2).
func test_ground_items() -> bool:
	var core := _core("ground", Layers.with_items({"shot_a": 1, "normal_mine": 2, "poison_meat": 1, "yellow_light": 1,
		"digicatch": 1}, ["shot_a", "normal_mine"]))
	var ok := _check(core.kit().map(func(k: Dictionary) -> String: return k["ground"]) == ["", "mine"], core.kit())
	var hunt := core.begin_hunt("gate_0")
	ok = _check(core.place_item(hunt, "shot_a")["refusal"] == "no_item" and core.can_use_item(hunt, "normal_mine", 0) ==
		"no_item", "aimed and ground") and ok
	ok = _check(core.can_place_item(hunt, "yellow_light") == "not_night" and core.can_place_item(null, "normal_mine") ==
		"no_hunt", "refusals") and ok
	var mine := core.place_item(hunt, "normal_mine")
	ok = _check(mine == {"refusal": "", "index": 0, "ground": "mine", "length": 0, "reach": 0, "seconds": 0, "hold": 2,
		"status": "", "added": []} and core.kit()[1]["held"] == 1, mine) and ok
	var hp: int = hunt.snapshot()["wild"][0]["hp"]
	var hit := hunt.touch(0, 0)
	ok = _check(hit["refusal"] == "" and not hit["caught"] and hit["hit"] == {"wild": 0, "hp": maxi(0, hp - 50),
		"down": hp <= 50, "status": ""}, hit) and ok
	ok = _check(hunt.touch(0, 0)["refusal"] == "no_item" and hunt.touch(-1, 0)["refusal"] == "no_item" and
		hunt.touch(0, -1)["refusal"] == "no_such_wild", "spent") and ok
	var meat: int = core.place_item(hunt, "poison_meat")["index"]
	ok = _check(hunt.poison(1) == {} and hunt.touch(meat, 1)["hit"]["status"] == "poison", "poison") and ok
	var before: int = hunt.snapshot()["wild"][1]["hp"]
	var bite := hunt.poison(1)
	ok = _check(bite["hp"] < before and hunt.snapshot()["wild"][1]["hp"] == bite["hp"] and hunt.poison(-1) == {}, bite) and ok
	var trap: int = core.place_item(hunt, "digicatch")["index"]
	var caught := hunt.touch(trap, 2)
	ok = _check(caught["refusal"] == "" and caught["caught"] and hunt.snapshot()["card"] == [2], caught) and ok
	ok = _check(hunt.lurable() == [], "by day") and ok
	var battle := hunt.fight(1)
	ok = _check(core.place_item(hunt, "normal_mine")["refusal"] == "busy" and hunt.touch(0, 1)["refusal"] == "busy", "in a fight") and ok
	battle.skip()
	hunt.finish_fight(battle)
	battle.free()
	var again := Layers.core_on("user://test_save_shop_ground")
	again.start("user://test_save_shop_ground")
	ok = _check(again.kit()[1]["held"] == 1, "saved at each use") and ok
	again.free()
	core.finish_hunt(hunt, PackedInt32Array())
	hunt.free()
	core.free()
	return ok


func test_a_light_at_night() -> bool:
	var edits := Layers.with_items({"blue_light": 1}, ["blue_light"])
	edits['"minutes": 520'] = '"minutes": 900'  # 15:00 here is night at gate_0 (hunt_shots.gd)
	var core := Layers.core_as(Files._fresh("shop_light"), "koromon", 2, edits)
	var hunt := core.begin_hunt("gate_0")
	var ok := _check(hunt != null and hunt.snapshot()["night"], "night")
	if hunt == null:
		core.free()
		return false
	var names := hunt.lurable().map(func(s: Dictionary) -> String: return s["species"])
	ok = _check(names == ["pagumon", "numemon"], names) and ok
	var count: int = hunt.snapshot()["wild"].size()
	var light := core.place_item(hunt, "blue_light")
	var wild: Array = hunt.snapshot()["wild"]
	ok = _check(light["refusal"] == "" and light["added"] == [count, count + 1] and wild.size() == count + 2 and
		names.has(wild[count]["species"]), light) and ok
	core.finish_hunt(hunt, PackedInt32Array())
	hunt.free()
	core.free()
	return ok
