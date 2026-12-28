extends RefCounted
## FarmCore's cages: the list, buying, upgrading, placing, storing and moving house (docs/plano-remake-fazenda.md,
## task 3), on the invented layers of cage_layers.gd.

const Layers := preload("res://tests/cage_layers.gd")
const Growth := preload("res://tests/growth_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _core(name: String, count := 2, edits := {}) -> FarmCore:
	return Layers.core_with(Files._fresh("cages_" + name), count, edits)


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("cage core: %s" % [what])
	return ok


func _ids(core: FarmCore) -> Array:
	return core.cages()["list"].map(func(r: Dictionary) -> String: return r["id"])


func test_the_list() -> bool:
	var core := _core("list")
	var all: Dictionary = core.cages()
	var ok := _check(all["cells"] == 4 and all["used"] == 4, all)
	ok = _check(_ids(core) == ["waiting_room", "empty_lot", "playground", "mini_infirmary", "volcano", "beach", "zoo",
		"gym"], _ids(core)) and ok
	var room := Layers.row(core, "waiting_room")
	ok = _check(room["owned"] and room["placed"] and room["living"] == 2 and room["capacity"] == 8 and
		room["buy_refusal"] == "fixed" and room["upgrade_refusal"] == "fixed", room) and ok
	var volcano := Layers.row(core, "volcano")
	ok = _check(not volcano["owned"] and volcano["price"] == 900 and volcano["buy_refusal"] == "" and
		volcano["cells"] == 3 and volcano["likes"] == ["machine", "dragon"] and volcano["trains"] == ["attack"],
		volcano) and ok
	var lot := Layers.row(core, "empty_lot")
	ok = _check(lot["upgrade"] == 101 and lot["upgrade_refusal"] == "rank_too_low" and lot["upgrade_rank"] == 6, lot) and ok
	var gym := Layers.row(core, "gym")
	ok = _check(gym["buy_refusal"] == "not_on_sale" and gym["unlock"] == "title" and gym["title_name"] == "Bloom Cup",
		gym) and ok
	var bed := Layers.row(core, "mini_infirmary")
	ok = _check(bed["timed"] == [{"kind": "hp", "amount": 30, "every": 5}] and not bed["keeper"] and
		Layers.row(core, "zoo")["keeper"], bed) and ok
	core.free()
	return ok


func test_buy_store_and_place() -> bool:
	var core := _core("buy")
	var told := [0]
	core.snapshot_updated.connect(func(_s: Dictionary) -> void: told[0] += 1)
	var ok := _check(core.buy_cage("beach") == "" and core.money() == 9300 and told[0] == 1, core.money())
	ok = _check(Layers.row(core, "beach")["owned"] and not Layers.row(core, "beach")["placed"] and
		Layers.row(core, "beach")["place_refusal"] == "no_space", "no room yet") and ok
	ok = _check(core.move_home(0, "beach") == "no_such_cage" and core.place_cage("beach") == "no_space", "stored") and ok
	ok = _check(core.store_cage("waiting_room") == "fixed" and core.store_cage("empty_lot") == "", "store") and ok
	ok = _check(core.train(0, "empty_lot")["refusal"] == "no_such_facility" and
		core.facilities().all(func(f: Dictionary) -> bool: return f["id"] != "empty_lot"), "no training there") and ok
	ok = _check(core.place_cage("beach") == "" and core.snapshot()["cages"].map(func(c: Dictionary) -> String:
		return c["id"]) == ["waiting_room", "playground", "mini_infirmary", "beach"], core.snapshot()["cages"]) and ok
	ok = _check(core.move_home(1, "beach") == "" and core.move_home(1, "beach") == "already" and
		core.move_home(7, "beach") == "no_such_digimon" and core.move_home(-1, "beach") == "no_such_digimon", "move") and ok
	var again := Layers.core_on("user://test_save_cages_buy")
	var d: Dictionary = again.snapshot()["digimon"][1]
	ok = _check(d["home"] == "beach" and d["home_name"] == "Beach" and d["cage"]["living"] == 1 and
		d["cage"]["capacity"] == 2 and again.money() == 9300, d) and ok
	ok = _check(core.buy_cage("volcano") == "" and core.buy_cage("volcano") == "owned" and
		core.buy_cage("zoo") == "not_on_sale" and core.buy_cage("nothing") == "no_such_cage", "the rest") and ok
	again.free()
	core.free()
	return ok


func test_upgrade() -> bool:
	var core := _core("upgrade", 1, {'"rank": 0': '"rank": 6'})
	var ok := _check(core.upgrade_cage("empty_lot") == "" and core.money() == 9899 and
		Layers.row(core, "empty_lot")["level"] == 1, core.money())
	ok = _check(Layers.row(core, "empty_lot")["upgrade"] == 152 and core.upgrade_cage("empty_lot") == "rank_too_low",
		Layers.row(core, "empty_lot")) and ok
	ok = _check(core.upgrade_cage("volcano") == "not_owned", "not owned") and ok
	core.free()
	return ok


func test_the_dirt_is_the_cages() -> bool:
	var core := _core("dirt", 2, {'"waste": []': '"waste": [{"digimon": 0, "species": "koromon", "minutes": 1, "cage": "waiting_room"}]'})
	var list: Array = core.snapshot()["digimon"]
	var ok := _check(list[0]["waste"] == 1 and list[1]["waste"] == 1 and list[1]["dirt"] == 1, list[1])
	var room := func() -> Dictionary: return core.snapshot()["cages"].filter(func(c: Dictionary) -> bool: return c["id"] == "waiting_room")[0]
	core.move_home(0, "playground")
	core.move_home(1, "playground")
	ok = _check(room.call()["waste"] == 1, "it stays with nobody there") and ok
	core.move_home(0, "waiting_room")
	core.move_home(1, "waiting_room")
	ok = _check(core.clean(1) == "" and core.snapshot()["digimon"][0]["dirt"] == 0, "cleaned for both") and ok
	ok = _check(room.call()["waste"] == 0, "clean") and ok
	core.free()
	return ok


## Without a shop, and without any layer: the farm's own cages are there and nothing breaks.
func test_without_data() -> bool:
	var core := Growth.core(Files._fresh("cages_growth"))
	var ok := _check(core.buy_cage("volcano") == "no_data" and core.store_cage("empty_lot") == "" and
		core.cages()["list"].size() == 4, core.cages())
	core.free()
	var bare := FarmCore.new()
	bare.start_new()
	ok = _check(bare.cages()["cells"] == -1 and bare.cages()["list"].size() == 4 and
		bare.move_home(0, "playground") == "no_data" and bare.snapshot()["digimon"][0]["home"] == "waiting_room",
		bare.cages()) and ok
	bare.free()
	return ok
