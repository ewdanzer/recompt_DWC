class_name ArtPacks
extends RefCounted
## Art packs (remake/packs/README.md): folders in packs_dir, each with pack.json and species/<id>/albedo.png and
## anim.json. A species' art comes, in this order, from the first pack (folders in name order) that lists it and
## whose files pass the checks, from the local upscale of the ROM cache (sheet_hd.png), then from the original sheet
## (sheet.png). A pack may also bring songs (music). Packs come from strangers: only their PNG, JSON and Ogg files
## are read, after PackReader (the core's checks) and the size limits below; never Godot resources or scripts.

## Where the player puts packs. Tests point it at their own folder.
static var packs_dir := "user://packs"

const MAX_TEXT_BYTES := 1 << 20  ## pack.json and anim.json (the core's kMaxPackTextBytes)
const MAX_IMAGE_BYTES := 64 << 20  ## an albedo.png or sheet file
const MAX_SONG_BYTES := 64 << 20  ## a song's .ogg

## The packs found by scan(), in folder-name order: {"folder", "name", "version", "author", "license",
## "species": PackedStringArray, "music": PackedStringArray}.
var packs: Array[Dictionary] = []
## Why a pack, or a species' art in a pack, was skipped: "<folder>: pack.json: ..." or "<folder>: <id>: ...".
var problems := PackedStringArray()


## Reads every pack.json in packs_dir (a missing folder has no packs). Folders that start with "." are left alone.
func scan() -> void:
	packs.clear()
	problems.clear()
	if not DirAccess.dir_exists_absolute(packs_dir):
		return
	var folders := DirAccess.get_directories_at(packs_dir)
	folders.sort()
	for folder in folders:
		if folder.begins_with("."):
			continue
		var read := _read(packs_dir.path_join(folder).path_join("pack.json"), MAX_TEXT_BYTES)
		if read.has("error"):
			problems.append("%s: pack.json: %s" % [folder, read["error"]])
			continue
		var manifest := PackReader.read_manifest(read["bytes"])
		if manifest.has("error"):
			problems.append("%s: %s" % [folder, manifest["error"]])
			continue
		manifest["folder"] = folder
		packs.append(manifest)


## A species' art from the packs: {"source": "pack", "pack": its name, "folder", "image": Image, "anim"}, or {} when
## no pack has art for it that passes the checks. A pack whose files for it fail adds a line to `problems`, and the
## next pack is tried.
func from_packs(species_id: String) -> Dictionary:
	for pack in packs:
		if not (pack["species"] as PackedStringArray).has(species_id):
			continue
		var dir := packs_dir.path_join(pack["folder"]).path_join("species").path_join(species_id)
		var art := load_sheet(dir.path_join("albedo.png"), dir.path_join("anim.json"), false)
		if art.has("error"):
			problems.append("%s: %s: %s" % [pack["folder"], species_id, art["error"]])
			continue
		art["source"] = "pack"
		art["pack"] = pack["name"]
		art["folder"] = pack["folder"]
		return art
	return {}


## The song `id` ("SEQ_N_01") from the first pack that has one that opens, repeating whole; null when none does, and a
## line in `problems` for each that does not.
func music(id: String) -> AudioStreamOggVorbis:
	for pack in packs:
		if not (pack["music"] as PackedStringArray).has(id):
			continue
		var read := _read(packs_dir.path_join(pack["folder"]).path_join("music").path_join(id + ".ogg"), MAX_SONG_BYTES)
		var why := String(read.get("error", ""))
		if why.is_empty():
			var bytes: PackedByteArray = read["bytes"]
			var song: AudioStreamOggVorbis = null
			if bytes.slice(0, 4).get_string_from_ascii() == "OggS":
				song = AudioStreamOggVorbis.load_from_buffer(bytes)
			if song != null and song.get_length() > 0.0:
				song.loop = true
				return song
			why = "not an Ogg Vorbis file"
		problems.append("%s: %s: %s" % [pack["folder"], id, why])
	return null


## A sprite set's art from the ROM cache in `cache_dir`: the local upscale ("source": "upscaled"), else the original
## sheet ("original"); {"error"} when neither loads (the upscale's error) or there is no sprite set.
static func from_cache(sprite_base: String, cache_dir: String) -> Dictionary:
	if sprite_base.is_empty():
		return {"error": "no sprite set in the ROM"}
	var dir := cache_dir.path_join("sprites").path_join(sprite_base)
	var upscaled := load_sheet(dir.path_join("sheet_hd.png"), dir.path_join("anim.json"), false)
	if not upscaled.has("error"):
		upscaled["source"] = "upscaled"
		return upscaled
	var original := load_sheet(dir.path_join("sheet.png"), dir.path_join("anim.json"), true)
	if not original.has("error"):
		original["source"] = "original"
		return original
	return upscaled


## The art the farm draws: from_packs, else from_cache.
func choose(species_id: String, sprite_base: String, cache_dir: String) -> Dictionary:
	var art := from_packs(species_id)
	return art if not art.is_empty() else from_cache(sprite_base, cache_dir)


## first_frame for a menu with many of them: a texture of its cell alone (not the whole sheet), and of the ROM's art the
## original sheet, which is quick to read.
func portrait(species_id: String, sprite_base: String, cache_dir: String) -> Texture2D:
	var found := from_packs(species_id)
	if found.is_empty() and not sprite_base.is_empty():
		var dir := cache_dir.path_join("sprites").path_join(sprite_base)
		found = load_sheet(dir.path_join("sheet.png"), dir.path_join("anim.json"), true)
	if found.is_empty() or found.has("error") or (found["anim"]["cells"] as Array).is_empty():
		return null
	var scale := int(found["anim"]["scale"])
	var c: Dictionary = found["anim"]["cells"][0]
	var image: Image = found["image"]
	return ImageTexture.create_from_image(image.get_region(
			Rect2i(int(c["x"]) * scale, int(c["y"]) * scale, int(c["w"]) * scale, int(c["h"]) * scale)))


## The first cell of the species' art from a pack or the ROM cache (never extracted here), for a portrait in a menu;
## null without one.
func first_frame(species_id: String, sprite_base: String, cache_dir: String) -> Texture2D:
	var found := from_packs(species_id)
	if found.is_empty() and not sprite_base.is_empty():
		found = from_cache(sprite_base, cache_dir)
	if found.is_empty() or found.has("error"):
		return null
	var anim: Dictionary = found["anim"]
	var cells: Array = anim["cells"]
	if cells.is_empty():
		return null
	var scale := int(anim["scale"])
	var c: Dictionary = cells[0]
	var atlas := AtlasTexture.new()
	atlas.atlas = ImageTexture.create_from_image(found["image"])
	atlas.region = Rect2(int(c["x"]) * scale, int(c["y"]) * scale, int(c["w"]) * scale, int(c["h"]) * scale)
	return atlas


## An image and its anim.json, both checked: {"image": Image, "anim": PackReader.read_anim's}, or {"error"}. The PNG's
## size is read from its header and checked against the cells (and the side limit) before the image is decoded.
## `original`: the image holds the cells at 1 pixel per texel (the cache's sheet.png), not at scale_hd.
static func load_sheet(image_path: String, anim_path: String, original: bool) -> Dictionary:
	var anim_read := _read(anim_path, MAX_TEXT_BYTES)
	if anim_read.has("error"):
		return {"error": "anim.json: " + anim_read["error"]}
	var image_read := _read(image_path, MAX_IMAGE_BYTES)
	var image_name := image_path.get_file()
	if image_read.has("error"):
		return {"error": "%s: %s" % [image_name, image_read["error"]]}
	var bytes: PackedByteArray = image_read["bytes"]
	var size := PackReader.png_size(bytes.slice(0, 24))
	if size == Vector2i.ZERO:
		return {"error": image_name + " is not a PNG"}
	var anim := PackReader.read_anim(anim_read["bytes"], size.x, size.y, original)
	if anim.has("error"):
		return anim
	var image := Image.new()
	if image.load_png_from_buffer(bytes) != OK or image.get_size() != size:
		return {"error": image_name + " does not decode"}
	return {"image": image, "anim": anim}


## A file's bytes, {"bytes"}, or {"error"} when it is missing or larger than `limit`.
static func _read(path: String, limit: int) -> Dictionary:
	if not FileAccess.file_exists(path):
		return {"error": "missing"}
	var f := FileAccess.open(path, FileAccess.READ)
	if f == null:
		return {"error": "cannot be read (%s)" % error_string(FileAccess.get_open_error())}
	var length := f.get_length()
	if length > limit:
		return {"error": "larger than %d bytes" % limit}
	return {"bytes": f.get_buffer(length)}
