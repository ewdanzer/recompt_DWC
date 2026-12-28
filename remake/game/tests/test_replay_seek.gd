## Back and forth in a replay (docs/desenho-remake-ordens.md, "Voltar no tempo"): BattleCore.seek and the scene's
## timeline.
extends RefCounted

const Layers := preload("res://tests/battle_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


static func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		printerr("  failed: ", what)
	return ok


## A core whose last battle is a title fought with an order.
func _fought(name: String) -> FarmCore:
	TranslationServer.set_locale("pt")
	var core := Layers.core_as(Files._fresh("seek_" + name), "koromon", 2)
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	for frame in 40:
		battle.advance(1.0 / 60.0)
	battle.order("retreat", 0, -1)
	battle.skip()
	core.finish_battle(battle)
	battle.free()
	return core


func _scene(core: FarmCore) -> BattleScene:
	var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	scene.start_replay(core, core.replay_battle())
	return scene


func _press(action: String) -> void:
	for pressed in [true, false]:
		var event := InputEventAction.new()
		event.action = action
		event.pressed = pressed
		_tree().root.push_input(event)


func test_seek_is_the_battle_at_that_tick() -> bool:
	var core := _fought("core")
	var played := core.replay_battle()
	var events := []
	played.battle_event.connect(func(e: Dictionary) -> void: events.append(e))
	var at := {}
	while not played.is_over():
		at[int(played.snapshot()["ticks"])] = [JSON.stringify(played.snapshot()), events.size()]
		played.advance(1.0 / 60.0)
	var total: int = played.snapshot()["ticks"]
	var battle := core.replay_battle()
	var ok := _check(battle.length() == total and total > 200, [battle.length(), total])
	var told := []
	battle.battle_event.connect(func(e: Dictionary) -> void: told.append(e))
	for t: int in [150, 60, total - 1, 0, 41]:
		var past: Array = battle.seek(t)
		ok = _check(JSON.stringify(battle.snapshot()) == at[t][0] and past == events.slice(0, at[t][1]), t) and ok
	ok = _check(told.is_empty(), "a seek plays nothing aloud") and ok
	# past the end holds before it, and before the start at it
	battle.seek(total + 50)
	ok = _check(not battle.is_over() and battle.snapshot()["ticks"] == total - 1, "the end is played") and ok
	battle.seek(-3)
	ok = _check(battle.snapshot()["ticks"] == 0, "the start") and ok
	# and from anywhere, over too, it plays on to the same end
	var over := []
	battle.battle_over.connect(func(r: Dictionary) -> void: over.append(r))
	battle.skip()
	battle.seek(100)
	battle.skip()
	ok = _check(over.size() == 2 and over[0] == over[1] and over[0] == played.result(), over) and ok
	battle.free()
	played.free()
	core.free()
	return ok


func test_only_a_replay_goes_back() -> bool:
	var core := Layers.core_as(Files._fresh("seek_live"), "koromon", 2)
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	battle.advance(0.5)
	var was := JSON.stringify(battle.snapshot())
	var ok := _check(battle.seek(3).is_empty() and JSON.stringify(battle.snapshot()) == was and battle.length() == 0, "a battle")
	core.abandon_battle(battle)
	battle.free()
	core.free()
	return ok


func test_the_timeline_of_the_scene() -> bool:
	var core := _fought("scene")
	var scene := await _scene(core)
	var total := scene.battle.length()
	var ok := _check(scene.shown()["timeline"].begins_with("0:00 / 0:"), scene.shown()["timeline"])
	var logs := {}
	while not scene.battle.is_over():
		logs[int(scene.battle.snapshot()["ticks"])] = scene.shown()["log"]
		scene.advance(1.0 / 60.0)
	ok = _check(scene._pause.disabled and scene._timeline.value == total, [scene._timeline.value, total]) and ok
	# back from the end: it can be paused and skipped again, with the log of then and nothing in the air
	scene.toggle_pause()
	scene.seek(200)
	ok = _check(not scene._pause.disabled and not scene._skip.disabled and not scene.shown()["over"], "back from the end") and ok
	ok = _check(scene.shown()["log"] == logs[200] and scene.shown()["numbers"] == 0 and scene.shown()["balloons"].is_empty(),
		[scene.shown()["log"], logs[200]]) and ok
	ok = _check(scene._timeline.value == 200 and scene.shown()["timeline"].begins_with("0:03 / "), scene.shown()["timeline"]) and ok
	scene.advance(1.0 / 60.0)
	ok = _check(scene.battle.snapshot()["ticks"] == 201, "it plays on") and ok
	# paused, it stays paused where it was put
	scene.toggle_pause()
	scene.seek(100)
	scene.advance(1.0)
	ok = _check(scene.shown()["paused"] and scene.battle.snapshot()["ticks"] == 100, "paused") and ok
	scene.free()
	core.free()
	return ok


## Under the result screen the controller does not reach it.
func test_the_result_covers_the_timeline() -> bool:
	TranslationServer.set_locale("pt")
	var core := Layers.core_as(Files._fresh("seek_result"), "koromon", 2)
	var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	scene.start(core, core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray()), {"id": "title_0"})
	scene.skip()
	scene.replay()
	await _tree().process_frame
	var ok := _check(scene._timeline.is_visible_in_tree() and scene._timeline.get_focus_mode_with_override() == Control.FOCUS_ALL, "in the replay")
	scene.skip()
	await _tree().process_frame
	ok = _check(scene.shown()["result"]["visible"] and scene._timeline.get_focus_mode_with_override() == Control.FOCUS_NONE, "covered") and ok
	scene.free()
	core.free()
	return ok


func test_the_timeline_with_the_controller_and_the_mouse() -> bool:
	var core := _fought("pad")
	var scene := await _scene(core)
	scene.toggle_pause()
	scene.seek(60)
	_press("ui_up")
	await _tree().process_frame
	var ok := _check(scene._timeline.has_focus(), _tree().root.gui_get_focus_owner())
	_press("ui_right")
	ok = _check(scene.battle.snapshot()["ticks"] == mini(360, scene.battle.length() - 1), scene.battle.snapshot()["ticks"]) and ok
	_press("ui_left")
	_press("ui_left")
	ok = _check(scene.battle.snapshot()["ticks"] == 0 and scene._timeline.has_focus(), scene.battle.snapshot()["ticks"]) and ok
	_press("ui_down")
	await _tree().process_frame
	ok = _check(scene._pause.has_focus(), _tree().root.gui_get_focus_owner()) and ok
	# the mouse holds it: the battle waits for it, though not paused
	scene.toggle_pause()
	scene._timeline.drag_started.emit()
	scene._timeline.value = 90
	scene.advance(1.0)
	ok = _check(scene.battle.snapshot()["ticks"] == 90, "held") and ok
	scene._timeline.drag_ended.emit(true)
	scene.advance(1.0 / 60.0)
	ok = _check(scene.battle.snapshot()["ticks"] == 91, "let go") and ok
	scene.free()
	core.free()
	return ok


func test_a_battle_has_no_timeline() -> bool:
	TranslationServer.set_locale("pt")
	var core := Layers.core_as(Files._fresh("seek_none"), "koromon", 2)
	var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	scene.start(core, core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray()), {"id": "title_0"})
	var ok := _check(scene.shown()["timeline"] == "" and not scene._timeline.is_visible_in_tree(), scene.shown()["timeline"])
	scene.free()
	core.free()
	return ok


## A shorter battle after a longer one starts at its start, and the timeline shows when it has the focus.
func test_a_shorter_replay_starts_at_its_start() -> bool:
	var core := _fought("shorter")
	var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	scene._timeline.max_value = 7200
	scene._timeline.set_value_no_signal(7000)
	scene.start_replay(core, core.replay_battle())
	var ok := _check(scene.battle.snapshot()["ticks"] == 0 and scene._timeline.value == 0, scene.battle.snapshot()["ticks"])
	var box := func() -> int: return (scene._timeline_box.get_theme_stylebox("panel") as StyleBoxFlat).border_width_top
	ok = _check(box.call() == 0, "no frame") and ok
	scene._timeline.grab_focus()
	ok = _check(box.call() > 0, "framed") and ok
	scene._pause.grab_focus()
	ok = _check(box.call() == 0, "no frame again") and ok
	scene.free()
	core.free()
	return ok
