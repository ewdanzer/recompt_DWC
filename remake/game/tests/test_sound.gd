extends RefCounted
## The sound player (SoundPlayer, the autoload Sound) over a made-up cache: songs change and loop, effects have a limit
## and do not repeat at once, volumes are kept, and whatever is missing or broken leaves the game silent
## (docs/desenho-remake-som.md). Each test has its own folder user://test_sound_<name>/; user://settings.cfg and the
## player's cache are never touched.

const RATE := 8000


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


static func be(value: int, bytes: int) -> PackedByteArray:
	var out := PackedByteArray()
	for i in range(bytes - 1, -1, -1):
		out.append((value >> (8 * i)) & 0xFF)
	return out


## A QOA file of `frames` samples a channel, all noise-free silence but valid (https://qoaformat.org).
static func qoa(frames: int, channels: int) -> PackedByteArray:
	var out := "qoaf".to_ascii_buffer()
	out.append_array(be(frames, 4))
	var left := frames
	while left > 0:
		var n := mini(left, 5120)
		var slices := ceili(n / 20.0)
		out.append_array(be(channels, 1))
		out.append_array(be(RATE, 3))
		out.append_array(be(n, 2))
		out.append_array(be(8 + channels * (16 + 8 * slices), 2))
		var rest := PackedByteArray()
		rest.resize(channels * (16 + 8 * slices))
		out.append_array(rest)
		left -= n
	return out


static func write(path: String, bytes: PackedByteArray) -> void:
	DirAccess.make_dir_recursive_absolute(path.get_base_dir())
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_buffer(bytes)
	f.close()


## A cache's audio folder: songs A and B (10 s, with a loop), one-second effects E0 to E19, and the game's tables.
static func make_audio(cache: String) -> String:
	var dir := cache.path_join("audio")
	var tracks := {}
	for id in ["A", "B"]:
		tracks[id] = {"file": id + ".qoa", "rate": RATE, "channels": 2, "frames": 10 * RATE, "loop": [RATE, 9 * RATE]}
		write(dir.path_join(id + ".qoa"), qoa(10 * RATE, 2))
	for i in 20:
		tracks["E%d" % i] = {"file": "E%d.qoa" % i, "rate": RATE, "channels": 1, "frames": RATE}
		write(dir.path_join("E%d.qoa" % i), qoa(RATE, 1))
	tracks["ROUND"] = {"file": "E0.qoa", "rate": RATE, "channels": 1, "frames": RATE, "loop": [0, RATE]}
	var index := {"schema": "audio", "extractor": 1, "tracks": tracks, "arenas": ["A", "B"], "gates": {"gate_0": "B"},
		"moves": {"7": {"cast": "E1", "hit": "E2"}}}
	write(dir.path_join("index.json"), JSON.stringify(index).to_utf8_buffer())
	return dir


func _player(name: String, with_audio := true) -> SoundPlayer:
	var dir := "user://test_sound_" + name
	if FileAccess.file_exists(dir.path_join("settings.cfg")):
		DirAccess.remove_absolute(dir.path_join("settings.cfg"))
	DirAccess.make_dir_recursive_absolute(dir)
	return _again(name, with_audio)


## A player over the folder as it is.
func _again(name: String, with_audio := true) -> SoundPlayer:
	var dir := "user://test_sound_" + name
	var sound := SoundPlayer.new()
	sound.settings_path = dir.path_join("settings.cfg")
	_tree().root.add_child(sound)
	sound.set_process(false)
	if with_audio:
		sound.use_bank(AudioBank.open(make_audio(dir)))
	return sound


func _done(sound: SoundPlayer) -> void:
	sound.free()
	Sound.load_settings()  # the buses are everyone's


func test_a_song_plays_and_loops_where_the_index_says() -> bool:
	var sound := _player("loop")
	sound.music("A")
	var stream: AudioStreamWAV = sound.music_stream()
	var ok := sound.playing_music() == "A" and stream.format == AudioStreamWAV.FORMAT_QOA and stream.stereo \
			and stream.mix_rate == RATE and stream.loop_mode == AudioStreamWAV.LOOP_FORWARD \
			and stream.loop_begin == RATE and stream.loop_end == 9 * RATE
	_done(sound)
	return ok


func test_the_same_song_goes_on_and_another_fades_in() -> bool:
	var sound := _player("fade")
	sound.music("A")
	sound.advance(1.0)
	var first := sound.music_player()
	sound.music("A")
	var ok := sound.music_player() == first and is_equal_approx(first.volume_linear, 1.0)
	sound.music("B")
	var second := sound.music_player()
	sound.advance(0.25)
	ok = ok and second != first and first.playing and absf(first.volume_linear - 0.5) < 0.01 \
			and absf(second.volume_linear - 0.5) < 0.01
	sound.advance(0.3)
	ok = ok and not first.playing and is_equal_approx(second.volume_linear, 1.0)
	sound.music("A")  # three songs within one fade: the last one asked is the one heard
	sound.music("B")
	sound.music("A")
	sound.advance(1.0)
	ok = ok and sound.playing_music() == "A" and sound.music_player().playing
	sound.stop_music()
	sound.advance(1.0)
	ok = ok and sound.playing_music() == "" and not first.playing and not second.playing
	_done(sound)
	return ok


## Leaving a menu before its song has come in: nobody jumps to full volume, and the first song goes on where it was.
func test_a_change_during_a_fade_goes_on_from_the_levels_there() -> bool:
	var sound := _player("fade_back")
	sound.music("A")
	sound.advance(1.0)
	var first := sound.music_player()
	sound.music("B")
	var second := sound.music_player()
	sound.advance(0.1)
	sound.music("A")
	var ok := sound.music_player() == first and absf(first.volume_linear - 0.8) < 0.01 \
			and absf(second.volume_linear - 0.2) < 0.01
	sound.advance(0.25)
	ok = ok and absf(first.volume_linear - 0.9) < 0.01 and absf(second.volume_linear - 0.1) < 0.01
	sound.stop_music()
	ok = ok and absf(first.volume_linear - 0.9) < 0.01
	_done(sound)
	return ok


func test_the_tables_of_the_index() -> bool:
	var sound := _player("tables")
	sound.arena_music(1)
	var ok := sound.playing_music() == "B"
	sound.arena_music(0)
	ok = ok and sound.playing_music() == "A"
	sound.gate_music("gate_0")
	ok = ok and sound.playing_music() == "B"
	sound.arena_music(77)
	ok = ok and sound.playing_music() == ""
	sound.gate_music("nowhere")
	ok = ok and sound.playing_music() == ""
	sound.move_sound("move_7", "cast")
	sound.move_sound("move_7", "hit")
	sound.move_sound("move_8", "hit")
	sound.move_sound("", "hit")
	ok = ok and sound.playing_effects() == ["E1", "E2"]
	_done(sound)
	return ok


func test_effects_have_a_limit_and_do_not_repeat_at_once() -> bool:
	var sound := _player("limit")
	for i in 20:
		sound.effect("E%d" % i)
	var ok := sound.playing_effects().size() == 12
	_done(sound)
	sound = _player("limit")
	sound.effect("E3")
	sound.advance(0.03)
	sound.effect("E3")
	ok = ok and sound.playing_effects().size() == 1
	sound.advance(0.04)
	sound.effect("E3")
	ok = ok and sound.playing_effects().size() == 2
	_done(sound)
	return ok


## A single-channel effect is at half the level on each side, as the DS centres it; and an effect never loops.
func test_an_effect_is_centred_and_ends() -> bool:
	var sound := _player("centred")
	sound.effect("ROUND")
	var player := sound.effect_player("ROUND")
	var ok := player != null and is_equal_approx(player.volume_linear, 0.5) \
			and (player.stream as AudioStreamWAV).loop_mode == AudioStreamWAV.LOOP_DISABLED
	_done(sound)
	return ok


func test_a_menu_says_one_thing_a_frame() -> bool:
	var sound := _player("ui")
	var asked := []
	sound.asked.connect(func(what: String, id: String) -> void: asked.append([what, id]))
	sound.ui("focus")
	sound.ui("confirm")
	sound.ui("back")
	await _tree().process_frame
	var ok := asked == [["effect", SoundPlayer.UI["confirm"]]]
	asked.clear()
	sound.ui("confirm")
	sound.effect("E1")  # the button's own sound
	await _tree().process_frame
	ok = ok and asked == [["effect", "E1"]]
	_done(sound)
	return ok


func test_volumes_and_mute_are_kept() -> bool:
	var sound := _player("volumes")
	var ok := sound.volume("general") == 1.0 and sound.volume("music") == 1.0 and not sound.muted
	sound.set_volume("general", 0.5)
	sound.set_volume("music", 0.0)
	sound.set_volume("effects", 7.0)
	sound.muted = true
	var master := AudioServer.get_bus_index("Master")
	var songs := AudioServer.get_bus_index("Music")
	ok = ok and AudioServer.is_bus_mute(master) and AudioServer.is_bus_mute(songs) \
			and absf(AudioServer.get_bus_volume_linear(master) - 0.5) < 0.01
	sound.save_settings()
	_done(sound)
	sound = _again("volumes")
	ok = ok and sound.volume("general") == 0.5 and sound.volume("music") == 0.0 and sound.volume("effects") == 1.0 \
			and sound.muted
	_done(sound)
	return ok


## The file is the player's to edit, and other options will live in it.
func test_a_strange_settings_file() -> bool:
	var sound := _player("strange")
	_done(sound)
	write("user://test_sound_strange/settings.cfg", "[sound]\ngeneral=\"loud\"\nmusic=-3\neffects=nan\nmuted=7\n[other]\nx=1\n".to_utf8_buffer())
	sound = _again("strange")
	var ok := sound.volume("general") == 1.0 and sound.volume("music") == 0.0 and sound.volume("effects") == 1.0 \
			and not sound.muted
	sound.set_volume("music", 0.25)
	sound.save_settings()
	var file := ConfigFile.new()
	file.load("user://test_sound_strange/settings.cfg")
	ok = ok and int(file.get_value("other", "x", 0)) == 1 and float(file.get_value("sound", "music", 0)) == 0.25
	_done(sound)
	write("user://test_sound_strange/settings.cfg", PackedByteArray([1, 2, 91, 91, 61, 0, 200]))
	sound = _again("strange")
	ok = ok and sound.volume("general") == 1.0
	_done(sound)
	return ok


func test_without_the_sound_nothing_breaks() -> bool:
	var sound := _player("silent", false)
	sound.music("A")
	sound.effect("E1")
	sound.arena_music(1)
	sound.advance(1.0)
	var ok := sound.playing_music() == "" and sound.playing_effects().is_empty()
	sound.use_bank(AudioBank.open(make_audio("user://test_sound_silent")))  # ready at last: the screen's song comes in
	ok = ok and sound.playing_music() == "B"
	sound.music("NOT_THERE")
	sound.effect("NOT_THERE")
	ok = ok and sound.playing_music() == "" and sound.playing_effects().is_empty()
	_done(sound)
	return ok


func test_broken_files_are_silent() -> bool:
	var dir := make_audio("user://test_sound_broken")
	var whole := qoa(RATE, 1)
	write(dir.path_join("E0.qoa"), whole.slice(0, 300))  # cut
	write(dir.path_join("E1.qoa"), PackedByteArray())
	write(dir.path_join("E2.qoa"), "RIFF".to_ascii_buffer() + whole.slice(4))
	DirAccess.remove_absolute(dir.path_join("E3.qoa"))
	var bank := AudioBank.open(dir)
	var ok := bank != null
	for id in ["E0", "E1", "E2", "E3"]:
		ok = ok and bank.stream(id, false) == null
	ok = ok and bank.stream("E4", false) != null
	for text in ["", "[]", "{}", "{\"schema\":\"audio\",\"extractor\":0,\"tracks\":{}}",
			"{\"schema\":\"audio\",\"extractor\":1,\"tracks\":[]}", "{\"schema\":\"audio\""]:
		write(dir.path_join("index.json"), text.to_utf8_buffer())
		ok = ok and AudioBank.open(dir) == null
	var odd := {"schema": "audio", "extractor": 1, "arenas": "x", "gates": [], "moves": {"7": 3}, "tracks": {
		"E4": {"file": "../E4.qoa", "rate": RATE, "channels": 1, "frames": RATE}, "E5": 5,
		"E6": {"file": "E6.qoa", "rate": RATE, "channels": 1, "frames": RATE, "loop": [500, 100]},
		"E7": {"file": "E7.qoa", "rate": 0, "channels": 9, "frames": -1}}}
	write(dir.path_join("index.json"), JSON.stringify(odd).to_utf8_buffer())
	bank = AudioBank.open(dir)
	for id in ["E4", "E5", "E6", "E7"]:
		ok = ok and bank.stream(id, true) == null
	return ok and bank.arena(0) == "" and bank.gate("gate_0") == "" and bank.move("move_7", "hit") == ""


## A sound the index promises and the folder lost: Options says so, and the next start extracts them again.
func test_a_lost_file_is_extracted_again() -> bool:
	var sound := _player("lost")
	var dir := "user://test_sound_lost/audio"
	DirAccess.remove_absolute(dir.path_join("B.qoa"))
	sound.effect("not in the index")
	sound.music("A")
	var ok := sound.problem == "" and AudioBank.open(dir) != null
	sound.music("B")
	ok = ok and sound.problem == "damaged" and AudioBank.open(dir) == null
	sound.music("A")  # the others still play
	ok = ok and sound.playing_music() == "A"
	_done(sound)
	return ok


## remake-extract cannot run (no ROM): silent, with the reason for the Options screen; and leaving meanwhile is safe.
func test_no_rom_and_leaving_while_it_is_extracted() -> bool:
	var rom := OS.get_environment("DWC_ROM")
	var cache := RomCache.cache_dir
	RomCache.cache_dir = "user://test_sound_no_rom"
	OS.set_environment("DWC_ROM", "/nowhere/game.nds")
	var sound := _player("no_rom", false)
	sound.prepare(true)
	var ok := sound.problem == "loading"
	for i in 100:
		sound.advance(0.01)
		if sound.problem != "loading":
			break
		await _tree().create_timer(0.02).timeout
	ok = ok and sound.problem == "no_rom"
	_done(sound)
	sound = _player("no_rom", false)
	sound.prepare(true)
	_done(sound)  # waits for the thread
	if rom.is_empty():
		OS.unset_environment("DWC_ROM")
	else:
		OS.set_environment("DWC_ROM", rom)
	RomCache.cache_dir = cache
	return ok


## Without an output (the tests, a computer without a sound card) nothing is extracted.
func test_no_output_asks_for_nothing() -> bool:
	var sound := _player("no_output", false)
	sound.prepare()
	var ok := sound.problem == "no_output" if AudioServer.get_driver_name() == "Dummy" else true
	_done(sound)
	return ok
