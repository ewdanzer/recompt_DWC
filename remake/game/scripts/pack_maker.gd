class_name PackMaker
extends RefCounted
## For who makes art packs (Title's --make-art; remake/packs/README.md, "Montar a folha"): from loose pictures, one a frame,
## to a species' folder: albedo.png and anim.json, and normal.png and emissive.png when frames have theirs.
##
## A frame is <pose>_<number>.png, with "@<sixtieths of a second>" after the number for how long it stays; its relief and
## glow are <pose>_<number>.normal.png and .emissive.png. All the pictures have one size: the Digimon's foot is in the
## middle of it, on the lowest row that an idle frame paints.

const POSES: Array[String] = ["idle", "walk", "attack", "special", "hurt", "down", "win"]  ## anim.json's "battle"
const STAYS := 8  ## sixtieths, without "@"
const WIDE := 4096  ## pixels of the sheet, before a row ends
const TOP_SIDE := 8192  ## core::kMaxImageSide
const FLAT := {"normal": Color8(128, 128, 255), "emissive": Color.BLACK}  ## where a frame has no map


const FILES: Array[String] = ["albedo.png", "normal.png", "emissive.png", "anim.json"]
const _MAKING := ".making"  ## in `out`, until all is whole


## Writes the folder `out`. {"errors", "frames": how many, "size": the sheet's, "kept": the relief or glow that was there and
## that no frame brings}; with errors what was there stays as it was. Art that is already in `out` stays unless `replace`.
static func make(from: String, out: String, scale: int, replace := false) -> Dictionary:
	if scale < 1 or scale > 16:
		return _wrong(["the scale goes from 1 to 16 pixels a texel"])
	if not DirAccess.dir_exists_absolute(from):
		return _wrong(["%s: no such folder" % from])
	if from.simplify_path() == out.simplify_path():
		return _wrong(["the pictures and the species' folder must be two folders"])
	var there := FILES.filter(func(file: String) -> bool: return FileAccess.file_exists(out.path_join(file)))
	if not replace and not there.is_empty():
		return _wrong(["%s has art already: --replace writes over it" % out])
	var errors := PackedStringArray()
	var frames := _find(from, errors)
	var idle: Array = frames.filter(func(f: Dictionary) -> bool: return f["pose"] == "idle")
	if idle.is_empty() and errors.is_empty():
		errors.append("no idle_1.png: the other poses may be missing, idle may not")
	if not errors.is_empty():
		return _wrong(errors)
	var foot := Vector2i(frames[0]["side"].x / 2, 0)
	for f: Dictionary in idle:
		foot.y = maxi(foot.y, f["ground"])
	var size := _lay(frames, foot, scale)
	if maxi(size.x, size.y) > TOP_SIDE:
		return _wrong(["the sheet would be %dx%d, larger than %d: fewer or smaller frames" % [size.x, size.y, TOP_SIDE]])

	var sheets := {"albedo": Image.create_empty(size.x, size.y, false, Image.FORMAT_RGBA8)}
	for map: String in FLAT:
		if frames.any(func(f: Dictionary) -> bool: return f.has(map)):
			sheets[map] = Image.create_empty(size.x, size.y, false, Image.FORMAT_RGBA8)
			(sheets[map] as Image).fill(FLAT[map])
	for f: Dictionary in frames:
		var paint: Rect2i = f["paint"]
		var at: Vector2i = f["cell"].position + paint.position - f["corner"]
		var all := Rect2i(Vector2i.ZERO, paint.size)
		(sheets["albedo"] as Image).blit_rect(f["albedo"], all, at)
		for map: String in FLAT:
			if f.has(map):
				(sheets[map] as Image).blend_rect(f[map], all, at)  # over the flat one, where it is transparent

	var work := out.path_join(_MAKING)
	var why := _write(work, sheets, _anim(frames, scale))
	var made: Array = sheets.keys().map(func(map: String) -> String: return map + ".png") + ["anim.json"]
	for file: String in made:
		if why.is_empty() and DirAccess.rename_absolute(work.path_join(file), out.path_join(file)) != OK:
			why = "%s could not be written in %s" % [file, out]
	for file in FILES:
		if FileAccess.file_exists(work.path_join(file)):
			DirAccess.remove_absolute(work.path_join(file))
	if DirAccess.dir_exists_absolute(work):
		DirAccess.remove_absolute(work)
	if not why.is_empty():
		return _wrong([why])
	return {"errors": PackedStringArray(), "frames": frames.size(), "size": size,
			"kept": PackedStringArray(there.filter(func(file: String) -> bool: return not made.has(file)))}


## Writes the art in `work` and reads it as the game will: why not, or "".
static func _write(work: String, sheets: Dictionary, anim: String) -> String:
	if DirAccess.make_dir_recursive_absolute(work) != OK:
		return "%s cannot be written" % work.get_base_dir()
	for map: String in sheets:
		if (sheets[map] as Image).save_png(work.path_join(map + ".png")) != OK:
			return "%s.png could not be written" % map
	var file := FileAccess.open(work.path_join("anim.json"), FileAccess.WRITE)
	if file == null or not file.store_string(anim):
		return "anim.json could not be written"
	file.close()
	var art := ArtPacks.load_sheet(work.path_join("albedo.png"), work.path_join("anim.json"), false)
	if art.has("error"):
		return art["error"]
	var textures := ArtPacks.Textures.new()
	textures.sheet = ImageTexture.create_from_image(art["image"])
	return "; ".join(ArtPacks.load_maps(textures, work))


static func _wrong(errors: Array) -> Dictionary:
	return {"errors": PackedStringArray(errors), "frames": 0, "size": Vector2i.ZERO, "kept": PackedStringArray()}


## The frames in `from`, by pose and number: [{"pose", "number", "stays", "side": the picture's size, "paint": the part of
## it with paint, "ground": the row under the lowest that is not faint, "albedo", "normal", "emissive": that part}];
## `errors` gets a line for each picture that is no good.
static func _find(from: String, errors: PackedStringArray) -> Array[Dictionary]:
	var frames: Array[Dictionary] = []
	var by_name := {}
	var name_of := RegEx.create_from_string("^(%s)_([0-9]{1,4})(?:@([0-9]{1,4}))?(?:\\.(normal|emissive))?\\.png$" % "|".join(POSES))
	var pictures := []
	var maps := []
	for file in DirAccess.get_files_at(from):
		if file.get_extension().to_lower() != "png":
			continue
		var m := name_of.search(file)
		if m == null:
			errors.append("%s: not named as a frame (<%s>_<number>.png)" % [file, "|".join(POSES)])
		else:
			(pictures if m.get_string(4).is_empty() else maps).append(m)
	pictures.sort_custom(func(a: RegExMatch, b: RegExMatch) -> bool: return a.subject < b.subject)
	maps.sort_custom(func(a: RegExMatch, b: RegExMatch) -> bool: return a.subject < b.subject)
	for m: RegExMatch in pictures + maps:  # each is cut as it is read: whole, many would not fit in the memory
		var file := m.subject
		var key := "%s_%d" % [m.get_string(1), int(m.get_string(2))]
		var map := m.get_string(4)
		if by_name.has(key) if map.is_empty() else by_name.get(key, {}).has(map):
			errors.append("%s: there is another %s" % [file, key if map.is_empty() else key + "." + map])
			continue
		if not map.is_empty() and not by_name.has(key):
			errors.append("%s: there is no good %s.png" % [file, key])
			continue
		var read := ArtPacks._read(from.path_join(file), ArtPacks.MAX_IMAGE_BYTES)
		if read.has("error"):
			errors.append("%s: %s" % [file, read["error"]])
			continue
		var bytes: PackedByteArray = read["bytes"]
		var size := PackReader.png_size(bytes.slice(0, 24))
		var image := Image.new()
		if size == Vector2i.ZERO or maxi(size.x, size.y) > TOP_SIDE or image.load_png_from_buffer(bytes) != OK:
			errors.append("%s: not a PNG of up to %d pixels a side" % [file, TOP_SIDE])
			continue
		image.convert(Image.FORMAT_RGBA8)
		if not frames.is_empty() and size != frames[0]["side"]:
			errors.append("%s: %dx%d, and %s_%d has %dx%d" % [file, size.x, size.y, frames[0]["pose"], frames[0]["number"],
					frames[0]["side"].x, frames[0]["side"].y])
			continue
		if not map.is_empty():
			by_name[key][map] = image.get_region(by_name[key]["paint"])
			continue
		var paint := image.get_used_rect()
		if not paint.has_area():
			errors.append("%s: nothing painted" % file)
			continue
		by_name[key] = {"pose": m.get_string(1), "number": int(m.get_string(2)), "side": size, "paint": paint,
				"albedo": image.get_region(paint), "ground": _ground(image, paint),
				"stays": int(m.get_string(3)) if not m.get_string(3).is_empty() else STAYS}
		frames.append(by_name[key])
	frames.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		return a["number"] < b["number"] if a["pose"] == b["pose"] else POSES.find(a["pose"]) < POSES.find(b["pose"]))
	return frames


## The row under the lowest one with a pixel at least half opaque: a soft shadow is not the foot.
static func _ground(image: Image, paint: Rect2i) -> int:
	for y in range(paint.end.y - 1, paint.position.y - 1, -1):
		for x in range(paint.position.x, paint.end.x):
			if image.get_pixel(x, y).a >= 0.5:
				return y + 1
	return paint.end.y


## Gives each frame its "cell" on the sheet, in rows with a texel between them, its "corner", the picture's pixel at the
## cell's top left, whole texels away from the foot, and its "origin", the foot in texels from there. The sheet's size.
static func _lay(frames: Array[Dictionary], foot: Vector2i, scale: int) -> Vector2i:
	var pen := Vector2i.ZERO
	var tall := 0
	var size := Vector2i.ZERO
	for f in frames:
		var paint: Rect2i = f["paint"]
		var low := (Vector2(paint.position - foot) / scale).floor()
		var high := (Vector2(paint.end - foot) / scale).ceil()
		var room := Vector2i(high - low) * scale
		if pen.x > 0 and pen.x + room.x > WIDE:
			pen = Vector2i(0, pen.y + tall + scale)
			tall = 0
		f["cell"] = Rect2i(pen, room)
		f["corner"] = foot + Vector2i(low) * scale
		f["origin"] = -Vector2i(low)
		size = Vector2i(maxi(size.x, pen.x + room.x), maxi(size.y, pen.y + room.y))
		tall = maxi(tall, room.y)
		pen.x += room.x + scale
	return size


## anim.json's text. The first animation is the farm's: walk, or idle without one. A pose without frames plays idle, and
## special plays attack when there is one.
static func _anim(frames: Array[Dictionary], scale: int) -> String:
	var cells := []
	var animations := {}
	for f in frames:
		var c: Rect2i = f["cell"]
		var o: Vector2i = f["origin"]
		if not animations.has(f["pose"]):
			animations[f["pose"]] = []
		animations[f["pose"]].append({"cell": cells.size(), "duration": f["stays"]})
		cells.append({"x": c.position.x / scale, "y": c.position.y / scale, "w": c.size.x / scale, "h": c.size.y / scale,
				"origin_x": o.x, "origin_y": o.y})
	var order: Array = animations.keys()
	if animations.has("walk"):
		order.erase("walk")
		order.push_front("walk")
	var battle := {}
	for pose in POSES:
		var plays := pose if animations.has(pose) else ("attack" if pose == "special" and animations.has("attack") else "idle")
		battle[pose] = order.find(plays)
	return JSON.stringify({"scale_hd": scale, "cells": cells, "animations": order.map(func(pose: String) -> Dictionary:
		return {"frames": animations[pose]}), "battle": battle}, "  ") + "\n"
