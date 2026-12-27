class_name RomCache
extends RefCounted
## What the remake reads from the player's ROM, extracted once by remake-extract into user://rom_cache/.
## Nothing there may enter the repository. Paths: DWC_ROM and DWC_REMAKE_EXTRACT, else the repository's defaults.

## The cache's folder; tests point it at a folder of their own.
static var cache_dir := "user://rom_cache"
## remake-extract's format of the base layer (data/*.json, "extractor"): a cache with another is extracted again.
const LAYER_FORMAT := 10
## The base layer's files, all from the same extraction.
const LAYER_FILES: Array[String] = ["species.json", "evolutions.json", "facilities.json", "rules.json", "battle.json",
		"titles.json", "hunt.json", "shop.json", "letters.json"]

static var last_error := ""
## Why ensure_audio failed: "no_rom" (no ROM or no extractor) or remake-extract's words. Apart from last_error, which
## the thread that extracts the sprites writes.
static var audio_error := ""


static func repo_path(relative: String) -> String:
	return ProjectSettings.globalize_path("res://").path_join("../..").path_join(relative).simplify_path()


static func rom_path() -> String:
	var path := OS.get_environment("DWC_ROM")
	return path if not path.is_empty() else repo_path("rom/YDIE.nds")


static func extract_path() -> String:
	var path := OS.get_environment("DWC_REMAKE_EXTRACT")
	return path if not path.is_empty() else repo_path("build/dev/remake/remake-extract")


## The absolute path of a base-layer file (one of LAYER_FILES) in the cache.
static func layer_path(file: String) -> String:
	return ProjectSettings.globalize_path(cache_dir.path_join("data").path_join(file))


static func sprite_dir(sprite_base: String) -> String:
	return cache_dir.path_join("sprites").path_join(sprite_base)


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
		for file in ["sheet.png", "sheet_hd.png", "anim.json"]:
			complete = complete and FileAccess.file_exists(sprite_dir(base).path_join(file))
	return complete


## Extracts the base layer and the sprite sets that are not in the cache yet (all again when the layer is from another
## extractor format). False (and last_error) when that fails. It waits for remake-extract (a quarter of a second or
## more), so in play FarmDirector calls it on a thread of its own.
static func ensure(bases: PackedStringArray) -> bool:
	if has_all(bases):
		return true
	if not can_extract():
		return false
	var args := PackedStringArray([rom_path(), ProjectSettings.globalize_path(cache_dir)])
	if not bases.is_empty():
		args.append("--species")
		args.append_array(bases)
	var output := []
	var code := OS.execute(extract_path(), args, output, true)
	if code != 0:
		last_error = "remake-extract exited with %d: %s" % [code, "".join(output).strip_edges()]
		return false
	return true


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
	var output := []
	var code := OS.execute(extract_path(), [rom_path(), ProjectSettings.globalize_path(cache_dir), "--audio"], output, true)
	if code != 0:
		audio_error = "remake-extract exited with %d: %s" % [code, "".join(output).strip_edges()]
		push_warning("sound: " + audio_error)
		return false
	return audio_ready()
