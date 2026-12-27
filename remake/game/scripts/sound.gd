class_name SoundPlayer
extends Node
## The remake's sound, the autoload Sound (docs/desenho-remake-som.md, "O jogo"): each screen says its song, each moment
## its effect, by the original's names. The sounds come from the player's ROM, extracted on a thread the first time;
## until they are ready, or when they cannot be, everything here does nothing. The volumes and the mute (M) are kept in
## settings_path.
## It also gives the menus their sounds, with nothing to do in them: a button pressed, the focus walked, a menu's
## `closed`, and A on a button that is off.

## What was asked, even while silent: ["music", song or "arena:3" or "gate:gate_0"] and ["effect", name]. For the tests.
signal asked(what: String, id: String)

const FADE := 0.5  ## seconds between two songs (invented: docs/desenho-remake-som.md)
const MOST_EFFECTS := 12  ## at the same time (invented, same place)
const AGAIN := 0.06  ## seconds before the same effect may play again (invented, same place)
## The menus' sounds: the original's files; which does what is invented (docs/desenho-remake-som.md, "Que som onde").
const UI := {"focus": "UI_SE_015_2", "confirm": "UI_SE_005_1", "back": "UI_SE_005_2", "refuse": "UI_SE_026_2"}
const UI_ORDER := ["focus", "back", "confirm", "refuse"]  ## the last one asked for in a frame is heard
const BACK_BUTTONS := ["Back", "Close", "No"]  ## buttons that leave
const BUSES := {"general": "Master", "music": "Music", "effects": "Effects"}
const WALKS := ["ui_up", "ui_down", "ui_left", "ui_right", "ui_focus_next", "ui_focus_prev"]

## Where the volumes are kept. Tests point it at a file of their own.
var settings_path := GameSettings.default_path()
## Why there is no sound: "loading", "no_rom", "failed", "damaged" (some of them), "no_output"; "" when there is.
var problem := ""
var muted := false:
	set(on):
		muted = on
		_dirty = true
		_apply_volumes()

var _bank: AudioBank
var _packs: ArtPacks  ## the player's packs, read once the sounds are ready
var _thread: Thread
var _volumes := {"general": 1.0, "music": 1.0, "effects": 1.0}
var _dirty := false
var _wanted := ""  ## the song asked for, as `asked` tells it
var _playing := ""  ## the song that plays
var _song: AudioStreamPlayer
var _old: AudioStreamPlayer  ## the one that fades out
var _song_id := ""  ## what _song and _old hold
var _old_id := ""
var _song_from := 0.0  ## their levels at the last change of song: a fade starts from there
var _old_from := 0.0
var _fade := FADE  ## seconds since the last change of song
var _effects: Array[AudioStreamPlayer] = []
var _names: Array[String] = []  ## what each of _effects plays
var _last := {}  ## effect -> when it last began
var _streams := {}  ## the effects already read
var _now := 0.0
var _ui := ""  ## the menus' sound of this frame
var _ui_waits := false
var _own_frame := -1  ## the frame of the last effect asked for: a button's own sound replaces the menus'
var _walk_frame := -1


func _init() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS


func _ready() -> void:
	for bus in ["Music", "Effects"]:
		if AudioServer.get_bus_index(bus) < 0:
			AudioServer.add_bus()
			AudioServer.set_bus_name(AudioServer.bus_count - 1, bus)
	_song = _new_player("Music")
	_old = _new_player("Music")
	for i in MOST_EFFECTS:
		_effects.append(_new_player("Effects"))
		_names.append("")
	load_settings()
	if get_path() == ^"/root/Sound":  # the autoload; a test's own player leaves the menus alone
		get_tree().node_added.connect(_on_node_added)
		get_viewport().gui_focus_changed.connect(_on_focus)


func _new_player(bus: String) -> AudioStreamPlayer:
	var player := AudioStreamPlayer.new()
	player.bus = bus
	add_child(player)
	return player


## Gets the sounds, once: from the cache, else from the ROM on a thread. Without an audio output (the tests) it does
## nothing, unless `anyway`.
func prepare(anyway := false) -> void:
	if _bank != null or _thread != null:
		return
	if not anyway and AudioServer.get_driver_name() == "Dummy":
		problem = "no_output"
		return
	problem = "loading"
	_thread = Thread.new()
	_thread.start(RomCache.ensure_audio)


## The sounds are ready: the song already asked for comes in.
func use_bank(bank: AudioBank) -> void:
	_bank = bank
	_packs = ArtPacks.new()
	_packs.scan()
	_streams.clear()
	problem = "" if bank != null else "failed"
	_play_wanted()


## The player changed the packs: the song that plays comes in again when another file is its now.
func packs_changed() -> void:
	if _bank == null:
		return
	var had := _packs.with_song(_playing)
	_packs = ArtPacks.new()
	_packs.scan()
	if _packs.with_song(_playing) != had:
		_playing = ""
		_old_id = ""
		_play_wanted()


## The song `id` from now on ("" for silence). The one that already plays goes on.
func music(id: String) -> void:
	_ask(id)


func stop_music() -> void:
	_ask("")


## The song of battle arena `field` (0 to 10).
func arena_music(field: int) -> void:
	_ask("arena:%d" % field)


## The song of the hunt's gate `id`.
func gate_music(id: String) -> void:
	_ask("gate:" + id)


func _ask(wanted: String) -> void:
	if wanted == _wanted:
		return
	_wanted = wanted
	asked.emit("music", wanted)
	_play_wanted()


func _play_wanted() -> void:
	if _bank == null:
		return
	var id := _wanted
	if id.begins_with("arena:"):
		id = _bank.arena(int(id.trim_prefix("arena:")))
	elif id.begins_with("gate:"):
		id = _bank.gate(id.trim_prefix("gate:"))
	if id == _playing:
		return
	var stream := _song_of(id)
	_playing = id if stream != null else ""
	var last := _old
	_old = _song
	_song = last
	var goes_on := stream != null and _song.playing and _old_id == id  # still fading out: it comes back up
	_old_id = _song_id
	_song_id = _playing
	_old_from = _old.volume_linear
	_song_from = _song.volume_linear if goes_on else 0.0
	_fade = 0.0
	if not goes_on:
		_song.stop()
		_song.stream = stream
	_apply_fade()
	if stream != null and not goes_on:
		_song.play()


## The song `id` from the player's packs, else the ROM's; null when neither can play.
func _song_of(id: String) -> AudioStream:
	if id.is_empty():
		return null
	var known := _packs.problems.size()
	var song := _packs.music(id)
	for i in range(known, _packs.problems.size()):
		push_warning("sound: pack " + _packs.problems[i])
	return song if song != null else _from_bank(id, true)


## The ROM's sound `id`. One the index has but whose file is damaged makes the next start extract them all again.
func _from_bank(id: String, looped: bool) -> AudioStreamWAV:
	var stream := _bank.stream(id, looped)
	if stream == null and _bank.has(id) and problem.is_empty():
		problem = "damaged"
		_bank.forget()
	return stream


## Plays the effect `id`, unless it began less than AGAIN ago or MOST_EFFECTS already play.
func effect(id: String) -> void:
	if id.is_empty():
		return
	_own_frame = Engine.get_process_frames()
	_play_effect(id)


func _play_effect(id: String) -> void:
	asked.emit("effect", id)
	if _bank == null or _now - float(_last.get(id, -1.0)) < AGAIN:
		return
	var free := -1
	for i in _effects.size():
		if not _effects[i].playing:
			free = i
			break
	if free < 0:
		return
	if not _streams.has(id):
		_streams[id] = _from_bank(id, false)
	var stream: AudioStreamWAV = _streams[id]
	if stream == null:
		return
	_last[id] = _now
	_names[free] = id
	_effects[free].stream = stream
	# the DS plays one channel in the middle at half its level on each side; the songs already have theirs
	_effects[free].volume_linear = 1.0 if stream.stereo else 0.5
	_effects[free].play()


## What the move `id` sounds like when it starts ("cast") or lands ("hit").
func move_sound(id: String, when: String) -> void:
	if _bank != null:
		effect(_bank.move(id, when))


## A menu's sound: a key of UI. One a frame, the last in UI_ORDER, and none when something else sounded in it.
func ui(kind: String) -> void:
	if UI_ORDER.find(kind) > UI_ORDER.find(_ui):
		_ui = kind
	if not _ui_waits:
		_ui_waits = true
		_say_ui.call_deferred()


func _say_ui() -> void:
	var kind := _ui
	_ui = ""
	_ui_waits = false
	if _own_frame != Engine.get_process_frames():
		_play_effect(UI[kind])


## `bus`: "general", "music" or "effects"; from 0 to 1.
func volume(bus: String) -> float:
	return _volumes[bus]


func set_volume(bus: String, to: float) -> void:
	_volumes[bus] = clampf(to, 0.0, 1.0)
	_dirty = true
	_apply_volumes()


func _apply_volumes() -> void:
	for name: String in BUSES:
		var bus := AudioServer.get_bus_index(BUSES[name])
		if bus < 0:
			continue
		AudioServer.set_bus_volume_linear(bus, _volumes[name])
		AudioServer.set_bus_mute(bus, _volumes[name] <= 0.0 or (muted and name == "general"))


## Reads the volumes; what is missing or strange in the file is the default.
func load_settings() -> void:
	var file := ConfigFile.new()
	if FileAccess.file_exists(settings_path):
		file.parse(FileAccess.get_file_as_string(settings_path))
	for bus: String in _volumes:
		var v: Variant = file.get_value("sound", bus, 1.0)
		_volumes[bus] = clampf(float(v), 0.0, 1.0) if (v is float and not is_nan(v)) or v is int else 1.0
	var off: Variant = file.get_value("sound", "muted", false)
	muted = off is bool and off
	_dirty = false


## Keeps the volumes when they changed, with whatever else is in the file.
func save_settings() -> void:
	if not _dirty or settings_path.is_empty():
		return
	var file := ConfigFile.new()
	if FileAccess.file_exists(settings_path) and file.parse(FileAccess.get_file_as_string(settings_path)) != OK:
		file.clear()
	for bus: String in _volumes:
		file.set_value("sound", bus, _volumes[bus])
	file.set_value("sound", "muted", muted)
	if file.save(settings_path) == OK:
		_dirty = false


## Moves the fade and takes the sounds once the thread is done.
func advance(delta: float) -> void:
	_now += delta
	if _thread != null and not _thread.is_alive():
		var ready: bool = _thread.wait_to_finish()
		_thread = null
		use_bank(AudioBank.open(RomCache.audio_dir()) if ready else null)
		if not ready and RomCache.audio_error == "no_rom":
			problem = "no_rom"
	if _fade < FADE:
		_fade += delta
		_apply_fade()


func _apply_fade() -> void:
	var t := clampf(_fade / FADE, 0.0, 1.0)
	_song.volume_linear = lerpf(_song_from, 1.0, t)
	_old.volume_linear = _old_from * (1.0 - t)
	if t >= 1.0:
		_old.stop()
		_old.stream = null


func _process(delta: float) -> void:
	advance(delta)


func _exit_tree() -> void:
	save_settings()
	if _thread != null:
		_thread.wait_to_finish()  # remake-extract may be writing the cache
		_thread = null


## For the tests and the acceptance: what plays now.
func playing_music() -> String:
	return _playing


func music_player() -> AudioStreamPlayer:
	return _song


func music_stream() -> AudioStream:
	return _song.stream


func playing_effects() -> Array:
	var out := []
	for i in _effects.size():
		if _effects[i].playing:
			out.append(_names[i])
	return out


func effect_player(id: String) -> AudioStreamPlayer:
	var i := _names.find(id)
	return _effects[i] if i >= 0 else null


func _on_node_added(node: Node) -> void:
	if node is BaseButton:
		var kind := "back" if String(node.name) in BACK_BUTTONS else "confirm"
		(node as BaseButton).pressed.connect(ui.bind(kind))
	elif node is Control and node.has_signal("closed"):
		node.connect("closed", ui.bind("back"))


func _on_focus(_control: Control) -> void:
	if _walk_frame == Engine.get_process_frames():  # walked, not given by a menu that opens
		ui("focus")


func _input(event: InputEvent) -> void:
	for walk: String in WALKS:
		if event.is_action_pressed(walk, true):
			_walk_frame = Engine.get_process_frames()


func _unhandled_input(event: InputEvent) -> void:
	if event.is_action_pressed("sound_mute"):
		muted = not muted
		save_settings()
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("ui_accept"):  # a button that is off does not take it
		var button := get_viewport().gui_get_focus_owner() as BaseButton
		if button != null and button.disabled:
			ui("refuse")
