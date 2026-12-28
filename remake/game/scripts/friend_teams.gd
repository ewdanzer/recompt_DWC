class_name FriendTeams
extends RefCounted
## The codes of friends' teams pasted in this game (docs/desenho-remake-codigos.md, "Times guardados"), the last pasted
## first: a text file, a line for each, its code and after a tab the name the player gave it, for every farm. One this game cannot read (a species of a newer version)
## stays there: whoever shows them asks FarmCore.read_team_code.

const TOP := 8  ## the oldest leaves
const LONGEST := 2000  ## core::kTeamCodeTop
const NAME_TOP := 20  ## letters

var codes := PackedStringArray()

var _names := {}  ## code -> its name, for those that have one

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


static func _clean(name: String) -> String:
	var out := ""
	for c in name:
		out += " " if c.unicode_at(0) < 32 or c.unicode_at(0) == 127 else c
	return out.strip_edges().left(NAME_TOP).strip_edges()


## Puts `code`, a good one, first; one that was there has the name it had.
func keep(code: String) -> void:
	var writes := _read()  # another window of the game may have written
	var now := plain(code)
	var all := PackedStringArray([now])
	for old in codes:
		if old != now and all.size() < TOP:
			all.append(old)
	codes = all
	if writes:
		_write()


func name_of(code: String) -> String:
	return _names.get(plain(code), "")


## Gives `code`, one of the kept, a name ("": none).
func rename(code: String, name: String) -> void:
	var writes := _read()
	if not codes.has(plain(code)):
		return
	_names[plain(code)] = _clean(name)
	if writes:
		_write()


func forget(code: String) -> void:
	var writes := _read()
	var at := codes.find(plain(code))
	if at < 0:
		return
	codes.remove_at(at)
	_names.erase(plain(code))
	if writes:
		_write()


func _write() -> void:
	var file := FileAccess.open(_path + ".tmp", FileAccess.WRITE)
	if file == null:
		push_warning("friends' teams not kept: %s" % error_string(FileAccess.get_open_error()))
		return
	var written := true
	for code in codes:
		var name := name_of(code)
		written = file.store_string(code + ("" if name.is_empty() else "\t" + name) + "\n") and written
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
	_names.clear()
	while codes.size() < TOP and not file.eof_reached():
		var line := file.get_line()
		var code := plain(line.get_slice("\t", 0)) if line.length() <= LONGEST + 100 else ""
		if not code.is_empty() and not codes.has(code):
			codes.append(code)
			_names[code] = _clean(line.get_slice("\t", 1)) if "\t" in line else ""
	return true
