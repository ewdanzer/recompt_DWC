class_name AudioBank
extends RefCounted
## The sounds remake-extract --audio left in the cache's audio/ folder (index.json and one .qoa a sound) and the
## original's tables of what plays where (docs/rom-facts.md, "Som"). A file that is missing, cut or not what the index
## says is no sound (null), never an error: Godot's QOA reader trusts the sizes, so they are checked here first.

## remake-extract's format of audio/index.json ("extractor"): a cache with another is extracted again.
const AUDIO_FORMAT := 1
const FRAME := 5120  ## samples a channel in a full QOA frame (https://qoaformat.org)

var _dir := ""
var _index := {}


## The sounds in `dir`; null without an index of this format.
static func open(dir: String) -> AudioBank:
	var path := dir.path_join("index.json")
	if not FileAccess.file_exists(path):
		return null
	var parser := JSON.new()  # parse_string would write a broken file's error on the log
	if parser.parse(FileAccess.get_file_as_string(path)) != OK or not parser.data is Dictionary:
		return null
	var index: Dictionary = parser.data
	if index.get("schema") != "audio" or _whole(index.get("extractor")) != AUDIO_FORMAT \
			or not index.get("tracks") is Dictionary:
		return null
	var bank := AudioBank.new()
	bank._dir = dir
	bank._index = index
	return bank


## The sound `id` ready to play, looping where the index says when `looped`; null when there is none that can play.
func stream(id: String, looped: bool) -> AudioStreamWAV:
	var track: Variant = _index["tracks"].get(id)
	if not track is Dictionary:
		return null
	var file: Variant = track.get("file")
	var rate := _whole(track.get("rate"))
	var channels := _whole(track.get("channels"))
	var frames := _whole(track.get("frames"))
	if not file is String or file != (file as String).get_file() or rate < 4000 or rate > 96000 \
			or channels < 1 or channels > 2 or frames < 1:
		return null
	var out := AudioStreamWAV.new()
	if looped and track.has("loop"):
		var loop: Variant = track["loop"]
		if not loop is Array or (loop as Array).size() != 2:
			return null
		out.loop_begin = _whole(loop[0])
		out.loop_end = _whole(loop[1])
		if out.loop_begin < 0 or out.loop_end <= out.loop_begin or out.loop_end > frames:
			return null
		out.loop_mode = AudioStreamWAV.LOOP_FORWARD
	var path := _dir.path_join(file)
	if not FileAccess.file_exists(path):
		return null
	var bytes := FileAccess.get_file_as_bytes(path)
	if bytes.size() != _qoa_size(frames, channels) or bytes.slice(0, 4).get_string_from_ascii() != "qoaf" \
			or bytes.decode_u8(4) << 24 | bytes.decode_u8(5) << 16 | bytes.decode_u8(6) << 8 | bytes.decode_u8(7) != frames:
		return null
	out.format = AudioStreamWAV.FORMAT_QOA
	out.mix_rate = rate
	out.stereo = channels == 2
	out.data = bytes
	return out


func has(id: String) -> bool:
	return (_index["tracks"] as Dictionary).has(id)


## Takes the index away, so that RomCache.ensure_audio extracts the folder again; what is open goes on.
func forget() -> void:
	DirAccess.remove_absolute(_dir.path_join("index.json"))


## The song of battle arena `field` (0 to 10), or "".
func arena(field: int) -> String:
	var arenas: Variant = _index.get("arenas")
	return _name(arenas[field]) if arenas is Array and field >= 0 and field < (arenas as Array).size() else ""


## The song of the hunt's gate `id`, or "".
func gate(id: String) -> String:
	var gates: Variant = _index.get("gates")
	return _name(gates.get(id)) if gates is Dictionary else ""


## What the move `id` ("move_12") sounds like: `when` it starts ("cast") or lands ("hit"); "" for nothing.
func move(id: String, when: String) -> String:
	var moves: Variant = _index.get("moves")
	var sounds: Variant = moves.get(id.trim_prefix("move_")) if moves is Dictionary else null
	return _name(sounds.get(when)) if sounds is Dictionary else ""


static func _name(v: Variant) -> String:
	return v if v is String else ""


static func _whole(v: Variant) -> int:
	return int(v) if (v is float and is_finite(v)) or v is int else -1


## The size a QOA file of `frames` samples a channel must have.
static func _qoa_size(frames: int, channels: int) -> int:
	var size := 8 + frames / FRAME * (8 + channels * (16 + 8 * 256))
	var rest := frames % FRAME
	return size + (8 + channels * (16 + 8 * ((rest + 19) / 20)) if rest > 0 else 0)
