extends RefCounted
## What each screen and moment asks of Sound (docs/desenho-remake-som.md, "Que som onde"), on the invented layers. There
## are no sounds here: Sound.asked tells what would play.

const Battle := preload("res://tests/battle_layers.gd")
const Hunt := preload("res://tests/hunt_layers.gd")
const Growth := preload("res://tests/growth_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const SoundTest := preload("res://tests/test_sound.gd")

var _songs := []
var _effects := []


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _hear(what: String, id: String) -> void:
	(_songs if what == "music" else _effects).append(id)


## From here on, what Sound is asked goes to _songs and _effects.
func _listen() -> void:
	Sound.stop_music()
	_songs.clear()
	_effects.clear()
	if not Sound.asked.is_connected(_hear):
		Sound.asked.connect(_hear)


## Ends the listening; `ok`, with what was heard when it is false.
func _heard(ok: bool) -> bool:
	Sound.asked.disconnect(_hear)
	Sound.stop_music()
	if not ok:
		print("songs %s effects %s" % [_songs, _effects])
	return ok


func _press(action: String) -> void:
	for down in [true, false]:
		var event := InputEventAction.new()
		event.action = action
		event.pressed = down
		_tree().root.push_input(event)
	await _tree().process_frame


func test_the_title_and_its_buttons() -> bool:
	await _tree().process_frame  # a sound asked for by the test before is heard before
	_listen()
	Title.save_dir = "user://test_title_none"
	var title: Title = load("res://scenes/title.tscn").instantiate()
	title.open_farm = false
	_tree().root.add_child(title)
	await _tree().process_frame
	await _tree().process_frame
	var ok: bool = _songs == ["SEQ_N_01"] and _effects.is_empty()  # the focus a screen gives is silent
	await _press("ui_down")
	ok = ok and _effects == [SoundPlayer.UI["focus"]]
	(title.get_node("%OptionsButton") as Button).pressed.emit()
	await _tree().process_frame
	ok = ok and _effects.back() == SoundPlayer.UI["confirm"]
	await _press("ui_cancel")
	ok = ok and _effects.back() == SoundPlayer.UI["back"] and _effects.size() == 3
	title.free()
	Title.save_dir = "user://save"
	return _heard(ok)


func test_a_button_that_is_off_refuses() -> bool:
	var button := Button.new()
	button.name = "Off"
	_tree().root.add_child(button)
	button.disabled = true
	button.grab_focus()
	_listen()
	await _press("ui_accept")
	var ok: bool = _effects == [SoundPlayer.UI["refuse"]]
	button.free()
	return _heard(ok)


## The farm's song, each menu's, and the farm's again.
func test_the_farm_and_its_menus() -> bool:
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	_listen()
	_tree().root.add_child(farm)
	await _tree().process_frame
	await _tree().process_frame
	var ok: bool = _songs == ["SEQ_U_06"]
	for step in [[farm.open_shop, farm.shop_menu, "SEQ_U_21"], [farm.open_match, farm.match_menu, "SEQ_N_05"],
			[farm.open_hunt, farm.gate_menu, "SEQ_N_03"]]:
		_songs.clear()
		(step[0] as Callable).call()
		await _tree().process_frame
		await _tree().process_frame
		step[1].close()
		await _tree().process_frame
		await _tree().process_frame
		ok = ok and _songs == [step[2], "SEQ_U_06"]
	farm.free()
	return _heard(ok)


## What happens on the farm, as the core tells it.
func test_the_farms_moments() -> bool:
	var director := FarmDirector.new()
	_tree().root.add_child(director)
	_listen()
	director._on_core_event("ate", 0)
	director._on_core_event("cleaned", 0)
	director._on_core_event("cured", 0)
	director._on_trained(0, 1, [])
	director._on_trained(1, 1, [])  # the trainer's round: the others in the same frame are quiet
	director._trained_at = -1
	director._on_trained(0, -1, [])
	director._on_core_event("evolved", 0)
	director._on_core_event("hungry", 0)
	var ok: bool = _effects == ["TRAINING_SE_026_1", "TRAINING_SE_092_2", "TRAINING_SE_036_2", "TRAINING_SE_027_3",
			"TRAINING_SE_027_4", "STRM_TRAINING_029_1"]
	director.free()
	return _heard(ok)


func _battle(name: String) -> BattleScene:
	var core := Battle.core_as(Files._fresh("sounds_" + name), "koromon", 2)
	var offer := {}
	for o: Dictionary in core.offers():
		if o["id"] == "title_0":
			offer = o
	var battle := core.begin_battle("title_0", PackedInt32Array([0]), PackedStringArray())
	var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	scene.set_process(false)
	scene.start(core, battle, offer)
	scene.set_meta("core", core)
	return scene


func _end(scene: BattleScene) -> void:
	var core: FarmCore = scene.get_meta("core")
	scene.free()
	core.free()


## The arena's song, the moves' sounds with the battle's events, and the result's song.
func test_a_battle_played() -> bool:
	var dir := "user://test_sound_scene"
	SoundTest.make_audio(dir)
	var index: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(dir + "/audio/index.json"))
	var moves := {}
	for id: String in Battle.BATTLE_SPECIES:  # the invented layer's moves
		moves[id + "_normal"] = {"cast": "E1", "hit": "E2"}
		moves[id + "_special"] = {"cast": "E1", "hit": "E2"}
	index["moves"] = moves
	SoundTest.write(dir + "/audio/index.json", JSON.stringify(index).to_utf8_buffer())
	Sound.use_bank(AudioBank.open(dir + "/audio"))
	_listen()
	var scene := await _battle("played")
	var field := int(scene.battle.snapshot()["field"])
	var counts := {"hit": 0, "no_damage": 0, "fell": 0}
	scene.battle.battle_event.connect(func(e: Dictionary) -> void:
		if counts.has(e["kind"]) and (e["kind"] != "hit" or String(e["move"]) != ""):
			counts[e["kind"]] += 1)
	var ok: bool = _songs == ["arena:%d" % field]
	for k in 8000:
		if scene.battle.is_over():
			break
		scene.advance(1.0 / 60.0)
	ok = ok and counts["hit"] > 0 and _effects.count("E2") == counts["hit"] and _effects.count("E1") > 0
	ok = ok and _effects.count("BATTLE_SE_066_5") == counts["fell"]
	ok = ok and _effects.count("BATTLE_SE_067_2") == counts["no_damage"]
	ok = ok and _songs.size() == 2 and _songs[1] == ("SEQ_N_15" if scene.result()["won"] else "SEQ_N_14")
	_end(scene)
	Sound.use_bank(null)
	Sound.problem = "no_output"
	return _heard(ok)


func test_a_battle_skipped_makes_no_noise() -> bool:
	_listen()
	var scene := await _battle("skipped")
	_effects.clear()
	scene.skip()
	var ok: bool = _effects.is_empty() and _songs.size() == 2 and _songs[1] in ["SEQ_N_14", "SEQ_N_15"]
	_end(scene)
	return _heard(ok)


func test_the_hunt() -> bool:
	var core := Hunt.core_as(Files._fresh("sounds_hunt"), "koromon", 2, {'"minutes": 520': '"minutes": 540'})
	var hunt := core.begin_hunt("gate_0")
	var scene: HuntScene = load("res://scenes/hunt.tscn").instantiate()
	_tree().root.add_child(scene)
	await _tree().process_frame
	_listen()
	scene.start(core, hunt, {"id": "gate_0", "terrain": "Grass", "night": false, "name": "Meadow"})
	var ok: bool = _songs == ["gate:gate_0"]
	scene._target = 0
	scene._open_fight()
	ok = ok and _songs.back() == "SEQ_N_10"
	var fight := scene.fight_scene()
	fight.set_process(false)
	fight.skip()
	var down := bool(fight.result().get("down", false))
	ok = ok and _songs.back() == ("SEQ_N_15" if down else "SEQ_N_14")
	fight.finished.emit(fight.result())
	ok = ok and (_songs.back() == "gate:gate_0" or bool(fight.result().get("over", false)))
	Sound.music("SEQ_N_15")
	_songs.clear()
	scene._on_fight_finished({"over": true})  # the time ran out in the fight: straight to the end's song
	ok = ok and _songs.is_empty()
	scene._open_menu()
	scene.answer_menu(true)
	ok = ok and _songs.back() == "SEQ_N_05"
	core.finish_hunt(hunt, PackedInt32Array())
	scene.free()
	core.free()
	return _heard(ok)


func test_the_finale() -> bool:
	_listen()
	var finale: Finale = load("res://scenes/finale.tscn").instantiate()
	_tree().root.add_child(finale)
	finale.start([])
	finale.skip()
	var ok: bool = _songs == ["SEQ_N_16", "SEQ_N_13"]
	finale.free()
	return _heard(ok)
