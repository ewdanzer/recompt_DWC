class_name RomCache
extends RefCounted
## What the remake reads from the player's ROM, extracted once by remake-extract into user://rom_cache/.
## Nothing there may enter the repository. The packaged game has the file the player chose (use_rom) and the extractor
## beside it; the editor has DWC_ROM, else that file, else the repository's ROM, and DWC_REMAKE_EXTRACT, else its build.

## The cache's folder; tests point it at a folder of their own.
static var cache_dir := "user://rom_cache"
## remake-extract's format of the base layer (data/*.json, "extractor"): a cache with another is extracted again.
const LAYER_FORMAT := 12
## The base layer's files, all from the same extraction.
const LAYER_FILES: Array[String] = ["species.json", "evolutions.json", "facilities.json", "rules.json", "battle.json",
		"titles.json", "hunt.json", "shop.json", "letters.json"]

## Where the path of the ROM the player chose is kept.
static var rom_file := "user://rom.txt"
## The ROM taken out of a .zip.
static var unzipped := "user://rom.nds"

## A sprite set to go with the tables (without one the extractor takes them all): the first Digimon's.
const _FIRST_SET := "m007_botamon"

static var last_error := ""
static var _icons := {}  ## path -> Texture2D
## Why ensure_audio failed: "no_rom" (no ROM or no extractor) or remake-extract's words. Apart from last_error, which
## the thread that extracts the sprites writes.
static var audio_error := ""


static func repo_path(relative: String) -> String:
	return ProjectSettings.globalize_path("res://").path_join("../..").path_join(relative).simplify_path()


static func rom_path() -> String:
	var path := "" if packaged() else OS.get_environment("DWC_ROM")
	if not path.is_empty():
		return path
	path = FileAccess.get_file_as_string(rom_file).strip_edges() if FileAccess.file_exists(rom_file) else ""
	if not path.is_empty() and FileAccess.file_exists(path):
		return path
	return "" if packaged() else repo_path("rom/YDIE.nds")


static func extract_path() -> String:
	var path := "" if packaged() else OS.get_environment("DWC_REMAKE_EXTRACT")
	if not path.is_empty():
		return path
	return beside("remake-extract") if packaged() else repo_path("build/dev/remake/remake-extract")


## True in the exported game (tools/package_remake.sh), which knows no repository.
static func packaged() -> bool:
	return not OS.has_feature("editor")


## A file beside the packaged game.
static func beside(file: String) -> String:
	return OS.get_executable_path().get_base_dir().path_join(file)


## True when something is still to be taken from the ROM (the tables or some sprites) and there is no ROM to take it from.
static func needs_rom() -> bool:
	return not can_extract() and (not has_all(PackedStringArray()) or not missing_sets().is_empty())


## `path` from the root: the player's may be relative to the folder the game was started in.
static func absolute(path: String) -> String:
	path = ProjectSettings.globalize_path(path)
	return path if path.is_absolute_path() else OS.get_environment("PWD").path_join(path).simplify_path()


## The one .nds among a zip's files ("" when there is none, or more); macOS adds files of its own beside each.
static func game_in(files: PackedStringArray) -> String:
	var games := Array(files).filter(func(f: String) -> bool:
		return f.get_extension().to_lower() == "nds" and not f.begins_with("__MACOSX/") and not f.get_file().begins_with("._"))
	return games[0] if games.size() == 1 else ""


## Takes `path` (a .nds, or a .zip with one inside) as the player's ROM: extracts the tables from it and, when that
## works, remembers it. "" when done, else why not: "not_found", "zip", "disk", "wrong_rom" (last_error has the
## extractor's words), "no_extractor", "failed". It takes a second or so: the ROM's screen calls it on a thread.
static func use_rom(path: String) -> String:
	path = absolute(path)
	if not FileAccess.file_exists(path):
		return "not_found"
	if not FileAccess.file_exists(extract_path()):
		return "no_extractor"
	var rom := path
	if path.get_extension().to_lower() == "zip":
		var why := _unzip(path)
		if not why.is_empty():
			return why
		rom = ProjectSettings.globalize_path(unzipped)
	var code := _extract(rom, PackedStringArray([_FIRST_SET]))
	if code != 0:
		if rom != path:
			DirAccess.remove_absolute(rom)  # what came out of the zip is no use
		return "wrong_rom" if code == 2 else "failed"
	var file := FileAccess.open(rom_file, FileAccess.WRITE)
	if file == null or not file.store_string(rom):
		return "disk"
	return ""


static func _unzip(path: String) -> String:
	var zip := ZIPReader.new()
	if zip.open(path) != OK:
		return "zip"
	var game := game_in(zip.get_files())
	var bytes := PackedByteArray() if game.is_empty() else zip.read_file(game)
	zip.close()
	if bytes.is_empty():
		return "zip"
	var file := FileAccess.open(unzipped, FileAccess.WRITE)
	if file == null:
		return "disk"
	var kept := file.store_buffer(bytes)
	file.close()
	if not kept:
		DirAccess.remove_absolute(unzipped)
	return "" if kept else "disk"


## The sprite sets of the base layer that the cache lacks.
static func missing_sets() -> PackedStringArray:
	var out := PackedStringArray()
	var layer: Variant = JSON.parse_string(FileAccess.get_file_as_string(layer_path("species.json")))
	for s: Dictionary in (layer.get("species", []) if layer is Dictionary else []):
		var base := String(s.get("sprite_base", ""))
		if not base.is_empty() and not out.has(base) and not _has_set(base):
			out.append(base)
	return out


static func _has_set(base: String) -> bool:
	return ["sheet.png", "sheet_hd.png", "anim.json"].all(func(file: String) -> bool:
		return FileAccess.file_exists(sprite_dir(base).path_join(file)))


## The absolute path of a base-layer file (one of LAYER_FILES) in the cache.
static func layer_path(file: String) -> String:
	return ProjectSettings.globalize_path(cache_dir.path_join("data").path_join(file))


static func sprite_dir(sprite_base: String) -> String:
	return cache_dir.path_join("sprites").path_join(sprite_base)


## The icon of a shop record (FarmCore.item_record), 4x the ROM's; null when the cache has none.
static func icon(record: int) -> Texture2D:
	var path := cache_dir.path_join("icons/%03d.png" % record)
	if not _icons.has(path):
		if record < 0 or not FileAccess.file_exists(path):
			return null
		var image := Image.load_from_file(path)
		if image == null:
			return null
		image.generate_mipmaps()
		_icons[path] = ImageTexture.create_from_image(image)
	return _icons[path]


## `button` with a record's icon before its text, at most `width` wide.
static func put_icon(button: Button, record: int, width: int) -> void:
	button.icon = icon(record)
	button.add_theme_constant_override("icon_max_width", width)
	button.add_theme_constant_override("h_separation", 12)
	button.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS


## True when the ROM and the extractor are there; otherwise last_error says what is missing.
static func can_extract() -> bool:
	if not FileAccess.file_exists(rom_path()):
		last_error = "no ROM at " + rom_path()
		return false
	if not FileAccess.file_exists(extract_path()):
		last_error = "no remake-extract at " + extract_path()
		return false
	return true


## True when the base layer at `path` exists and was written by this extractor format (LAYER_FORMAT).
static func layer_is_current(path: String) -> bool:
	if not FileAccess.file_exists(path):
		return false
	var layer: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
	if not layer is Dictionary:
		return false
	var extractor: Variant = layer.get("extractor")
	return (extractor is int or extractor is float) and int(extractor) == LAYER_FORMAT


## True when the cache holds the current base layer and every file of these sprite sets: ensure has nothing to do.
static func has_all(bases: PackedStringArray) -> bool:
	var complete := true
	for file in LAYER_FILES:
		complete = complete and layer_is_current(cache_dir.path_join("data").path_join(file))
	for base in bases:
		complete = complete and _has_set(base)
	return complete


## Extracts the base layer and the sprite sets that are not in the cache yet (all again when the layer is from another
## extractor format). False (and last_error) when that fails. It waits for remake-extract (a quarter of a second or
## more), so in play FarmDirector calls it on a thread of its own.
static func ensure(bases: PackedStringArray) -> bool:
	if has_all(bases):
		return true
	if not can_extract():
		return false
	return _extract(rom_path(), bases) == 0


## The extractor's exit code; other than 0, last_error has its words.
static func _extract(rom: String, bases: PackedStringArray) -> int:
	var args := PackedStringArray([rom, ProjectSettings.globalize_path(cache_dir)])
	if not bases.is_empty():
		args.append("--species")
		args.append_array(bases)
	var words := PackedStringArray()
	var code := _run(args, words)
	if code != 0:
		last_error = "remake-extract exited with %d: %s" % [code, "".join(words).strip_edges()]
	return code


## Runs the extractor to its end; `words` gets what it printed. Not OS.execute with an output, which goes through a shell:
## there, a ROM called $(something).nds would be a command.
static func _run(args: PackedStringArray, words: PackedStringArray) -> int:
	var process := OS.execute_with_pipe(extract_path(), args)
	if process.is_empty():
		words.append("it did not start")
		return -1
	for pipe: FileAccess in [process["stdio"], process["stderr"]]:
		while true:  # each piece waits for the next, until the extractor closes its end
			var piece := pipe.get_buffer(4096)
			if piece.is_empty():
				break
			words.append(piece.get_string_from_utf8())
	while OS.is_process_running(process["pid"]):
		OS.delay_msec(5)
	return OS.get_process_exit_code(process["pid"])


## The sounds' folder in the cache (AudioBank).
static func audio_dir() -> String:
	return cache_dir.path_join("audio")


static func audio_ready() -> bool:
	return AudioBank.open(audio_dir()) != null


## Extracts the ROM's sounds when the cache lacks them, about a second (SoundPlayer calls it on a thread). False, and
## audio_error, when that fails.
static func ensure_audio() -> bool:
	if audio_ready():
		return true
	if not FileAccess.file_exists(rom_path()) or not FileAccess.file_exists(extract_path()):
		audio_error = "no_rom"
		return false
	var words := PackedStringArray()
	var code := _run(PackedStringArray([rom_path(), ProjectSettings.globalize_path(cache_dir), "--audio"]), words)
	if code != 0:
		audio_error = "remake-extract exited with %d: %s" % [code, "".join(words).strip_edges()]
		push_warning("sound: " + audio_error)
		return false
	return audio_ready()
