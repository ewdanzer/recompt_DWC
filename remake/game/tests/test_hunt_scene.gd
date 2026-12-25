extends RefCounted
## HuntScene: the field, the wild Digimon, the aim, the partner, the fight and the scan, and the hunt's menu
## (docs/plano-remake-caca.md, tasks 12 and 18), on the invented layers of hunt_layers.gd, driven frame by frame through
## input_override.

const Layers := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const STEP := 1.0 / 60.0


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


## A Koromon's farm at 09:00 with `rank` (and title_3 won when `bloom`; `more` edits its record, hunt_layers.gd's
## STRONG or WEAK), a hunt begun at `gate` and its scene.
func _scene(name: String, gate := "gate_0", rank := 0, bloom := false, more := {}) -> Array:
	var edits := {'"minutes": 520': '"minutes": 540', '"rank": 0': '"rank": %d' % rank}
	edits.merge(more)
	if bloom:
		edits['"titles_won": []'] = '"titles_won": [{"id": "title_3", "year": 0}]'
	var core := Layers.core_as(Files._fresh("hunt_scene_" + name), "koromon", 2, edits)
	var hunt := core.begin_hunt(gate)
	var scene: HuntScene = load("res://scenes/hunt.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.start(core, hunt, {"id": gate, "terrain": "Grass", "night": false, "name": "Meadow"})
	return [core, hunt, scene]


func _done(parts: Array) -> void:
	var core: FarmCore = parts[0]
	var hunt: HuntCore = parts[1]
	core.finish_hunt(hunt, PackedInt32Array())
	(parts[2] as Node).free()
	if is_instance_valid(hunt) and hunt.get_parent() == null:
		hunt.free()
	core.free()


## Frames of the scene's physics with `input` (input_override) until `until` is true or `limit` frames pass; the frames.
func _run(scene: HuntScene, input: Dictionary, limit: int, until := Callable()) -> int:
	scene.input_override = input
	for frame in limit:
		if until.is_valid() and until.call():
			return frame
		scene._physics_process(STEP)
	return limit


## Puts every wild Digimon far behind the tamer but wild `index`, `metres` in front of it (+x), and stops them.
func _alone_in_front(scene: HuntScene, index: int, metres: float) -> void:
	scene.wander = false
	scene.set_tamer(Vector2.ZERO, Vector2(1, 0))
	var nodes := scene.wild_sprites()
	for i in nodes.size():
		nodes[i].position = Vector3(metres, 0, 0) if i == index else Vector3(-20, 0, -14 + i)


func _press(scene: Node, button: JoyButton) -> void:
	for pressed in [true, false]:
		var event := InputEventJoypadButton.new()
		event.device = 0
		event.button_index = button
		event.pressed = pressed
		scene.get_viewport().push_input(event)


## A on the target (released first): the fight opens. Skip, then A on the result's Continue: the field again. The
## fight's result screen, as it read.
func _fight_through(scene: HuntScene) -> Dictionary:
	_run(scene, {"act": false}, 1)
	_run(scene, {"act": true}, 1)
	var fight := scene.fight_scene()
	if fight == null:
		return {}
	fight.skip()
	await _tree().process_frame
	var result: Dictionary = (fight.get_node("%Result") as BattleResult).shown()
	_press(fight, JOY_BUTTON_A)
	await _tree().process_frame
	await _tree().process_frame
	return result


func test_scene_spawns_wild() -> bool:
	var parts: Array = await _scene("spawn")
	var scene: HuntScene = parts[2]
	var hunt: HuntCore = parts[1]
	var s := scene.shown()
	var ok: bool = s["wild_count"] == hunt.snapshot()["wild"].size() and s["wild_count"] > 0
	ok = ok and s["theme"] == "meadow" and not s["menu_visible"] and s["end"] == ""
	for sprite in scene.wild_sprites():
		ok = ok and absf(sprite.position.x) <= FieldBuilder.SIZE.x / 2.0 and absf(sprite.position.z) <= FieldBuilder.SIZE.y / 2.0
		ok = ok and sprite.visible and sprite.sprite_frames != null
	if not ok:
		print("hunt spawn: %s" % [s])
	_done(parts)
	return ok


func test_aim_nearest_in_front() -> bool:
	TranslationServer.set_locale("pt")
	var parts: Array = await _scene("aim", "gate_2", 0, true)  # Andromon (5) and Monzaemon (4) over rank 0's 3
	var scene: HuntScene = parts[2]
	scene.wander = false
	scene.set_tamer(Vector2.ZERO, Vector2(1, 0))
	var nodes := scene.wild_sprites()
	var ok := nodes.size() >= 3
	for i in nodes.size():
		nodes[i].position = Vector3(-6 - i, 0, 0)  # behind
	if ok:
		nodes[2].position = Vector3(3, 0, 0.5)
		nodes[1].position = Vector3(5, 0, -1)
	_run(scene, {}, 1)
	var s := scene.shown()
	ok = ok and s["target"] == 2 and s["action_refusal"] == "Forte demais para o seu rank" and s["action"] == ""
	_run(scene, {"next_target": true}, 1)
	ok = ok and scene.shown()["target"] == 1
	_run(scene, {"next_target": false}, 1)
	_run(scene, {"next_target": true}, 1)
	ok = ok and scene.shown()["target"] == 2
	if not ok:
		print("hunt aim: %s" % [scene.shown()])
	_done(parts)
	return ok


func test_fight_then_scan() -> bool:
	TranslationServer.set_locale("pt")
	var parts: Array = await _scene("fight", "gate_0", 0, false, Layers.STRONG)
	var scene: HuntScene = parts[2]
	var hunt: HuntCore = parts[1]
	_alone_in_front(scene, 0, 3.0)
	_run(scene, {}, 1)
	var s := scene.shown()
	var ok: bool = s["target"] == 0 and s["action"] == "fight" and s["action_refusal"] == ""
	_run(scene, {"act": true}, 1)
	ok = ok and scene.fight_scene() != null and scene.shown()["fight_open"]
	ok = ok and not (scene.get_node("World") as Node3D).visible and not (scene.get_node("Hud") as CanvasLayer).visible
	_run(scene, {"act": false}, 1)
	var result: Dictionary = await _fight_through_open(scene)
	ok = ok and result.get("title", "") == tr("RESULT_VICTORY") and String(result.get("note", "")).begins_with("Escaneie")
	ok = ok and scene.fight_scene() == null and not scene.shown()["fight_open"]
	ok = ok and (scene.get_node("World") as Node3D).visible and hunt.snapshot()["wild"][0]["down"]
	ok = ok and scene.shown()["action"] == "scan" and scene.wild_sprites()[0].visible
	_run(scene, {"act": false}, 1)
	_run(scene, {"act": true}, 1)
	ok = ok and scene.shown()["scanning"] and hunt.snapshot()["card"] == [0] and scene.wild_sprites()[0].visible
	_run(scene, {"act": false}, 60)
	ok = ok and not scene.shown()["scanning"] and not scene.wild_sprites()[0].visible and scene.shown()["card"] == 1
	if not ok:
		print("hunt fight: %s, result %s, card %s" % [scene.shown(), result, hunt.snapshot()["card"]])
	_done(parts)
	return ok


## The open fight (scene.fight_scene) skipped, and A on the result's Continue: the result screen as it read.
func _fight_through_open(scene: HuntScene) -> Dictionary:
	var fight := scene.fight_scene()
	if fight == null:
		return {}
	fight.skip()
	await _tree().process_frame
	var result: Dictionary = (fight.get_node("%Result") as BattleResult).shown()
	_press(fight, JOY_BUTTON_A)
	await _tree().process_frame
	await _tree().process_frame
	return result


## A click on a wild one beside the tamer, out of the cone in front, makes it the target, kept while it is in sight;
## A acts on it within reach (docs/desenho-remake-caca.md, "A mira": "um clique troca de alvo").
func test_click_aims_beside() -> bool:
	var parts: Array = await _scene("click")
	var scene: HuntScene = parts[2]
	_alone_in_front(scene, 1, 3.0)
	scene.wild_sprites()[0].position = Vector3(0, 0, 3)  # beside: 90 degrees off the facing
	_run(scene, {}, 1)
	await _tree().process_frame
	var before: int = scene.shown()["target"]
	var at := FarmDirector._screen_rect(scene.wild_sprites()[0], scene.get_node("Camera")).get_center()
	for pressed in [true, false]:
		var click := InputEventMouseButton.new()
		click.button_index = MOUSE_BUTTON_LEFT
		click.pressed = pressed
		click.position = at
		scene.get_viewport().push_input(click, true)  # viewport coordinates, as _wild_at reads them
	_run(scene, {}, 30)
	var s := scene.shown()
	var ok: bool = before == 1 and s["target"] == 0 and s["action"] == "fight"
	if not ok:
		print("hunt click: before %d, %s, at %s" % [before, s, at])
	_done(parts)
	return ok


## A fight won in the hunt's last minutes (its 10 end the hunt): the result says the time is up, not to scan it, and
## Continue goes to the end of the hunt (docs/plano-remake-caca.md, Review Focus 3).
func test_won_as_time_runs_out() -> bool:
	TranslationServer.set_locale("pt")
	var parts: Array = await _scene("last", "gate_0", 0, false, Layers.STRONG)
	var scene: HuntScene = parts[2]
	var hunt: HuntCore = parts[1]
	hunt.tick(int(hunt.snapshot()["minutes_left"]) - 5)
	_alone_in_front(scene, 0, 3.0)
	_run(scene, {}, 1)
	var result: Dictionary = await _fight_through(scene)
	_run(scene, {}, 1)
	await _tree().process_frame
	var s := scene.shown()
	var ok: bool = result.get("title", "") == tr("RESULT_VICTORY") and result.get("note", "") == "O tempo acabou"
	ok = ok and hunt.is_over() and s["end"] == "time" and s["card"] == 0
	if not ok:
		print("hunt last minutes: %s, result %s" % [s, result])
	_done(parts)
	return ok


func test_partner_falls() -> bool:
	TranslationServer.set_locale("pt")
	var parts: Array = await _scene("falls", "gate_0", 0, false, Layers.WEAK)
	var scene: HuntScene = parts[2]
	var hunt: HuntCore = parts[1]
	_alone_in_front(scene, 0, 3.0)
	_run(scene, {}, 1)
	var result: Dictionary = await _fight_through(scene)
	var s := scene.shown()
	var ok: bool = result.get("note", "") == "Seu parceiro precisa descansar" and hunt.snapshot()["partner"]["down"]
	ok = ok and s["partner"]["down"] and not hunt.snapshot()["wild"][0]["down"] and s["target"] == 0
	ok = ok and s["action"] == "" and s["action_refusal"] == "Seu parceiro precisa descansar"
	if not ok:
		print("hunt falls: %s, result %s" % [s, result])
	_done(parts)
	return ok


func test_partner_follows() -> bool:
	var parts: Array = await _scene("follows")
	var scene: HuntScene = parts[2]
	scene.wander = false
	scene.set_tamer(Vector2(5, 2), Vector2(0, 1))  # a tamer put elsewhere takes its partner along, behind it
	var placed: Vector2 = scene.shown()["partner_at"]
	scene.set_tamer(Vector2.ZERO, Vector2(1, 0))
	_run(scene, {"move": Vector2(1, 0)}, 180)
	var s := scene.shown()
	var ok: bool = placed.distance_to(Vector2(5, 0.5)) < 0.01
	ok = ok and s["tamer"].x > 10.0 and s["partner_at"].distance_to(s["tamer"]) < 2.5
	ok = ok and s["partner_at"].x < s["tamer"].x and s["partner"]["species"] == "koromon"
	if not ok:
		print("hunt follows: %s, placed at %s" % [s, placed])
	_done(parts)
	return ok


func test_menu_ends_hunt() -> bool:
	TranslationServer.set_locale("pt")
	var parts: Array = await _scene("menu")
	var scene: HuntScene = parts[2]
	var event := InputEventAction.new()
	event.action = "hunt_menu"
	event.pressed = true
	scene.get_viewport().push_input(event)
	var s := scene.shown()
	var ok: bool = s["menu_visible"] and s["menu_text"] == "Encerrar a caça?"
	var clock: String = s["clock"]
	_run(scene, {}, 120)
	scene._process(2.0)
	ok = ok and scene.shown()["clock"] == clock  # the menu stops the hunt
	scene.answer_menu(true)
	ok = ok and scene.shown()["end"] == "left" and not scene.shown()["menu_visible"]
	if not ok:
		print("hunt menu: %s" % [scene.shown()])
	_done(parts)
	return ok


func test_time_up() -> bool:
	TranslationServer.set_locale("pt")
	var parts: Array = await _scene("time")
	var scene: HuntScene = parts[2]
	var hunt: HuntCore = parts[1]
	hunt.tick(hunt.snapshot()["minutes_left"])
	scene._process(STEP)
	var s := scene.shown()
	var ok: bool = s["end"] == "time" and s["end_text"] == "O tempo acabou"
	if not ok:
		print("hunt time: %s" % [s])
	_done(parts)
	return ok


## A wild one scared in a corner of the field runs along a wall out of it instead of staying pinned there.
func test_scared_one_leaves_the_corner() -> bool:
	var parts: Array = await _scene("corner")
	var scene: HuntScene = parts[2]
	scene.wander = false
	var corner := Vector3(FieldBuilder.SIZE.x / 2.0 - 1.0, 0, FieldBuilder.SIZE.y / 2.0 - 1.0)
	scene.set_tamer(Vector2(corner.x - 2.0, corner.z - 2.0), Vector2(1, 1))
	var sprite: Node3D = scene.wild_sprites()[0]
	sprite.position = corner
	scene._scare(0, 2.0)
	_run(scene, {"move": Vector2.ZERO}, 120)
	var ok := sprite.position.distance_to(corner) >= 3.0
	if not ok:
		print("hunt corner: %s from %s" % [sprite.position, corner])
	_done(parts)
	return ok
