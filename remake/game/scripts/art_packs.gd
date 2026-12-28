class_name ArtPacks
extends RefCounted
## Art packs (remake/packs/README.md): folders in packs_dir, each with pack.json and species/<id>/albedo.png and
## anim.json. A species' art comes, in this order, from the first pack (the player's order, PacksPanel) that lists it and
## whose files pass the checks, from the local upscale of the ROM cache (sheet_hd.png), then from the original sheet
## (sheet.png). A pack may also bring songs (music) and fusion
## recipes, which FarmDirector gives to FarmCore (set_pack_fusions). Packs come from strangers: only their PNG, JSON and Ogg files
## are read, after PackReader (the core's checks) and the size limits below; never Godot resources or scripts.

## Where the player puts packs. Tests point it at their own folder.
static var packs_dir := "user://packs"

const MAX_TEXT_BYTES := 1 << 20  ## pack.json and anim.json (the core's kMaxPackTextBytes)
const MAX_IMAGE_BYTES := 64 << 20  ## an albedo.png or sheet file
const MAX_SONG_BYTES := 64 << 20  ## a song's .ogg

const MAPS: Array[String] = ["normal", "emissive"]  ## the .png a species' folder may have besides its albedo

const MAX_ART_PIXELS := 8192 * 8192  ## albedo, relief and glow together: what an albedo alone may have
const MAX_PACK_BYTES := 1 << 30  ## all the files of a pack in a .zip
## In packs_dir: {"order": folders, "off": folders}. A folder it does not name is on, after the others, by name.
const ORDER_FILE := ".packs.json"
const _INSTALLING := ".installing"

## A species' pictures on the GPU, while a sprite shows them.
class Textures extends RefCounted:
	var sheet: ImageTexture
	var relief: ImageTexture  ## null without one
	var glow: ImageTexture
	var anim: Dictionary


static var _shared := {}  ## _version of a species' folder -> WeakRef of its Textures

## Every folder of packs_dir, in the player's order: what `packs` has of it, or its "error"; "folder" and "on".
var found: Array[Dictionary] = []
## The packs that are on, found by scan(), in the player's order: {"folder", "name", "version", "author", "license",
## "species": PackedStringArray, "music": PackedStringArray, "fusions": [{"a", "b", "to"}]}.
var packs: Array[Dictionary] = []
## Why a pack, or a species' art in a pack, was skipped: "<folder>: pack.json: ..." or "<folder>: <id>: ...".
var problems := PackedStringArray()


## Reads the pack.json of every pack in packs_dir (a missing folder has no packs). Folders that start with "." are left alone.
func scan() -> void:
	packs.clear()
	found.clear()
	problems.clear()
	if not DirAccess.dir_exists_absolute(packs_dir):
		return
	var off := _kept("off")
	for folder in folders():
		var read := _read(packs_dir.path_join(folder).path_join("pack.json"), MAX_TEXT_BYTES)
		var pack := {"error": "pack.json: " + read["error"]} if read.has("error") else PackReader.read_manifest(read["bytes"])
		pack["folder"] = folder
		pack["on"] = not off.has(folder)
		found.append(pack)
		if pack["on"]:
			if pack.has("error"):
				problems.append("%s: %s" % [folder, pack["error"]])
			else:
				packs.append(pack)


## The packs' folders, in the player's order.
static func folders() -> PackedStringArray:
	var there := DirAccess.get_directories_at(packs_dir) if DirAccess.dir_exists_absolute(packs_dir) else PackedStringArray()
	there.sort()
	var out := PackedStringArray()
	for folder in _kept("order") + there:
		if there.has(folder) and not out.has(folder) and not folder.begins_with("."):
			out.append(folder)
	return out


static func set_on(folder: String, on: bool) -> bool:
	var off := _kept("off")
	if on and off.has(folder):
		off.remove_at(off.find(folder))
	elif not on and not off.has(folder):
		off.append(folder)
	return _keep(folders(), off)


## Before (-1) or after (1) its neighbour; false at the end of the list, or when it cannot be kept.
static func move(folder: String, way: int) -> bool:
	var order := folders()
	var at := order.find(folder)
	if at < 0 or at + way < 0 or at + way >= order.size():
		return false
	order[at] = order[at + way]
	order[at + way] = folder
	return _keep(order, _kept("off"))


## The system's trash: what goes there can be brought back. The tests put their own.
static var trash: Callable = OS.move_to_trash


## Takes a pack's folder to the trash; false when it stays.
static func remove(folder: String) -> bool:
	var order := folders()
	if not order.has(folder) or trash.call(ProjectSettings.globalize_path(packs_dir.path_join(folder))) != OK:
		return false
	order.remove_at(order.find(folder))
	_keep(order, _kept("off"))
	return true


const PICTURE_SIDE := 192  ## of the pictures in a menu, at most: a cell may be thousands of pixels wide


## Pictures of a pack, on or off, to show in a menu: the first cell of each of its species that opens, `count` at most.
## `wanted`: asked before each one, which may take long (this runs on a thread).
static func pictures(pack: Dictionary, count: int, wanted: Callable) -> Array[Image]:
	var out: Array[Image] = []
	for id: String in pack.get("species", []):
		if out.size() >= count or not wanted.call():
			break
		var dir := packs_dir.path_join(pack["folder"]).path_join("species").path_join(id)
		var art := load_sheet(dir.path_join("albedo.png"), dir.path_join("anim.json"), false)
		if not art.has("error") and not (art["anim"]["cells"] as Array).is_empty():
			var image := _first_cell(art)
			var side := maxi(image.get_width(), image.get_height())
			if side > PICTURE_SIDE:
				image.resize(maxi(1, image.get_width() * PICTURE_SIDE / side), maxi(1, image.get_height() * PICTURE_SIDE / side),
						Image.INTERPOLATE_LANCZOS)
			out.append(image)
	return out


static func _first_cell(art: Dictionary) -> Image:
	var scale := int(art["anim"]["scale"])
	var c: Dictionary = art["anim"]["cells"][0]
	return (art["image"] as Image).get_region(
			Rect2i(int(c["x"]) * scale, int(c["y"]) * scale, int(c["w"]) * scale, int(c["h"]) * scale))


static func _kept(key: String) -> PackedStringArray:
	var read := _read(packs_dir.path_join(ORDER_FILE), MAX_TEXT_BYTES)
	var json := JSON.new()
	var out := PackedStringArray()
	if read.has("error") or json.parse((read["bytes"] as PackedByteArray).get_string_from_utf8()) != OK or not json.data is Dictionary:
		return out
	var list: Variant = json.data.get(key)
	for folder: Variant in (list if list is Array else []):
		if folder is String:
			out.append(folder)
	return out


static func _keep(order: PackedStringArray, off: PackedStringArray) -> bool:
	var there := Array(off).filter(func(folder: String) -> bool: return order.has(folder))
	var path := packs_dir.path_join(ORDER_FILE)  # whole or not at all: a broken one would turn every pack on
	return _write(path + ".tmp", JSON.stringify({"order": order, "off": there}, "  ").to_utf8_buffer()) \
			and DirAccess.rename_absolute(path + ".tmp", path) == OK


static func _write(path: String, bytes: PackedByteArray) -> bool:
	DirAccess.make_dir_recursive_absolute(path.get_base_dir())
	var file := FileAccess.open(path, FileAccess.WRITE)
	if file == null or not file.store_buffer(bytes):
		return false
	file.flush()
	return file.get_error() == OK


## Installs the pack in the .zip at `path`, before the others: its pack.json, at the root or in one folder, and only the
## files that it lists and its species' relief and glow. "" when done, else why not: "not_pack", "broken" (its pack.json), "incomplete" (a file
## it lists is missing or damaged), "large", "exists" or "disk". `installed` is its folder then.
static var installed := ""


static func install(path: String) -> String:
	var sizes := zip_sizes(path)
	var manifests := sizes.keys().filter(func(f: String) -> bool:
		return f.get_file() == "pack.json" and f.count("/") <= 1 and not f.begins_with("__MACOSX/"))
	var zip := ZIPReader.new()
	if manifests.size() != 1 or zip.open(path) != OK:
		return "not_pack"
	if sizes[manifests[0]] > MAX_TEXT_BYTES:
		return "large"
	var root: String = manifests[0].get_base_dir()
	var folder := (path.get_file().get_basename() if root.is_empty() else root).validate_filename().left(60).lstrip(". ").strip_edges()
	if folder.is_empty():
		folder = "pack"
	for there in folders():
		if there.to_lower() == folder.to_lower():
			return "exists"
	var manifest := PackReader.read_manifest(zip.read_file(manifests[0]))
	if manifest.has("error"):
		return "broken"
	var limits := {"pack.json": MAX_TEXT_BYTES}
	var extras := []  # one that is wrong stays behind
	for id: String in manifest["species"]:
		limits["species/%s/albedo.png" % id] = MAX_IMAGE_BYTES
		limits["species/%s/anim.json" % id] = MAX_TEXT_BYTES
		for map in MAPS:
			var file := "species/%s/%s.png" % [id, map]
			var size: int = sizes.get(root.path_join(file), 0)
			if size > 0 and size <= MAX_IMAGE_BYTES:
				limits[file] = MAX_IMAGE_BYTES
				extras.append(file)
	for id: String in manifest["music"]:
		limits["music/%s.ogg" % id] = MAX_SONG_BYTES
	var total := 0
	for file: String in limits:
		var size: int = sizes.get(root.path_join(file), 0)
		total += size
		if not sizes.has(root.path_join(file)):
			return "incomplete"
		if size > limits[file] or total > MAX_PACK_BYTES:
			return "large"
	var work := packs_dir.path_join(_INSTALLING)
	_remove_work(work)
	for file: String in limits:
		var bytes := zip.read_file(root.path_join(file))
		var whole: bool = bytes.size() == sizes[root.path_join(file)] and not bytes.is_empty()
		if not whole and extras.has(file):
			continue
		if not whole or not _write(work.path_join(file), bytes):
			_remove_work(work)
			return "disk" if whole else "incomplete"
	var order := folders()
	if DirAccess.rename_absolute(work, packs_dir.path_join(folder)) != OK:
		_remove_work(work)
		return "disk"
	order.insert(0, folder)
	var off := _kept("off")
	while off.has(folder):  # one deleted while it was off
		off.remove_at(off.find(folder))
	_keep(order, off)
	installed = folder
	return ""


## What an installation left halfway; only the folder that install makes, and a link is removed, never followed.
static func _remove_work(path: String) -> void:
	if not path.begins_with(packs_dir.path_join(_INSTALLING)) or not DirAccess.dir_exists_absolute(path):
		return
	var dir := DirAccess.open(path.get_base_dir())
	if not dir.is_link(path.get_file()):
		dir = DirAccess.open(path)
		dir.include_hidden = true
		for sub in dir.get_directories():
			_remove_work(path.path_join(sub))
		for file in dir.get_files():
			dir.remove(file)
	DirAccess.remove_absolute(path)


## The files of a .zip -> the bytes each one takes unpacked, as its directory says ({} for what is not a .zip, or one of
## the 64-bit kind): ZIPReader takes that much memory without telling before.
static func zip_sizes(path: String) -> Dictionary:
	var file := FileAccess.open(path, FileAccess.READ)
	if file == null or file.get_length() < 22:
		return {}
	var tail_size := mini(file.get_length(), 22 + 0xFFFF)
	file.seek(file.get_length() - tail_size)
	var tail := file.get_buffer(tail_size)
	var end := tail.size() - 22
	while end >= 0 and tail.decode_u32(end) != 0x06054B50:
		end -= 1
	if end < 0 or end + 22 + tail.decode_u16(end + 20) != tail.size():
		return {}
	var size := tail.decode_u32(end + 12)
	# ZIPReader finds the directory by its end, this by its beginning: when the two are not the same one, it is a trick
	if size > MAX_IMAGE_BYTES or tail.decode_u32(end + 16) + size != file.get_length() - tail_size + end:
		return {}
	if end >= 20 and tail.decode_u32(end - 20) == 0x07064B50:
		return {}
	file.seek(tail.decode_u32(end + 16))
	var list := file.get_buffer(size)
	var out := {}
	var at := 0
	while at + 46 <= list.size() and list.decode_u32(at) == 0x02014B50:
		var name_end := at + 46 + list.decode_u16(at + 28)
		var name := list.slice(at + 46, name_end).get_string_from_utf8()
		if out.has(name):
			return {}  # which of the two would be read?
		out[name] = list.decode_u32(at + 24)
		at = name_end + list.decode_u16(at + 30) + list.decode_u16(at + 32)
	return out if at == list.size() else {}


## A species' art from the packs: {"source": "pack", "pack": its name, "folder", "image": Image, "anim"}, or {} when
## no pack has art for it that passes the checks. A pack whose files for it fail adds a line to `problems`, and the
## next pack is tried. With `maps`, for a sprite: instead of "image", "textures", with the relief and the glow that the pack
## has, the same for every sprite that shows the species.
func from_packs(species_id: String, maps := true) -> Dictionary:
	for pack in packs:
		if not (pack["species"] as PackedStringArray).has(species_id):
			continue
		var dir := packs_dir.path_join(pack["folder"]).path_join("species").path_join(species_id)
		var key := _version(dir) if maps else ""
		var known: Textures = null
		if maps and _shared.has(key):
			known = (_shared[key] as WeakRef).get_ref()
		if known != null:
			return {"source": "pack", "pack": pack["name"], "folder": pack["folder"], "textures": known, "anim": known.anim}
		var art := load_sheet(dir.path_join("albedo.png"), dir.path_join("anim.json"), false)
		if art.has("error"):
			problems.append("%s: %s: %s" % [pack["folder"], species_id, art["error"]])
			continue
		if maps:
			var textures := Textures.new()
			textures.sheet = ImageTexture.create_from_image(art["image"])
			textures.anim = art["anim"]
			art.erase("image")
			for why in load_maps(textures, dir):
				var line := "%s: %s: %s" % [pack["folder"], species_id, why]
				if not problems.has(line):
					problems.append(line)
			art["textures"] = textures
			for old: String in _shared.keys():
				if (_shared[old] as WeakRef).get_ref() == null:
					_shared.erase(old)
			_shared[key] = weakref(textures)
		art["source"] = "pack"
		art["pack"] = pack["name"]
		art["folder"] = pack["folder"]
		return art
	return {}


## The files of a species' folder as they are now: one that changes is read again.
static func _version(dir: String) -> String:
	var out := dir
	for file: String in ["albedo.png", "anim.json", "normal.png", "emissive.png"]:
		var path := dir.path_join(file)
		out += "|%d" % (FileAccess.get_modified_time(path) if FileAccess.file_exists(path) else 0)
	return out


## The folders of the packs that have the song `id`.
func with_song(id: String) -> Array:
	return packs.filter(func(p: Dictionary) -> bool: return (p["music"] as PackedStringArray).has(id)).map(
			func(p: Dictionary) -> String: return p["folder"])


## The song `id` ("SEQ_N_01") from the first pack that has one that opens, repeating whole; null when none does, and a
## line in `problems` for each that does not.
func music(id: String) -> AudioStreamOggVorbis:
	for pack in packs:
		if not (pack["music"] as PackedStringArray).has(id):
			continue
		var read := _load_song(packs_dir.path_join(pack["folder"]).path_join("music").path_join(id + ".ogg"))
		if read.has("song"):
			return read["song"]
		problems.append("%s: %s: %s" % [pack["folder"], id, read["error"]])
	return null


## A song's file, checked: {"song"}, or {"error"}.
static func _load_song(path: String) -> Dictionary:
	var read := _read(path, MAX_SONG_BYTES)
	if read.has("error"):
		return read
	var bytes: PackedByteArray = read["bytes"]
	var song: AudioStreamOggVorbis = null
	if bytes.slice(0, 4).get_string_from_ascii() == "OggS":
		song = AudioStreamOggVorbis.load_from_buffer(bytes)
	if song == null or song.get_length() <= 0.0:
		return {"error": "not an Ogg Vorbis file"}
	song.loop = true
	return {"song": song}


## For who makes the pack in the folder `dir` (Title's --check-pack): {"errors": what the game would refuse, "notes": what
## it would not read, and, of the `known` species when given, those that are not among them}. `core`, with the game's species and growth
## layers, checks the fusions too.
static func check(dir: String, known := PackedStringArray(), core: FarmCore = null) -> Dictionary:
	var errors := PackedStringArray()
	var notes := PackedStringArray()
	var read := _read(dir.path_join("pack.json"), MAX_TEXT_BYTES)
	var pack := read if read.has("error") else PackReader.read_manifest(read["bytes"])
	if pack.has("error"):
		errors.append("pack.json: " + pack["error"])
		return {"errors": errors, "notes": notes}
	for id: String in pack["species"]:
		var name := "species/" + id
		var art := load_sheet(dir.path_join(name).path_join("albedo.png"), dir.path_join(name).path_join("anim.json"), false)
		if art.has("error"):
			errors.append("%s: %s" % [name, art["error"]])
		else:
			var textures := Textures.new()
			textures.sheet = ImageTexture.create_from_image(art["image"])
			for why in load_maps(textures, dir.path_join(name)):
				errors.append("%s: %s" % [name, why])
		if not known.is_empty() and not known.has(id):
			notes.append(name + ": the game has no species with this ID")
		for file in _files(dir.path_join(name)):
			if not file in ["albedo.png", "anim.json"] and not MAPS.has(file.trim_suffix(".png")):
				notes.append("%s/%s: not read" % [name, file])
	for id: String in pack["music"]:
		var song := _load_song(dir.path_join("music").path_join(id + ".ogg"))
		if song.has("error"):
			errors.append("music/%s.ogg: %s" % [id, song["error"]])
	for id in _files(dir.path_join("species")):
		if not (pack["species"] as PackedStringArray).has(id):
			notes.append("species/%s: not read (pack.json does not list it)" % id)
	for file in _files(dir.path_join("music")):
		if not file.ends_with(".ogg") or not (pack["music"] as PackedStringArray).has(file.trim_suffix(".ogg")):
			notes.append("music/%s: not read (pack.json does not list it)" % file)
	if core != null:
		var said := core.set_pack_fusions([{"folder": "pack.json", "fusions": pack["fusions"]}])
		errors.append_array(said["problems"])
		for line: String in said["repeated"]:
			notes.append(line + ": the game has this pair already, and its own form stays")
	notes.sort()
	return {"errors": errors, "notes": notes}


## The names of what is in a folder; none without it.
static func _files(dir: String) -> PackedStringArray:
	if not DirAccess.dir_exists_absolute(dir):
		return PackedStringArray()
	return DirAccess.get_files_at(dir) + DirAccess.get_directories_at(dir)


## A sprite set's art from the ROM cache in `cache_dir`: the local upscale ("source": "upscaled"), else the original
## sheet ("original"); {"error"} when neither loads (the upscale's error) or there is no sprite set.
static func from_cache(sprite_base: String, cache_dir: String) -> Dictionary:
	if sprite_base.is_empty():
		return {"error": "no sprite set in the ROM"}
	return from_folder(cache_dir.path_join("sprites").path_join(sprite_base))


## The same for the set in the cache's folder `dir`.
static func from_folder(dir: String) -> Dictionary:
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
	var found := from_packs(species_id, false)
	if found.is_empty() and not sprite_base.is_empty():
		var dir := cache_dir.path_join("sprites").path_join(sprite_base)
		found = load_sheet(dir.path_join("sheet.png"), dir.path_join("anim.json"), true)
	if found.is_empty() or found.has("error") or (found["anim"]["cells"] as Array).is_empty():
		return null
	return ImageTexture.create_from_image(_first_cell(found))


## The first cell of the species' art from a pack or the ROM cache (never extracted here), for a portrait in a menu;
## null without one.
func first_frame(species_id: String, sprite_base: String, cache_dir: String) -> Texture2D:
	var found := from_packs(species_id, false)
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
	image.convert(Image.FORMAT_RGBA8)  # greys would not be read as sRGB
	return {"image": image, "anim": anim}


## Adds to `textures` the relief ("normal") and the glow ("emissive") in `dir`, each when its file is there. One that is
## wrong is left out, and why is told: the art is good without it.
static func load_maps(textures: Textures, dir: String) -> PackedStringArray:
	var wrong := PackedStringArray()
	var room := MAX_ART_PIXELS - textures.sheet.get_width() * textures.sheet.get_height()
	for map in MAPS:
		var file := map + ".png"
		if not FileAccess.file_exists(dir.path_join(file)):
			continue
		var read := _read(dir.path_join(file), MAX_IMAGE_BYTES)
		if read.has("error"):
			wrong.append("%s: %s" % [file, read["error"]])
			continue
		var bytes: PackedByteArray = read["bytes"]
		var size := PackReader.png_size(bytes.slice(0, 24))
		var image := Image.new()
		if size == Vector2i.ZERO:
			wrong.append(file + " is not a PNG")
		elif size != Vector2i(textures.sheet.get_size()):
			wrong.append(file + ": not the size of albedo.png")
		elif size.x * size.y > room:
			wrong.append(file + ": too large beside the others")
		elif image.load_png_from_buffer(bytes) != OK or image.get_size() != size:
			wrong.append(file + " does not decode")
		else:
			room -= size.x * size.y
			image.convert(Image.FORMAT_RGBA8)  # greys would not be read as sRGB
			if map == "normal":
				textures.relief = ImageTexture.create_from_image(image)
			else:
				textures.glow = ImageTexture.create_from_image(image)
	return wrong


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
