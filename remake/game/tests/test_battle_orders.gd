extends RefCounted
## b2's orders on the battle scene (docs/plano-remake-ordens.md, tasks 7 and 8), on the invented layers of
## battle_layers.gd. The fixture's Digimon is lazy (nature 3): it never ignores a Retreat.

const Layers := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _koromon(name: String, edits := {}) -> FarmCore:
	return Layers.core_as(Files._fresh("orders_" + name), "koromon", 2, edits)


## A farm of three Koromon (the new game's Digimon written three times into the save, as edited outside the game);
## `hp` gives each its HP and its max, in farm order (every battle starts with the HP full, docs/notes/campeonato.md:
## a Digimon meant to fall at the first hits needs a max of 1).
func _trio(name: String, hp: Array) -> FarmCore:
	var dir := Files._fresh("orders_" + name)
	var paths := Layers.write(dir.path_join("layers"))
	var maker := Layers.core_on(paths)
	maker.start(dir)
	maker.save()
	maker.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	var at := text.find('"digimon": [') + '"digimon": ['.length()
	var open := text.find("{", at)
	var depth := 0
	var close := open
	for k in range(open, text.length()):
		if text[k] == "{":
			depth += 1
		elif text[k] == "}":
			depth -= 1
			if depth == 0:
				close = k
				break
	var one := text.substr(open, close - open + 1)
	var copies := []
	for h in hp:
		var copy := one
		for key in ['"hp": ', '"max_hp": ']:
			var at_key := copy.find(key)
			var end := copy.find(",", at_key)
			copy = copy.substr(0, at_key) + key + str(h) + copy.substr(end)
		copies.append(copy)
	text = text.substr(0, open) + ", ".join(copies) + text.substr(close + 1)
	text = text.replace('"species": "botamon"', '"species": "koromon"').replace('"stage": 1', '"stage": 2')
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	var c := Layers.core_on(paths)
	c.start(dir)
	return c


func _offer(core: FarmCore, id: String) -> Dictionary:
	for o: Dictionary in core.offers():
		if o["id"] == id:
			return o
	return {}


## The Spring Cup with `team` on the scene, started; the scene's own clock is stopped (the test plays it).
func _scene(core: FarmCore, team := PackedInt32Array([0])) -> BattleScene:
	var offer := _offer(core, "title_0")
	var battle := core.begin_battle("title_0", team, PackedStringArray())
	var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	scene.start(core, battle, offer)
	return scene


func _frames(scene: BattleScene, frames: int) -> void:
	for k in frames:
		if scene.shown()["over"]:
			return
		scene.advance(1.0 / 60.0)


func _menu(scene: BattleScene) -> OrdersMenu:
	return scene.find_child("OrdersMenu", true, false) as OrdersMenu


## With the orders off, the battle is the original's: no meter, no button, and the key does nothing.
func test_a_battle_without_orders() -> bool:
	var core := _koromon("off")
	Settings.orders = false
	var scene := await _scene(core)
	Settings.orders = true
	var ok := not (scene.get_node("%Orders") as Control).visible and not (scene.get_node("%Meter") as Control).visible
	scene.open_orders()
	ok = ok and not scene.shown()["orders_open"]
	var speed: Control = scene.get_node("%Speed")
	speed.grab_focus()
	for side in [SIDE_LEFT, SIDE_RIGHT]:
		var next := speed.find_valid_focus_neighbor(side)
		ok = ok and (next == null or next.is_visible_in_tree())
	ok = ok and speed.get_node(speed.focus_neighbor_left).visible
	scene.free()
	core.free()
	return ok


## Review Focus 5: the menu pauses the battle at any speed; speed and skip do nothing while it is open.
func test_the_menu_pauses_the_battle() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("pause")
	var scene := await _scene(core)
	scene.cycle_speed()
	scene.cycle_speed()
	_frames(scene, 10)
	scene.open_orders()
	var ticks: int = scene.battle.snapshot()["ticks"]
	var ok: bool = scene.shown()["orders_open"] and scene.shown()["speed"] == 4 and ticks == 40
	_frames(scene, 120)
	scene.cycle_speed()
	scene.skip()
	ok = ok and scene.battle.snapshot()["ticks"] == ticks and scene.shown()["speed"] == 4 and not scene.shown()["over"]
	_menu(scene).close()
	ok = ok and not scene.shown()["orders_open"]
	_frames(scene, 10)
	ok = ok and scene.battle.snapshot()["ticks"] == ticks + 40
	if not ok:
		print("pause: ticks %d -> %d, %s" % [ticks, scene.battle.snapshot()["ticks"], scene.shown()])
	scene.free()
	core.free()
	return ok


func test_orders_short_of_meter_are_disabled_with_the_reason() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("short")
	var scene := await _scene(core)
	scene.open_orders()
	var m := _menu(scene).shown()
	var by := {}
	for o: Dictionary in m.get("orders", []):
		by[o["kind"]] = o
	var ok: bool = m.get("visible", false) and m["step"] == "order" and by.size() == 4 and scene.shown()["meter"] == 30
	ok = ok and by["retreat"]["enabled"] and by["retreat"]["reason"] == "" and by["retreat"]["cost"] == 30
	for kind in ["focus", "cheer"]:
		ok = ok and not by[kind]["enabled"] and by[kind]["reason"] == tr("ORDER_REFUSED_METER")
	# the fixture's Koromon has TP 11 and its special costs 30: that reason comes before the meter's
	ok = ok and not by["strong"]["enabled"] and by["strong"]["reason"] == tr("ORDER_REFUSED_NO_SPECIAL")
	ok = ok and tr("ORDER_REFUSED_METER") != "ORDER_REFUSED_METER"
	if not ok:
		print("short: %s" % [m])
	scene.free()
	core.free()
	return ok


## One Digimon: no question of which; Focus asks the target among the three rivals.
func test_one_digimon_skips_the_choice() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("one")
	var scene := await _scene(core)
	var menu := _menu(scene)
	var chosen := []
	menu.order_chosen.connect(func(kind: String, fighter: int, target: int) -> void: chosen.append([kind, fighter, target]))
	scene.open_orders()
	menu.pick(menu.shown()["orders"].map(func(o: Dictionary) -> String: return o["kind"]).find("retreat"))
	var ok: bool = chosen == [["retreat", 0, -1]] and not scene.shown()["orders_open"]
	ok = ok and scene.battle.snapshot()["fighters"][0]["order"] == "retreat"
	scene.free()
	core.free()
	# Focus, once the meter has 40 (from 30, without the Retreat): the target is asked among the three rivals
	core = _koromon("one_focus")
	scene = await _scene(core)
	menu = _menu(scene)
	menu.order_chosen.connect(func(kind: String, fighter: int, target: int) -> void: chosen.append([kind, fighter, target]))
	for k in 1800:
		if scene.shown()["meter"] >= 40 or scene.shown()["over"]:
			break
		scene.advance(1.0 / 60.0)
	chosen.clear()
	scene.open_orders()
	var kinds: Array = menu.shown()["orders"].map(func(o: Dictionary) -> String: return o["kind"])
	menu.pick(kinds.find("focus"))
	var m := menu.shown()
	ok = ok and scene.shown()["meter"] >= 40 and m["step"] == "target" and m["choices"].size() == 3 and chosen.is_empty()
	menu.pick(1)
	ok = ok and chosen.size() == 1 and chosen[0][0] == "focus" and chosen[0][1] == 0 and chosen[0][2] == 2
	if not ok:
		print("one: %s %s meter %d" % [chosen, m, scene.shown()["meter"]])
	scene.free()
	core.free()
	return ok


## Review Focus 4: with two of the player's three down, the menu does not ask which Digimon.
func test_fallen_digimon_are_not_offered() -> bool:
	TranslationServer.set_locale("pt")
	var core := _trio("fallen", [320, 1, 1])
	var scene := await _scene(core, PackedInt32Array([0, 1, 2]))
	var down := func() -> int:
		var n := 0
		for f: Dictionary in scene.battle.snapshot()["fighters"]:
			if int(f["side"]) == 0 and f["down"]:
				n += 1
		return n
	var standing_at_start: int = 3 - down.call()
	scene.open_orders()
	var menu := _menu(scene)
	var kinds: Array = menu.shown()["orders"].map(func(o: Dictionary) -> String: return o["kind"])
	menu.pick(kinds.find("retreat"))
	var ok: bool = standing_at_start == 3 and menu.shown()["step"] == "digimon" and menu.shown()["choices"].size() == 3
	menu.close()
	for k in 3000:
		if down.call() == 2 or scene.shown()["over"]:
			break
		scene.advance(1.0 / 60.0)
	ok = ok and down.call() == 2 and not scene.shown()["over"]
	var chosen := []
	menu.order_chosen.connect(func(kind: String, fighter: int, target: int) -> void: chosen.append([kind, fighter, target]))
	scene.open_orders()
	var enabled: Array = menu.shown()["orders"].filter(func(o: Dictionary) -> bool: return o["enabled"])
	ok = ok and not enabled.is_empty()
	if not enabled.is_empty():
		menu.pick(kinds.find(enabled[0]["kind"]))
		ok = ok and menu.shown()["step"] != "digimon"
		if enabled[0]["kind"] != "focus":
			ok = ok and chosen.size() == 1 and chosen[0][1] == 0
	if not ok:
		print("fallen: %s %s" % [menu.shown(), chosen])
	scene.free()
	core.free()
	return ok


func test_order_shows_a_balloon_and_a_log_line() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("balloon")
	var scene := await _scene(core)
	_frames(scene, 5)
	var r := scene.give_order("retreat", 0, -1)
	var balloons: Array = scene.shown()["balloons"]
	var ok: bool = r.get("accepted", false) and balloons == [tr("ORDER_RETREAT")]
	_frames(scene, 1)
	var log: Array = scene.shown()["log"]
	ok = ok and not log.is_empty() and log.has(tr("LOG_ORDER") % [scene.shown()["names"][0], tr("ORDER_RETREAT")])
	_frames(scene, 200)
	ok = ok and scene.shown()["balloons"].is_empty()
	if not ok:
		print("balloon: %s %s %s" % [r, balloons, log])
	scene.free()
	core.free()
	return ok


## Each order has sparks of its own, on the Digimon that obeys; one that ignores it has none.
func test_the_orders_have_their_own_sparks() -> bool:
	var core := _koromon("sparks")
	var scene := await _scene(core)
	var effects: Node = scene.get_node("Effects")
	var looks := {}
	var ok := true
	for kind in ["strong", "retreat", "cheer"]:
		scene._on_event({"kind": "order", "actor": 0, "target": -1, "order": kind, "obeyed": false})
		ok = ok and effects.get_child_count() == 0
		scene._on_event({"kind": "order", "actor": 0, "target": -1, "order": kind, "obeyed": true})
		ok = ok and effects.get_child_count() == 1
		if effects.get_child_count() == 1:
			var sparks: CPUParticles3D = effects.get_child(0)
			looks[(sparks.mesh.surface_get_material(0) as StandardMaterial3D).albedo_color] = true
			ok = ok and sparks.emitting and Vector2(sparks.position.x, sparks.position.z) == Vector2(scene._sprites[0].position.x, scene._sprites[0].position.z)
		scene._age(5.0)
		await _tree().process_frame
		ok = ok and effects.get_child_count() == 0
	ok = ok and looks.size() == 3
	var r := scene.give_order("retreat", 0, -1)  # given here: at once, and not again with its event
	ok = ok and r["accepted"] and effects.get_child_count() == 1
	_frames(scene, 1)
	ok = ok and effects.get_children().filter(func(n: Node) -> bool: return n is CPUParticles3D).size() == 1
	if not ok:
		print("sparks: %s %s" % [looks, r])
	scene.free()
	core.free()
	return ok


## Sparks begin only once they were told how to fly: born before that, they all stand still at one point.
func test_the_sparks_begin_when_ready() -> bool:
	var core := _koromon("fly")
	var scene := await _scene(core)
	var sparks: CPUParticles3D = scene._sparks(0, Color.RED)
	var ok := not sparks.emitting and not sparks.is_inside_tree()
	sparks.free()
	for make: Callable in [scene._burst.bind(0, "fire"), scene._order_sparks.bind(0, "strong")]:
		make.call()
		sparks = scene.get_node("Effects").get_child(-1)
		ok = ok and sparks.emitting and sparks.initial_velocity_max > 0.0
	scene.free()
	core.free()
	return ok


## Review Focus 1: after the end an order is refused and the menu does not open.
func test_order_after_the_end_is_refused() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("after")
	var scene := await _scene(core)
	scene.skip()
	var meter: int = scene.shown()["meter"]
	var ok: bool = scene.shown()["over"] and scene.give_order("retreat", 0, -1).get("refusal", "") == "over"
	ok = ok and scene.shown()["meter"] == meter and scene.shown()["balloons"].is_empty()
	scene.open_orders()
	ok = ok and not scene.shown()["orders_open"]
	scene.free()
	core.free()
	return ok


## Plays the scene to the end at 4x; the lines of every event the battle sends are put in `lines`.
func _play_out(scene: BattleScene, lines: Array) -> void:
	scene.battle.battle_event.connect(func(e: Dictionary) -> void: lines.append(scene.event_line(e)))
	while scene.battle.speed != 4:
		scene.cycle_speed()
	for k in 2400:
		if scene.shown()["over"]:
			return
		scene.advance(1.0 / 60.0)


func _result_button(scene: BattleScene, name: String) -> Button:
	return scene.find_child("Result", true, false).find_child(name, true, false) as Button


## Review Focus 3: the replay from the result plays the same battle, changes nothing on the farm and gives the same
## result screen back; no orders in it.
func test_replay_from_the_result_shows_the_same_log() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("replay")
	var scene := await _scene(core)
	_frames(scene, 5)
	var given := scene.give_order("retreat", 0, -1)
	var fought := []
	_play_out(scene, fought)
	var first: Dictionary = scene.shown()["result"]
	var after := JSON.stringify(core.snapshot())
	var log: Array = scene.shown()["log"]
	var ok: bool = given.get("accepted", false) and scene.shown()["over"] and first["visible"] and not scene.shown()["replay"]
	ok = ok and _result_button(scene, "Replay").visible
	scene.replay()
	ok = ok and scene.shown()["replay"] and not scene.shown()["result"]["visible"] and not scene.shown()["over"]
	scene.open_orders()
	ok = ok and not scene.shown()["orders_open"] and scene.give_order("retreat", 0, -1).get("refusal", "") == "replay"
	var replayed := []
	_play_out(scene, replayed)
	ok = ok and replayed == fought and scene.shown()["log"] == log and fought.size() >= 5
	ok = ok and replayed.has(tr("LOG_ORDER") % [scene.shown()["names"][0], tr("ORDER_RETREAT")])
	ok = ok and scene.shown()["result"] == first and JSON.stringify(core.snapshot()) == after and not core.paused
	if not ok:
		print("replay: %d vs %d lines, %s vs %s" % [fought.size(), replayed.size(), first, scene.shown()["result"]])
	scene.free()
	core.free()
	return ok


func test_replay_pause_and_back() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("replay_pause")
	var scene := await _scene(core)
	scene.skip()
	var first: Dictionary = scene.shown()["result"]
	var running := not core.paused  # finish_battle gives the farm its clock back
	_result_button(scene, "Replay").pressed.emit()
	var ok: bool = scene.shown()["replay"] and not scene.shown()["paused"] and scene.battle.is_replay()
	ok = ok and running and core.paused  # the farm waits while the battle is replayed
	_frames(scene, 10)
	var ticks: int = scene.battle.snapshot()["ticks"]
	scene.toggle_pause()
	_frames(scene, 60)
	ok = ok and ticks == 10 and scene.shown()["paused"] and scene.battle.snapshot()["ticks"] == ticks
	scene.toggle_pause()
	_frames(scene, 10)
	ok = ok and not scene.shown()["paused"] and scene.battle.snapshot()["ticks"] == ticks + 10
	scene.leave_replay()
	ok = ok and scene.shown()["result"] == first and not scene.shown()["over"] and not core.paused
	ticks = scene.battle.snapshot()["ticks"]
	_frames(scene, 30)
	ok = ok and scene.battle.snapshot()["ticks"] == ticks  # nothing plays under the result
	var finished := []
	scene.finished.connect(func(r: Dictionary) -> void: finished.append(r))
	_result_button(scene, "Continue").pressed.emit()
	ok = ok and finished.size() == 1 and finished[0] == scene.result() and not finished[0].is_empty()
	if not ok:
		print("replay pause: ticks %d %s" % [ticks, scene.shown()])
	scene.free()
	core.free()
	return ok


func test_replay_twice_is_the_same() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("replay_twice")
	var scene := await _scene(core)
	_frames(scene, 3)
	scene.give_order("retreat", 0, -1)
	var fought := []
	_play_out(scene, fought)
	var runs := []
	for k in 2:
		scene.replay()
		var lines := []
		scene.battle.battle_event.connect(func(e: Dictionary) -> void: lines.append(scene.event_line(e)))
		scene.skip()
		runs.append(lines)
	var ok: bool = runs[0] == fought and runs[1] == fought and scene.shown()["result"]["visible"]
	if not ok:
		print("replay twice: %d %d %d" % [fought.size(), runs[0].size(), runs[1].size()])
	scene.free()
	core.free()
	return ok


## From the match menu: at the end the scene holds on the last frame; Back sends finished({}).
func test_replay_from_the_menu_ends_with_back() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("replay_menu")
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	battle.skip()
	core.finish_battle(battle)
	battle.free()
	var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	var finished := []
	scene.finished.connect(func(r: Dictionary) -> void: finished.append(r))
	scene.start_replay(core, core.replay_battle())
	var after := JSON.stringify(core.snapshot())
	var ok: bool = scene.shown()["replay"] and not scene.shown()["over"]
	scene.skip()
	_frames(scene, 5)
	ok = ok and scene.shown()["over"] and finished.is_empty() and not scene.shown()["result"]["visible"]
	scene.leave_replay()
	ok = ok and finished == [{}] and JSON.stringify(core.snapshot()) == after
	if not ok:
		print("replay menu: %s %s" % [finished, scene.shown()])
	scene.free()
	core.free()
	return ok


## Review: a Focus reaches every Digimon standing, each obeying or not: a balloon for each at once, from the answer
## (fighter by fighter), none more when their order events come, and as many "ignored" balloons as log lines.
func test_a_focus_balloon_for_each_digimon() -> bool:
	TranslationServer.set_locale("pt")
	var core := _trio("focus", [320, 320, 320])
	var scene := await _scene(core, PackedInt32Array([0, 1, 2]))
	for k in 1800:
		if scene.shown()["meter"] >= 40 or scene.shown()["over"]:
			break
		scene.advance(1.0 / 60.0)
	var fighters: Array = scene.battle.snapshot()["fighters"]
	var foe := -1
	var mine := 0
	for i in fighters.size():
		if not fighters[i]["down"]:
			if int(fighters[i]["side"]) == 1 and foe < 0:
				foe = i
			elif int(fighters[i]["side"]) == 0:
				mine += 1
	var mark: Control = scene.get_node("Hud/Bars/FocusMark")
	var before := mark.visible
	var r := scene.give_order("focus", 0, foe)
	var recipients: Array = r.get("recipients", [])
	var balloons: Array = scene.shown()["balloons"]
	var ok: bool = r.get("accepted", false) and mine >= 2 and recipients.size() == mine and balloons.size() == mine
	var ignored := 0
	for k in mini(recipients.size(), balloons.size()):
		var obeyed: bool = recipients[k]["obeyed"]
		ignored += 0 if obeyed else 1
		ok = ok and balloons[k] == (tr("ORDER_FOCUS") if obeyed else tr("ORDER_IGNORED"))
	var lines := []
	scene.battle.battle_event.connect(func(e: Dictionary) -> void: lines.append(scene.event_line(e)))
	_frames(scene, 1)
	var bars: Rect2 = scene._bar_boxes[foe].get_global_rect()
	var off := absf(mark.get_global_rect().get_center().x - bars.get_center().x)
	ok = ok and not before and mark.visible == (ignored < mine) and (not mark.visible or (off < 1.0 and mark.get_global_rect().end.y <= bars.position.y))
	var ignored_lines := lines.filter(func(l: String) -> bool: return l.ends_with(tr("LOG_ORDER_IGNORED") % ["", tr("ORDER_FOCUS")]))
	var held := true  # as long as one still has the focus and the battle goes on, and no longer
	for k in 700:
		if k == 0:
			ok = ok and scene.shown()["balloons"].size() == mine
		_frames(scene, 1)
		var focused: bool = scene.battle.snapshot()["fighters"].any(func(f: Dictionary) -> bool: return int(f["focus"]) >= 0)
		held = held and mark.visible == (focused and not scene.battle.is_over())
	ok = ok and held and not mark.visible
	ok = ok and ignored_lines.size() == ignored
	if not ok:
		print("focus mark: held %s, before %s, still %s, over %s" % [held, before, mark.visible, scene.battle.is_over()])
		print("focus balloons: %s %s %s %s" % [r, balloons, scene.shown()["balloons"], lines])
	scene.free()
	core.free()
	return ok


## Review: Replay plays this battle only: after a finish the farm refused (the battle abandoned under the scene), the
## result offers no Replay, and pressing it anyway leaves the result up, without playing the farm's last battle.
func test_no_replay_when_the_finish_was_refused() -> bool:
	TranslationServer.set_locale("pt")
	var core := _koromon("refused", {'"hp": 320,': '"hp": 9999,', '"max_hp": 320,': '"max_hp": 9999,',
		'"attack": 10,': '"attack": 400,', '"defense": 11,': '"defense": 400,', '"speed": 11,': '"speed": 400,'})
	var won := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	core.finish_battle(won)
	won.free()
	var free_offer := {}
	for o: Dictionary in core.offers():
		if String(o["id"]).begins_with("free:") and o["refusal"] == "":
			free_offer = o
			break
	var battle := core.begin_battle(String(free_offer.get("id", "")), PackedInt32Array([0]), PackedStringArray())
	var ok: bool = not core.last_battle().is_empty() and battle != null
	if battle == null:
		print("refused: no free battle %s" % [core.offers()])
		core.free()
		return false
	var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	scene.start(core, battle, free_offer)
	core.abandon_battle(battle)
	scene.skip()
	var result: Dictionary = scene.shown()["result"]
	ok = ok and scene.shown()["over"] and String(scene.result().get("refusal", "")) != "" and result["visible"]
	ok = ok and not result["replay"]
	_result_button(scene, "Replay").pressed.emit()
	ok = ok and not scene.shown()["replay"] and scene.shown()["result"]["visible"]
	if not ok:
		print("refused: %s %s" % [scene.result(), scene.shown()])
	scene.free()
	core.free()
	return ok
