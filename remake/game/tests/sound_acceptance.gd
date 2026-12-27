extends "res://tests/hunt_shots.gd"
## The sound end to end (docs/plano-remake-som.md, task 7; remake/tests/sound_acceptance.py), on the ROM's own layers
## and sounds, extracted here into a cache of this test's own: the title and its Options, the farm, the shop, the
## battles, a battle, its result, the gates and the hunt. For each screen, sound.json in --shots-dir gets the song that
## plays and how loud the whole mix is, with the effects heard; options.png is the Options screen. Run without
## --fixed-fps: the mixer runs on the computer's clock, even with the Dummy audio driver.

const LISTEN := 0.6  ## seconds

var _told := {}
var _captures := {}


func _ready() -> void:
	var args := OS.get_cmdline_user_args()
	_dir = args[args.find("--shots-dir") + 1]
	if not RomCache.can_extract():
		print("skipped: " + RomCache.last_error)
		get_tree().quit(77)
		return
	RomCache.cache_dir = _dir.path_join("cache")
	Sound.settings_path = _dir.path_join("settings.cfg")
	Sound.load_settings()
	for bus in ["Master", "Effects"]:
		_captures[bus] = AudioEffectCapture.new()
		_captures[bus].buffer_length = 2.0
		AudioServer.add_bus_effect(AudioServer.get_bus_index(bus), _captures[bus])
	(load("res://scripts/farm.gd") as GDScript).call("render_at_1080p", get_window())
	await _story()


## hunt_shots.gd's strong Koromon, but with blows that do not end the battle at once.
func _make_farm(dir: String, minute: int, extra: Array) -> void:
	super._make_farm(dir, minute, extra)
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	Files._write(path, text.replace('"attack": 999', '"attack": 20').replace('"wisdom": 999', '"wisdom": 20'))


func _process(_delta: float) -> void:
	pass


func _story() -> void:
	Title.save_dir = _dir.path_join("no_save")
	var title: Title = load("res://scenes/title.tscn").instantiate()
	title.open_farm = false
	add_child(title)
	Sound.problem = ""
	Sound.prepare(true)
	_told["while_loading"] = [Sound.problem, Sound.playing_music()]
	var began := Time.get_ticks_msec()
	while Sound.problem == "loading" and Time.get_ticks_msec() - began < 60000:
		await get_tree().process_frame
	_told["ready"] = [Sound.problem, Time.get_ticks_msec() - began]
	await _listen("title")
	(title.get_node("%OptionsButton") as Button).pressed.emit()
	await _listen("options")
	await _shot("options")
	Sound.muted = true
	_told["muted"] = AudioServer.is_bus_mute(0)
	Sound.muted = false
	Sound.set_volume("music", 0.0)
	await _listen("music_off")
	Sound.set_volume("music", 1.0)
	title.free()

	_open_farm("sound_acceptance", 540, [])
	await _listen("farm")
	_farm.open_shop()
	await _listen("shop")
	_farm.shop_menu.close()
	_farm.open_match()
	await _listen("matches")
	var menu: MatchMenu = _farm.match_menu
	var open: Array = menu.shown()["offers"].filter(func(o: Dictionary) -> bool: return o["refusal"] == "")
	if open.is_empty():
		_fail("no battle to enter: %s" % [menu.shown()["offers"]])
		return
	menu.choose(String(open[0]["id"]))
	menu.fight()
	var scene: BattleScene = _farm.battle_scene
	_told["field"] = scene.battle.snapshot()["field"]
	await _listen("battle")
	var heard := {}
	Sound.asked.connect(func(what: String, id: String) -> void:
		if what == "effect":
			heard[id] = true)
	_captures["Effects"].clear_buffer()
	var loudest := 0.0
	for i in 40:  # the first blows
		await get_tree().create_timer(0.25).timeout
		loudest = maxf(loudest, _loudness("Effects"))
		if heard.keys().any(func(id: String) -> bool: return id not in ["BATTLE_SE_066_5", "BATTLE_SE_067_2"]) \
				and loudest > 0.001:
			break
	_told["blows"] = [heard.keys(), loudest]
	scene.skip()
	await _listen("result")
	_told["won"] = scene.result()["won"]
	scene.finished.emit(scene.result())
	await _listen("farm_again")
	_farm.open_hunt()
	await _listen("gates")
	_farm.gate_menu.enter()
	await _listen("hunt")
	_farm.hunt_scene._open_menu()
	_farm.hunt_scene.answer_menu(true)
	await _listen("hunt_end")
	var f := FileAccess.open(_dir.path_join("sound.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(_told))
	f.close()
	get_tree().quit()


## The song on the air once the fade is over, and its level where everything is mixed.
func _listen(where: String) -> void:
	await get_tree().create_timer(SoundPlayer.FADE + 0.2).timeout
	_captures["Master"].clear_buffer()
	await get_tree().create_timer(LISTEN).timeout
	_told[where] = [Sound.playing_music(), _loudness("Master")]


## The level since the last clear_buffer: 1.0 is full scale.
func _loudness(bus: String) -> float:
	var capture: AudioEffectCapture = _captures[bus]
	var sum := 0.0
	var frames := capture.get_buffer(capture.get_frames_available())
	for v in frames:
		sum += v.length_squared() / 2.0
	return sqrt(sum / maxi(1, frames.size()))
