## The last battle goes in the save (docs/desenho-remake-ordens.md, "Rever depois de fechar"): another run of the game
## replays it and may fight it again; a farm that is not the same one, or data that would play another battle, does not.
extends RefCounted

const Layers := preload("res://tests/battle_layers.gd")
const Events := preload("res://tests/test_event_core.gd")
const Fusion := preload("res://tests/test_fusion_panel.gd")
const Hunt := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


static func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		printerr("  failed: ", what)
	return ok


func _events(battle: BattleCore) -> Array:
	var events := []
	battle.battle_event.connect(func(e: Dictionary) -> void: events.append(e))
	battle.skip()
	return events


## A title fought with an order given: [the core, its events, FarmCore.last_battle()].
func _fought(dir: String) -> Array:
	var core := Layers.core_as(dir, "koromon", 2)
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	var events := []
	battle.battle_event.connect(func(e: Dictionary) -> void: events.append(e))
	for frame in 40:
		battle.advance(1.0 / 60.0)
	battle.order("retreat", 0, -1)
	battle.skip()
	core.finish_battle(battle)
	battle.free()
	return [core, events, core.last_battle()]


func _again(dir: String) -> FarmCore:
	var core := Layers.core_on(Layers.write(dir.path_join("layers")))
	core.start(dir)
	return core


## Whoever fought gets well before the game opens again.
func _heal(dir: String) -> void:
	var path := dir.path_join("farm.json")
	var text: String = Files._read(path)
	for what: String in ["injured", "sick", "near_death"]:
		text = text.replace('"%s": true' % what, '"%s": false' % what)
	Files._write(path, text.replace('"hp": 0,', '"hp": 100,'))


func test_replayed_after_closing_the_game() -> bool:
	var dir := Files._fresh("kept_replay")
	var made := _fought(dir)
	made[0].free()
	var core := _again(dir)
	var ok := _check(not made[2].is_empty() and core.last_battle() == made[2], [core.last_battle(), made[2]])
	var replay := core.replay_battle()
	ok = _check(replay != null and replay.is_replay() and replay.snapshot()["fighters"][0]["name"] == "KOROMON", "replay") and ok
	if replay != null:
		ok = _check(_events(replay) == made[1], "the same events") and ok
		replay.free()
	core.save()  # and it stays through the next saves
	core.free()
	core = _again(dir)
	ok = _check(core.last_battle() == made[2], "kept by the next save") and ok
	core.free()
	return ok


## A practice of the last two of a farm, 3 against 2; Digimon 0 and 1 become one, and those are now 2 and 1.
func test_fought_again_after_closing_the_game() -> bool:
	var core: FarmCore = Fusion.new()._core("kept_rematch", ["koromon", "tokomon", "koromon", "koromon"])
	var dir := "user://test_save_fusion_kept_rematch"
	var battle := core.begin_practice(PackedInt32Array([3]), PackedInt32Array([2]), PackedStringArray(["special"]),
		PackedStringArray(), 0)
	var ok := _check(battle != null, core.last_error())
	if battle == null:
		return false
	battle.skip()
	core.finish_battle(battle)
	battle.free()
	ok = _check(core.fuse(0, 1)["refusal"] == "", "fused") and ok
	var want := core.last_battle()
	core.free()
	var kept: Dictionary = JSON.parse_string(Files._read(dir.path_join("farm.json")))["last_battle"]
	ok = _check(kept["sides"][0][0]["digimon"] == 2 and kept["sides"][1][0]["digimon"] == 1, kept["sides"]) and ok
	_heal(dir)
	core = Hunt.core_on(dir)
	core.start(dir)
	ok = _check(core.last_battle() == want and core.rematch_refusal() == "", [core.last_battle(), core.rematch_refusal()]) and ok
	var again := core.rematch()
	ok = _check(again != null and again.snapshot()["fighters"].size() == 2, core.last_error()) and ok
	if again != null:
		core.abandon_battle(again)
		again.free()
	core.free()
	return ok


func test_the_battle_data_may_come_after_the_save() -> bool:
	var dir := Files._fresh("kept_late")
	var made := _fought(dir)
	made[0].free()
	var paths := Layers.write(dir.path_join("layers"))
	var core := FarmCore.new()
	core.species_json = paths["species"]
	core.set_growth_json(paths["evolutions"], paths["facilities"], paths["rules"])
	core.start(dir)
	var ok := _check(core.last_battle().is_empty(), "nothing to fight with yet")
	core.save()
	core.set_battle_json(paths["battle"], paths["titles"])
	ok = _check(core.last_battle() == made[2], core.last_battle()) and ok
	core.free()
	return ok


## With other data the battle would be another: it is not offered, and comes back with the data it was fought on.
func test_other_data_does_not_replay_another_battle() -> bool:
	var dir := Files._fresh("kept_other")
	var made := _fought(dir)
	made[0].free()
	var paths := Layers.write(dir.path_join("layers"))
	var text := FileAccess.get_file_as_string(paths["battle"])
	var other := RegEx.create_from_string('"power": *\\d+').sub(text, '"power": 1', true)
	var ok := _check(other != text, "the moves changed")
	Files._write(paths["battle"], other)
	var core := Layers.core_on(paths)
	core.start(dir)
	ok = _check(core.last_battle().is_empty() and core.replay_battle() == null, "not offered") and ok
	core.save()
	Files._write(paths["battle"], text)
	core.set_battle_json(paths["battle"], paths["titles"])
	ok = _check(core.last_battle() == made[2], "back with its data") and ok
	core.free()
	return ok


func test_a_broken_battle_does_not_break_the_farm() -> bool:
	var dir := Files._fresh("kept_broken")
	var made := _fought(dir)
	var money: int = made[0].snapshot()["money"]
	made[0].free()
	var path := dir.path_join("farm.json")
	Files._write(path, FileAccess.get_file_as_string(path).replace('"seed": "', '"seed": "x'))
	var core := _again(dir)
	var ok := _check(core.snapshot()["money"] == money and core.last_battle().is_empty(), core.last_battle())
	ok = _check(not DirAccess.get_files_at(dir).has("farm.broken-1.json"), "the save is not set aside") and ok
	core.free()
	return ok


func test_another_farm_has_not_fought_it() -> bool:
	var dir := Files._fresh("kept_new")
	var made := _fought(dir)
	made[0].start_new_game(Files._fresh("kept_new_other"))
	var ok := _check(made[0].last_battle().is_empty() and made[0].replay_battle() == null, "a new game")
	made[0].start(dir)
	ok = _check(made[0].last_battle() == made[2], "its own farm again") and ok
	made[0].start(Files._fresh("kept_new_empty"))
	ok = _check(made[0].last_battle().is_empty(), "an empty folder") and ok
	made[0].free()
	return ok


## Not to be played with this data, it still follows who leaves the farm, and comes back with its data.
func test_one_left_while_the_battle_was_kept() -> bool:
	var core: FarmCore = Fusion.new()._core("kept_left", ["koromon", "tokomon", "koromon", "koromon"])
	var dir := "user://test_save_fusion_kept_left"
	var battle := core.begin_practice(PackedInt32Array([3]), PackedInt32Array([2]), PackedStringArray(), PackedStringArray(), 0)
	battle.skip()
	core.finish_battle(battle)
	battle.free()
	var want := core.last_battle()
	core.free()
	core = Hunt.core_on(dir)
	core.set_battle_json("", "")
	core.set_fusions_json(dir.path_join("fusions.json"))
	core.start(dir)
	var ok := _check(core.last_battle().is_empty() and core.fuse(0, 1)["refusal"] == "", "fused without the data")
	core.free()
	_heal(dir)
	core = Hunt.core_on(dir)
	core.start(dir)
	ok = _check(core.last_battle() == want and core.rematch_refusal() == "", [core.last_battle(), core.rematch_refusal()]) and ok
	core.free()
	return ok


## The save in the middle of an event is the farm of before it: so is its last battle.
func test_an_event_under_way_keeps_the_battle_of_before() -> bool:
	var made: Array = Events.new()._farm("kept")
	var core: FarmCore = made[1]
	var battle := core.begin_event("event_qualifiers", PackedInt32Array([0]), PackedStringArray())
	var ok := _check(not core.finish_round(battle)["over"], "a round to go")
	battle.free()
	core.save()
	core.free()
	core = _again(made[0])
	ok = _check(core.last_battle().is_empty(), core.last_battle()) and ok
	core.free()
	return ok


## The match menu offers it again as well as its replay, from the farm as the game opens it.
func test_the_menu_fights_it_again() -> bool:
	TranslationServer.set_locale("pt")
	var core: FarmCore = Fusion.new()._core("kept_menu", ["koromon", "koromon"])
	var dir := "user://test_save_fusion_kept_menu"
	var tree := Engine.get_main_loop() as SceneTree
	var menu: MatchMenu = load("res://ui/match_menu.tscn").instantiate()
	tree.root.add_child(menu)
	menu.open(core)
	var ok := _check(menu.shown()["rematch"] == "", "none yet")
	menu.close()
	var battle := core.begin_practice(PackedInt32Array([1]), PackedInt32Array([0]), PackedStringArray(), PackedStringArray(), 0)
	battle.skip()
	core.finish_battle(battle)
	battle.free()
	core.free()
	_heal(dir)
	core = Hunt.core_on(dir)
	core.start(dir)
	menu.open(core)
	await tree.process_frame
	ok = _check(core.rematch_refusal() == "" and menu.shown()["rematch"] == "Revanche", menu.shown()) and ok
	var started := []
	menu.battle_started.connect(func(b: BattleCore, o: Dictionary) -> void: started.append([b, o]))
	menu.rematch()
	ok = _check(started.size() == 1 and started[0][0] != null and not started[0][0].is_replay()
		and started[0][1].get("practice", false) and core.paused and not menu.visible, started) and ok
	for s: Array in started:
		core.abandon_battle(s[0])
		s[0].free()
	menu.open(core)
	menu.choose("practice")
	ok = _check(menu.shown()["rematch"] == "", "only on the list") and ok
	menu.free()
	core.free()
	return ok
