class_name FriendTeams
extends RefCounted
## The codes of friends' teams pasted in this game (docs/desenho-remake-codigos.md, "Times guardados"), the last pasted
## first: a text file, one code a line, for every farm. One this game cannot read (a species of a newer version)
## stays there: whoever shows them asks FarmCore.read_team_code.

const TOP := 8  ## the oldest leaves
const LONGEST := 2000  ## core::kTeamCodeTop

var codes := PackedStringArray()

var _path := ""


## `path` "": they last while the game is open.
func _init(path := default_path()) -> void:
	_path = path
	_read()


## Beside the settings: nowhere in the tests, unless they ask for a file.
static func default_path() -> String:
	var settings := GameSettings.default_path()
	return "" if settings.is_empty() else settings.get_base_dir().path_join("friends.txt")


## `code` without what a message may change in it (FarmCore reads it the same).
static func plain(code: String) -> String:
	var out := ""
	for c in code.to_upper().replace("O", "0").replace("I", "1").replace("L", "1"):
		if c != "-" and c.unicode_at(0) > 32:
			out += c
	return out


## Puts `code`, a good one, first.
func keep(code: String) -> void:
	var writes := _read()  # another window of the game may have written
	var now := plain(code)
	var all := PackedStringArray([now])
	for old in codes:
		if old != now and all.size() < TOP:
			all.append(old)
	codes = all
	if not writes:
		return
	var file := FileAccess.open(_path + ".tmp", FileAccess.WRITE)
	if file == null:
		push_warning("friends' teams not kept: %s" % error_string(FileAccess.get_open_error()))
		return
	var written := file.store_string("\n".join(codes) + "\n")
	file.close()
	if not written or DirAccess.rename_absolute(_path + ".tmp", _path) != OK:
		push_warning("friends' teams not kept")


## False when there is no file to write: none asked for, or one that is there and does not open.
func _read() -> bool:
	if _path.is_empty():
		return false
	if not FileAccess.file_exists(_path):
		return true
	var file := FileAccess.open(_path, FileAccess.READ)
	if file == null:
		push_warning("friends' teams not read: %s" % error_string(FileAccess.get_open_error()))
		return false
	codes.clear()
	while codes.size() < TOP and not file.eof_reached():
		var line := file.get_line()
		var code := plain(line) if line.length() <= LONGEST else ""
		if not code.is_empty() and not codes.has(code):
			codes.append(code)
	return true
