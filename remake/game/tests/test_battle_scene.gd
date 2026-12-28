extends RefCounted
## BattleScene and BattleResult (docs/plano-remake-batalha.md, task 18), and Rest and Wake on the sheet, on the
## invented layers of battle_layers.gd.

const Layers := preload("res://tests/battle_layers.gd")
const Hunt := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _koromon(name: String, edits := {}) -> FarmCore:
	return Layers.core_as(Files._fresh("scene_" + name), "koromon", 2, edits)


func _offer(core: FarmCore, id: String) -> Dictionary:
	for o: Dictionary in core.offers():
		if o["id"] == id:
			return o
	return {}


## The Spring Cup (1 against 3) on the scene, started; the scene's own clock is stopped (the test plays it).
func _scene(core: FarmCore) -> BattleScene:
	var offer := _offer(core, "title_0")
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	scene.start(core, battle, offer)
	return scene


## What finish_battle gives for the same battle played at once: a twin farm in its own folder.
func _reference(name: String) -> Dictionary:
	var core := _koromon(name)
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	battle.skip()
	var end := core.finish_battle(battle)
	battle.free()
	core.free()
	return end


## Plays `frames` frames of 1/60 s (or to the end) on the scene.
func _frames(scene: BattleScene, frames: int) -> void:
	for k in frames:
		if scene.shown()["over"]:
			return
		scene.advance(1.0 / 60.0)


func test_the_scene_opens_with_the_fighters() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("opens")
	var scene := await _scene(core)
	var s := scene.shown()
	var ok: bool = s["fighters"] == 4 and s["sprites"] == 4 and s["bars"] == 4 and s["clock"] == "2:00"
	ok = ok and s["speed"] == 1 and not s["over"] and s["log"].is_empty() and core.paused
	if not ok:
		print("battle scene: %s" % [s])
	scene.free()
	core.free()
	return ok


## The original's sheets face left: whoever has its foes to the right is turned round.
func test_the_fighters_face_each_other() -> bool:
	var core := _koromon("faces")
	var scene := await _scene(core)
	_frames(scene, 1)
	var fighters: Array = scene.battle.snapshot()["fighters"]
	var ok := scene._sprites.size() == 4
	for i in fighters.size():
		var foe := fighters.filter(func(f: Dictionary) -> bool: return f["side"] != fighters[i]["side"])
		var right := foe.all(func(f: Dictionary) -> bool: return f["x"] > fighters[i]["x"])
		var left := foe.all(func(f: Dictionary) -> bool: return f["x"] < fighters[i]["x"])
		ok = ok and (right or left) and scene._sprites[i].flip_h == right
	if not ok:
		print("battle faces: %s" % [fighters.map(func(f: Dictionary) -> Array: return [f["side"], f["x"]])])
	scene.free()
	core.free()
	return ok


func test_4x_to_the_end_shows_what_skip_gives() -> bool:
	TranslationServer.set_locale("pt")
	var reference := _reference("4x_ref")
	var core := _koromon("4x")
	var scene := await _scene(core)
	scene.cycle_speed()
	scene.cycle_speed()
	var ok: bool = scene.shown()["speed"] == 4
	_frames(scene, 2000)
	var s := scene.shown()
	ok = ok and s["over"] and scene.result() == reference and not core.paused
	var r: Dictionary = s["result"]
	ok = ok and r["visible"] and r["title"] == ("Vitória!" if reference["won"] else "Derrota")
	ok = ok and r["lines"].size() == 1 and r["lines"][0].begins_with("Koromon")
	ok = ok and r["lines"][0].contains("Batalhas +1") and r["money"].contains("Inscrição −100")
	if not ok:
		print("battle scene at 4x: %s, result %s, reference %s" % [s, scene.result(), reference])
	scene.free()
	core.free()
	return ok


func test_the_log_gets_the_events() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("log")
	var scene := await _scene(core)
	var events := []
	scene.battle.battle_event.connect(func(e: Dictionary) -> void: events.append(e))
	_frames(scene, 600)
	var log: Array = scene.shown()["log"]
	var hits: Array = events.filter(func(e: Dictionary) -> bool: return e["kind"] == "hit")
	var ok: bool = not hits.is_empty() and log.size() >= 1 and log.size() <= 5
	ok = ok and scene.shown()["numbers"] >= 1  # the damage numbers rise
	var last: Dictionary = events[-1] if not events.is_empty() else {}
	ok = ok and log[-1] == scene.event_line(last)
	if not ok:
		print("battle log: %s, last %s" % [log, last])
	core.abandon_battle(scene.battle)
	scene.free()
	core.free()
	return ok


func test_skip_in_the_middle_gives_the_same_result() -> bool:
	TranslationServer.set_locale("pt")
	var reference := _reference("skip_ref")
	var core := _koromon("skip")
	var scene := await _scene(core)
	_frames(scene, 200)
	scene.get_node("%Skip").pressed.emit()
	var ok: bool = scene.shown()["over"] and scene.result() == reference
	ok = ok and scene.shown()["result"]["visible"]
	var finished := []
	scene.finished.connect(func(result: Dictionary) -> void: finished.append(result))
	scene.get_node("%Result").get_node("%Continue").pressed.emit()
	ok = ok and finished.size() == 1 and finished[0] == reference
	if not ok:
		print("skip: %s vs %s" % [scene.result(), reference])
	scene.free()
	core.free()
	return ok


func test_rest_and_wake_on_the_sheet() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("rest", {'"hp": 320,': '"hp": 100,'})
	var menu: StatusMenu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.core = core
	menu.show_digimon(core.snapshot()["digimon"][0], 600, 0)
	var rest: Button = menu.get_node("%Rest")
	var ok: bool = rest.visible and rest.text == "Descansar" and not rest.disabled
	rest.pressed.emit()
	ok = ok and core.snapshot()["digimon"][0]["resting"] and rest.text == "Acordar"
	rest.pressed.emit()
	ok = ok and not core.snapshot()["digimon"][0]["resting"] and rest.text == "Descansar"
	if not ok:
		print("rest button: %s %s" % [rest.text, core.snapshot()["digimon"][0].get("resting")])
	menu.free()
	core.free()
	# HP and TP full, no stress: nothing to rest for, the button says so
	var full := _koromon("rest_full")
	menu = load("res://ui/status_menu.tscn").instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	menu.core = full
	menu.show_digimon(full.snapshot()["digimon"][0], 600, 0)
	rest = menu.get_node("%Rest")
	ok = ok and rest.disabled and rest.tooltip_text == "Não precisa descansar"
	menu.free()
	full.free()
	return ok


## c2 (docs/plano-remake-treino.md, task 5): the practice's result names each fighter's team and has no money or
## honors; Replay as after a free battle.
func test_a_practice_result() -> bool:
	TranslationServer.set_locale("pt")
	var core := Hunt.core_with(Files._fresh("scene_practice"), 2)
	var offers := core.offers()
	var battle := core.begin_practice(PackedInt32Array([0]), PackedInt32Array([1]), PackedStringArray(),
		PackedStringArray(), 0)
	var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	scene.start(core, battle, offers[offers.size() - 1])
	scene.get_node("%Skip").pressed.emit()
	var r: Dictionary = scene.shown()["result"]
	var won: bool = scene.result().get("won", false)
	var ok: bool = r["visible"] and r["title"] == (tr("RESULT_BLUE_WINS") if won else tr("RESULT_RED_WINS"))
	ok = ok and r["lines"].size() == 2
	if r["lines"].size() == 2:
		ok = ok and String(r["lines"][0]).begins_with(tr("PRACTICE_BLUE") + " — Koromon")
		ok = ok and String(r["lines"][1]).begins_with(tr("PRACTICE_RED") + " — Koromon")
		ok = ok and String(r["lines"][0]).contains("Batalhas +1")
	ok = ok and r["money"] == "" and r["honors"] == "" and r["replay"]
	var panel: BattleResult = scene.get_node("%Result")
	ok = ok and not panel.get_node("%Money").visible and not panel.get_node("%Honors").visible
	if not ok:
		print("practice result: %s / %s" % [r, scene.result()])
	scene.free()
	core.free()
	return ok


# Review Focus 5: time up is Red's win
func test_a_practice_time_up() -> bool:
	TranslationServer.set_locale("pt")
	var panel: BattleResult = load("res://ui/battle_result.tscn").instantiate()
	_tree().root.add_child(panel)
	await _tree().process_frame
	var fighters := [{"digimon": 0, "team": 0, "battles": 1, "wins": 0, "bond": 0, "fatigue": 10},
		{"digimon": 1, "team": 1, "battles": 1, "wins": 1, "bond": 0, "fatigue": 0}]
	panel.show_result({"practice": true, "won": false, "time_up": true, "fighters": fighters, "fee": 0, "prize": 0},
		{}, {0: "Koromon", 1: "Numemon"}, {"id": "practice", "practice": true})
	var s := panel.shown()
	var ok: bool = s["title"] == tr("RESULT_RED_WINS") and s["note"] == tr("RESULT_TIME_UP")
	ok = ok and s["lines"].size() == 2 and String(s["lines"][1]).begins_with(tr("PRACTICE_RED") + " — Numemon")
	if not ok:
		print("practice time up: %s" % [s])
	panel.free()
	return ok


## Rematch on the result (docs/desenho-remake-conforto.md, "Revanche"): a new battle on the same scene, and its result.
func test_a_rematch_from_the_result() -> bool:
	TranslationServer.set_locale("pt")
	var core := Hunt.core_with(Files._fresh("scene_rematch"), 2)
	var offers := core.offers()
	var battle := core.begin_practice(PackedInt32Array([0]), PackedInt32Array([1]), PackedStringArray(),
		PackedStringArray(), 0)
	var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	scene.start(core, battle, offers[offers.size() - 1])
	scene.get_node("%Skip").pressed.emit()
	var panel: BattleResult = scene.get_node("%Result")
	var refusal := core.rematch_refusal()
	var r: Dictionary = scene.shown()["result"]
	var ok: bool = refusal == "unwell" and r["rematch"] == "" and String(r["no_rematch"]).contains("ferido")
	scene.rematch()  # refused: the result stays
	ok = ok and panel.visible and scene.battle.is_over()
	scene.free()
	core.free()
	core = Layers.core_as(Files._fresh("scene_rematch_won"), "koromon", 2, STRONG)
	scene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	var id := ""
	for o: Dictionary in core.offers():
		if String(o["id"]).begins_with("free:") and o["refusal"] == "":
			id = o["id"]
			break
	scene.start(core, core.begin_battle(id, PackedInt32Array([0]), PackedStringArray()), _offer(core, id))
	scene.get_node("%Skip").pressed.emit()
	r = scene.shown()["result"]
	ok = ok and r["rematch"] == "Revanche" and r["no_rematch"] == ""
	scene.get_node("%Result/%Replay").pressed.emit()  # after a replay it is still there
	scene.get_node("%Skip").pressed.emit()
	scene.get_node("%Result/%Rematch").pressed.emit()
	var s := scene.shown()
	ok = ok and not s["result"]["visible"] and not s["over"] and not s["replay"] and core.paused
	ok = ok and s["fighters"] == s["sprites"] and s["log"].is_empty()
	scene.get_node("%Skip").pressed.emit()
	r = scene.shown()["result"]
	ok = ok and r["visible"] and String(r["lines"][0]).contains("Batalhas +1") and not core.paused
	ok = ok and int(core.snapshot()["digimon"][0]["battles"]) == 2
	if not ok:
		print("rematch: %s %s / %s" % [refusal, r, s])
	scene.free()
	core.free()
	return ok


const STRONG := {'"hp": 320,': '"hp": 9999,', '"max_hp": 320,': '"max_hp": 9999,', '"attack": 10,': '"attack": 400,',
	'"defense": 11,': '"defense": 400,', '"speed": 11,': '"speed": 400,'}


## A match has its arena round it, whose spectators cheer at a critical, a fall and the end; a practice and a hunt's fight have none.
func test_the_stands() -> bool:
	var core := _koromon("scene_stands")
	var scene := await _scene(core)
	var stands: ArenaStands = scene.get_node_or_null("Stands")
	var ok: bool = stands != null
	if ok:
		var crowd: MultiMeshInstance3D = stands.get_node("Crowd")
		ok = crowd.multimesh.instance_count > 40 and stands.cheering() == 0.0
		# a fighter at the arena's edge has room for its body before the wall
		ok = ok and ArenaStands.ARENA.x / 2.0 >= BattleScene.ARENA_UNITS.x / 2.0 * BattleScene.METERS_PER_UNIT + 0.7
		ok = ok and (scene.get_node("Arena").mesh as PlaneMesh).size == ArenaStands.ARENA
		scene._on_event({"kind": "hit", "target": 0, "actor": 1, "amount": 3, "critical": false})
		ok = ok and stands.cheering() == 0.0
		scene._on_event({"kind": "hit", "target": 0, "actor": 1, "amount": 3, "critical": true})
		ok = ok and stands.cheering() > 0.0
		stands._process(ArenaStands.CHEER["critical"] + 0.1)
		ok = ok and stands.cheering() == 0.0
		scene._on_event({"kind": "fell", "actor": 0, "target": -1})
		ok = ok and stands.cheering() > 0.0
		ok = ok and stands.seats.size() == crowd.multimesh.instance_count
		for seat in stands.seats:  # behind the arena, for the fighters to be seen
			ok = ok and seat.z < -3.5
		scene._detach()
	scene.free()
	core.free()
	var two := Hunt.core_with(Files._fresh("scene_stands_practice"), 2)
	var practice := two.begin_practice(PackedInt32Array([0]), PackedInt32Array([1]), PackedStringArray(), PackedStringArray(), 0)
	var other: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(other)
	await _tree().process_frame
	other.set_process(false)
	other.start(two, practice, {"practice": true})
	ok = ok and practice.is_practice() and other.get_node_or_null("Stands") == null
	other.free()
	two.free()
	return ok
