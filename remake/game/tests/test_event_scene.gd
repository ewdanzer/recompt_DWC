extends RefCounted
## The qualifiers and the championship on the battle's scene (docs/plano-remake-campeonato.md, tasks 7 and 8): the
## rounds chained with the panel between them, giving up, a lost round, Replay only at the end, and the finale, on the
## invented layers of battle_layers.gd.

const Layers := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const STRONG := {'"hp": 320,': '"hp": 9999,', '"max_hp": 320,': '"max_hp": 9999,', '"attack": 10,': '"attack": 400,',
	'"defense": 11,': '"defense": 400,', '"speed": 11,': '"speed": 400,'}
const EVENT_DAY_MINUTES := (2 * 8 + 4) * 1440 + 480  ## autumn day 5 at 08:00


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


## A FarmCore on autumn day 5 of `year` with `classification`; its Koromon strong unless `strong` is false, with
## `extra`'s edits over those.
func _farm(name: String, year := 0, classification := 1, strong := true, extra := {}) -> FarmCore:
	var edits := STRONG.duplicate() if strong else {}
	edits.merge(extra, true)
	edits['"minutes": 520,'] = '"minutes": %d,' % EVENT_DAY_MINUTES
	edits['"year": 0'] = '"year": %d' % year
	edits['"classification": 0'] = '"classification": %d' % classification
	return Layers.core_as(Files._fresh("event_scene_" + name), "koromon", 2, edits)


func _offer(core: FarmCore, id: String) -> Dictionary:
	for o: Dictionary in core.offers():
		if o["id"] == id:
			return o
	return {}


## The event's first round on the scene, started; the scene's own clock is stopped (the test plays it).
func _scene(core: FarmCore, id: String) -> BattleScene:
	var offer := _offer(core, id)
	var battle := core.begin_event(id, PackedInt32Array([0]), PackedStringArray())
	var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	scene.start(core, battle, offer)
	return scene


func test_rounds_chain_in_the_scene() -> bool:
	TranslationServer.set_locale("pt")
	var core := _farm("chain")
	var scene := await _scene(core, "event_qualifiers")
	scene.skip()
	var s := scene.shown()
	var panel: Dictionary = s["round_panel"]
	var ok: bool = panel["visible"] and panel["title"] == "Rodada 1 de 3" and not s["result"]["visible"]
	ok = ok and String(panel["next"]).begins_with("Próximo adversário: Team B")
	ok = ok and panel["lines"].any(func(l: String) -> bool: return l.contains("9999/9999"))
	ok = ok and panel["bracket"].size() == 3 and String(panel["bracket"][0]).begins_with("✓ Team A")
	ok = ok and String(panel["bracket"][1]).begins_with("▶ Team B") and panel["bracket"][2] == "?"
	ok = ok and s["event"].get("round", -1) == 1
	scene.next_round()
	s = scene.shown()
	ok = ok and not s["round_panel"]["visible"] and not s["over"] and s["fighters"] >= 2
	scene.advance(1.0 / 60.0)
	scene.skip()
	ok = ok and scene.shown()["round_panel"]["title"] == "Rodada 2 de 3"
	scene.next_round()
	scene.skip()
	s = scene.shown()
	ok = ok and s["result"]["visible"] and not s["round_panel"]["visible"]
	ok = ok and String(s["result"]["money"]).contains("5000")
	ok = ok and String(s["result"]["honors"]).contains("Classificado para o campeonato!")
	ok = ok and s["result"]["title"] == "Vitória!"
	if not ok:
		print("rounds: %s" % [s])
	scene.queue_free()
	core.free()
	return ok


## Every battle starts with the HP full (docs/notes/campeonato.md, the probe): the panel shows each Digimon as the next
## round starts it (HP full, TP after the recovery), not the record's HP after the recovery; its note says so. A
## Koromon of HP 500, attack 40 and defense 1 wins round 0 with 12 HP left (its record 12 + 150, below the max).
func test_the_panel_shows_the_next_round_start() -> bool:
	TranslationServer.set_locale("pt")
	var core := _farm("start", 0, 1, true, {'"hp": 9999,': '"hp": 500,', '"max_hp": 9999,': '"max_hp": 500,',
		'"defense": 400,': '"defense": 1,', '"speed": 400,': '"speed": 11,', '"attack": 400,': '"attack": 40,'})
	var scene := await _scene(core, "event_qualifiers")
	scene.skip()
	var panel: Dictionary = scene.shown()["round_panel"]
	var record: Dictionary = core.snapshot()["digimon"][0]
	var ok: bool = panel["visible"] and int(record["hp"]) < int(record["max_hp"])
	ok = ok and String(panel.get("note", "")) == "Rodada vencida! O TP voltou um pouco, e o HP enche na próxima luta"
	var lines: Array = panel["lines"]
	scene.next_round()
	var start := {}
	for f: Dictionary in scene.battle.snapshot()["fighters"]:
		if int(f["side"]) == 0:
			start = f
	ok = ok and int(start.get("hp", -1)) == 500 and int(start.get("max_hp", -1)) == 500
	ok = ok and lines == ["Koromon: HP %d/%d · TP %d/%d" % [int(start["hp"]), int(start["max_hp"]), int(start["tp"]),
		int(start["max_tp"])]]
	if not ok:
		print("start: record %s, panel %s, next round %s" % [record, panel, start])
	scene.free()
	core.free()
	return ok


## The next round brings species the first did not: the scene announces its battle (round_starting) before drawing
## it, so the farm extracts the sprite sets the cache lacks first, as it does for the first round (farm.gd).
func test_the_next_round_is_announced_before_it_is_drawn() -> bool:
	var core := _farm("announce")
	var scene := await _scene(core, "event_qualifiers")
	scene.skip()
	var ok: bool = scene.has_signal("round_starting")
	var announced := []
	if ok:
		scene.connect("round_starting", func(next: BattleCore) -> void: announced.append([next, scene.battle]))
	var before := scene.battle
	scene.next_round()
	ok = ok and announced.size() == 1 and announced[0][0] == scene.battle and announced[0][1] == before
	ok = ok and announced[0][0] != before
	if not ok:
		print("announce: %s" % [announced])
	scene.free()
	core.free()
	return ok


func test_giving_up_in_the_scene() -> bool:
	TranslationServer.set_locale("pt")
	var core := _farm("give_up")
	var scene := await _scene(core, "event_qualifiers")
	scene.skip()
	scene.give_up()
	var s := scene.shown()
	var ok: bool = s["result"]["visible"] and s["result"]["title"] == "Eliminado" and s["result"]["money"] == ""
	ok = ok and not s["round_panel"]["visible"] and not core.paused and core.event_state().is_empty()
	if not ok:
		print("give up: %s" % [s])
	scene.queue_free()
	core.free()
	return ok


func test_a_lost_round_shows_the_result() -> bool:
	TranslationServer.set_locale("pt")
	var core := _farm("lost", 0, 1, false)
	var scene := await _scene(core, "event_qualifiers")
	scene.skip()
	var s := scene.shown()
	var ok: bool = s["result"]["visible"] and s["result"]["title"] == "Eliminado" and not s["round_panel"]["visible"]
	if not ok:
		print("lost: %s" % [s])
	scene.queue_free()
	core.free()
	return ok


func test_replay_only_at_the_end() -> bool:
	TranslationServer.set_locale("pt")
	var core := _farm("replay")
	var scene := await _scene(core, "event_qualifiers")
	scene.skip()
	var ok: bool = not scene.shown()["result"]["replay"] and not scene.shown()["round_panel"].has("replay")
	for k in 2:
		scene.next_round()
		scene.skip()
	ok = ok and scene.shown()["result"]["visible"] and scene.shown()["result"]["replay"]
	scene.replay()
	ok = ok and scene.shown()["replay"] and not scene.shown()["result"]["visible"]
	scene.queue_free()
	core.free()
	return ok


## docs/plano-remake-campeonato.md, task 8: the championship's last round won leads to the finale, then to the result.
func test_the_championship_ends_in_the_finale() -> bool:
	TranslationServer.set_locale("pt")
	var core := _farm("finale", 3, 2)
	var scene := await _scene(core, "event_championship")
	var ok: bool = scene != null and scene.shown()["event"].get("rounds", 0) == 5
	for round in 5:
		scene.skip()
		if round < 4:
			ok = ok and scene.shown()["round_panel"]["visible"]
			scene.next_round()
	var s := scene.shown()
	var finale: Dictionary = s["finale"]
	ok = ok and finale.get("page", "") == "congratulations" and finale.get("names", []) == ["Koromon"]
	ok = ok and not s["result"]["visible"]
	# on the podium: the champions up and side by side, the others gone, the HUD away and the crowd up
	var podium: Node = scene.get_node_or_null("Podium")
	ok = ok and podium != null and podium.get_child_count() >= 1 and not scene.get_node("Hud/Controls").visible
	scene.advance(0.1)
	var fighters: Array = scene.battle.snapshot()["fighters"]
	for i in fighters.size():
		var sprite: DigimonSprite = scene._sprites[i]
		ok = ok and sprite.visible == (int(fighters[i]["side"]) == 0)
		ok = ok and (not sprite.visible or (sprite.position.y > 0.0 and sprite.modulate.a == 1.0))
	(scene.get_node("Stands") as ArenaStands)._process(60.0)
	ok = ok and (scene.get_node("Stands") as ArenaStands).cheering() > 0.0
	scene.skip()
	ok = ok and scene.shown()["finale"].get("page", "") == "credits"
	ok = ok and scene.shown()["finale"].get("credits_lines", []).size() > 3
	scene.skip()
	s = scene.shown()
	ok = ok and s["finale"].is_empty() and s["result"]["visible"]
	ok = ok and String(s["result"]["honors"]).contains("Campeão Digimon!")
	ok = ok and String(s["result"]["honors"]).contains("Novo rank: 8")
	ok = ok and String(s["result"]["money"]).contains("30000")
	var camera: Transform3D = scene.get_node("Camera").transform
	scene.replay()  # the last round again, on the arena as it was
	ok = ok and scene.get_node_or_null("Podium") == null and scene.get_node("Hud/Controls").visible
	ok = ok and scene.get_node("Camera").transform != camera and scene._sprites[0].position.y == 0.0
	if not ok:
		print("finale: %s" % [s])
	scene.queue_free()
	core.free()
	return ok


func test_the_credits_name_the_original() -> bool:
	var text := FileAccess.get_file_as_string("res://credits.txt")
	var ok: bool = not text.strip_edges().is_empty()
	ok = ok and text.contains("Based on Digimon World Championship (Bandai Namco, 2008)")
	ok = ok and text.contains("Baseado em Digimon World Championship (Bandai Namco, 2008)")
	return ok
