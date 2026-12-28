extends RefCounted
## PackMaker (--make-art; remake/packs/README.md, "Montar a folha"): from loose pictures to what ArtPacks reads. Every picture
## here is drawn by code in user://test_packs_maker_<name>/.

const Packs := preload("res://tests/test_art_packs.gd")


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("pack maker: %s" % [what])
	return ok


func _fresh(name: String) -> String:
	return Packs.new()._fresh("maker_" + name)


## A picture of 40 x 48 with `rect` painted, saved as `file`.
func _frame(dir: String, file: String, rect: Rect2i, color := Color.RED, side := Vector2i(40, 48)) -> void:
	DirAccess.make_dir_recursive_absolute(dir.path_join("frames"))
	var image := Image.create_empty(side.x, side.y, false, Image.FORMAT_RGBA8)
	image.fill_rect(rect, color)
	image.save_png(dir.path_join("frames").path_join(file))


func _make(dir: String, scale := 4, replace := false) -> Dictionary:
	return PackMaker.make(dir.path_join("frames"), dir.path_join("out"), scale, replace)


func test_the_sheet_and_its_poses() -> bool:
	var dir := _fresh("poses")
	_frame(dir, "idle_1.png", Rect2i(10, 8, 20, 32))  # stands on row 40, in the middle of the picture
	_frame(dir, "idle_2@20.png", Rect2i(9, 13, 22, 27), Color.GREEN)
	_frame(dir, "idle_10.png", Rect2i(10, 8, 20, 32), Color.BLUE)  # after 2, not between 1 and 2
	_frame(dir, "attack_1.png", Rect2i(0, 0, 40, 20), Color.WHITE)  # in the air
	var said := _make(dir)
	var ok := _check(said["errors"].is_empty(), said)
	var art := ArtPacks.load_sheet(dir.path_join("out/albedo.png"), dir.path_join("out/anim.json"), false)
	if not _check(ok and not art.has("error"), art):
		return false
	var anim: Dictionary = art["anim"]
	ok = _check(anim["scale"] == 4 and anim["cells"].size() == 4 and anim["animations"].size() == 2, anim)
	ok = _check(anim["battle"] == {"idle": 0, "walk": 0, "attack": 1, "special": 1, "hurt": 0, "down": 0, "win": 0}, anim["battle"]) and ok
	ok = _check(anim["animations"][0]["frames"].map(func(f: Dictionary) -> int: return f["duration"]) == [8, 20, 8], anim) and ok
	# each frame's paint is where it was, from the foot: the middle of the picture, on the lowest row idle paints
	var wanted := [[Rect2i(10, 8, 20, 32), Color.RED], [Rect2i(9, 13, 22, 27), Color.GREEN], [Rect2i(10, 8, 20, 32), Color.BLUE],
			[Rect2i(0, 0, 40, 20), Color.WHITE]]
	var frames: Array = anim["animations"][0]["frames"] + anim["animations"][1]["frames"]
	for i in wanted.size():
		var c: Dictionary = anim["cells"][frames[i]["cell"]]
		var cell := Rect2i(c["x"] * 4, c["y"] * 4, c["w"] * 4, c["h"] * 4)
		var image: Image = (art["image"] as Image).get_region(cell)
		var paint := image.get_used_rect()
		paint.position += Vector2i(20, 40) - Vector2i(c["origin_x"], c["origin_y"]) * 4
		ok = _check(paint == wanted[i][0], [i, paint]) and ok
		var middle := image.get_used_rect().get_center()
		ok = _check(image.get_pixelv(middle).is_equal_approx(wanted[i][1]), [i, image.get_pixelv(middle)]) and ok
	Packs.new()._remove_tree(dir)
	return ok


func test_relief_and_glow_follow() -> bool:
	var dir := _fresh("maps")
	_frame(dir, "idle_1.png", Rect2i(10, 8, 20, 32))
	_frame(dir, "idle_2.png", Rect2i(10, 8, 20, 32), Color.GREEN)
	_frame(dir, "idle_1.emissive.png", Rect2i(10, 8, 20, 32), Color.YELLOW)
	_frame(dir, "idle_2.normal.png", Rect2i(0, 0, 40, 48), Color(1.0, 0.5, 0.5))
	var said := _make(dir)
	var out := dir.path_join("out")
	var art := ArtPacks.load_sheet(out.path_join("albedo.png"), out.path_join("anim.json"), false)
	if not _check(said["errors"].is_empty() and not art.has("error"), [said, art]):
		return false
	var textures := ArtPacks.Textures.new()
	textures.sheet = ImageTexture.create_from_image(art["image"])
	var ok := _check(ArtPacks.load_maps(textures, out).is_empty() and textures.relief != null and textures.glow != null, "maps")
	var at := func(file: String, cell: int) -> Color:
		var c: Dictionary = art["anim"]["cells"][cell]
		return Image.load_from_file(out.path_join(file)).get_pixel((c["x"] + c["w"] / 2) * 4, (c["y"] + c["h"] / 2) * 4)
	var glow: Color = at.call("emissive.png", 0)
	var flat: Color = at.call("normal.png", 0)
	var tilted: Color = at.call("normal.png", 1)
	ok = _check(glow.is_equal_approx(Color.YELLOW) and at.call("emissive.png", 1).get_luminance() == 0.0, "glow") and ok
	ok = _check(flat.to_html(false) == "8080ff" and tilted.r > 0.9, [flat, tilted]) and ok
	Packs.new()._remove_tree(dir)
	return ok


func test_what_it_refuses() -> bool:
	var dir := _fresh("bad")
	var ok := _check(_make(dir)["errors"].size() == 1, "no folder")
	_frame(dir, "attack_1.png", Rect2i(0, 0, 9, 9))
	ok = _check("idle" in String(_make(dir)["errors"][0]), "no idle") and ok
	_frame(dir, "idle_1.png", Rect2i(0, 0, 9, 9))
	_frame(dir, "idle_2.png", Rect2i(0, 0, 0, 0))
	_frame(dir, "idle_3.png", Rect2i(0, 0, 9, 9), Color.RED, Vector2i(41, 48))
	_frame(dir, "dance_1.png", Rect2i(0, 0, 9, 9))
	_frame(dir, "idle_7.normal.png", Rect2i(0, 0, 9, 9))
	Packs.new()._write_text(dir.path_join("frames/idle_4.png"), "not a picture")
	var said := _make(dir)
	var all := "\n".join(said["errors"])
	for file: String in ["idle_2.png", "idle_3.png", "dance_1.png", "idle_4.png", "idle_7.normal.png"]:
		ok = _check(file in all, [file, all]) and ok
	ok = _check(not DirAccess.dir_exists_absolute(dir.path_join("out")), "wrote something") and ok
	for file: String in ["idle_2.png", "idle_3.png", "dance_1.png", "idle_4.png", "idle_7.normal.png"]:
		DirAccess.remove_absolute(dir.path_join("frames").path_join(file))
	ok = _check(_make(dir, 0)["errors"].size() == 1 and _make(dir, 17)["errors"].size() == 1, "scale") and ok
	ok = _check(_make(dir)["errors"].is_empty(), "good") and ok
	# art that is there, maybe drawn by hand, is not written over unless asked
	var before := FileAccess.get_file_as_bytes(dir.path_join("out/albedo.png"))
	_frame(dir, "idle_1.png", Rect2i(0, 0, 20, 20))
	ok = _check(_make(dir)["errors"].size() == 1 and FileAccess.get_file_as_bytes(dir.path_join("out/albedo.png")) == before, "over") and ok
	ok = _check(_make(dir, 4, true)["errors"].is_empty() and FileAccess.get_file_as_bytes(dir.path_join("out/albedo.png")) != before, "asked") and ok
	Packs.new()._remove_tree(dir)
	return ok


func test_the_command() -> bool:
	var dir := _fresh("command")
	_frame(dir, "idle_1.png", Rect2i(10, 8, 20, 32))
	var title: GDScript = load("res://scripts/title.gd")
	var folders := ["--make-art", dir.path_join("frames"), dir.path_join("out")]
	var ok := true
	for wrong: Array in [["--scale=8"], ["--scale"], ["--scale", "4.5"], ["--scael", "8"]]:
		ok = _check(title._make_art(PackedStringArray(folders + wrong)) == 1, wrong) and ok
	ok = _check(title._make_art(PackedStringArray(folders + ["--scale", "8"])) == 0, "made") and ok
	ok = _check(title._make_art(PackedStringArray(folders + ["--scale", "8"])) == 1, "there already") and ok
	ok = _check(title._make_art(PackedStringArray(folders + ["--replace", "--scale", "8"])) == 0, "again") and ok
	var art := ArtPacks.load_sheet(dir.path_join("out/albedo.png"), dir.path_join("out/anim.json"), false)
	ok = _check(not art.has("error") and art["anim"]["scale"] == 8, art) and ok
	ok = _check(title._make_art(PackedStringArray(["--make-art"])) == 1, "without folders") and ok
	Packs.new()._remove_tree(dir)
	return ok


## What the maker did by hand in the folder is not lost: a relief stays when the frames bring none, and when something
## cannot be written the art of before is whole.
func test_the_art_that_was_there() -> bool:
	var dir := _fresh("before")
	var out := dir.path_join("out")
	_frame(dir, "idle_1.png", Rect2i(10, 8, 20, 32))
	_make(dir)
	Packs.new()._write_text(out.path_join("normal.png"), "painted by hand")
	var said := _make(dir, 4, true)
	var ok := _check(said["errors"].is_empty() and said["kept"] == PackedStringArray(["normal.png"])
		and FileAccess.get_file_as_string(out.path_join("normal.png")) == "painted by hand", said)
	var before := FileAccess.get_file_as_bytes(out.path_join("albedo.png"))
	_frame(dir, "idle_1.png", Rect2i(0, 0, 30, 30))
	FileAccess.set_unix_permissions(out, FileAccess.UNIX_READ_OWNER | FileAccess.UNIX_EXECUTE_OWNER)
	said = _make(dir, 4, true)
	FileAccess.set_unix_permissions(out, FileAccess.UNIX_READ_OWNER | FileAccess.UNIX_EXECUTE_OWNER | FileAccess.UNIX_WRITE_OWNER)
	ok = _check(said["errors"].size() == 1 and FileAccess.get_file_as_bytes(out.path_join("albedo.png")) == before, said) and ok
	ok = _check(_make(dir, 4, true)["errors"].is_empty() and DirAccess.get_directories_at(out).is_empty()
		and DirAccess.get_files_at(out).size() == 3, DirAccess.get_files_at(out)) and ok
	ok = _check(PackMaker.make(dir.path_join("frames"), dir.path_join("frames/"), 4)["errors"].size() == 1, "the same folder") and ok
	Packs.new()._remove_tree(dir)
	return ok


func test_the_corners_of_the_rules() -> bool:
	var dir := _fresh("corners")
	_frame(dir, "idle_1@0.png", Rect2i(10, 8, 20, 32))
	_frame(dir, "walk_1@9999.png", Rect2i(10, 8, 20, 32), Color.GREEN)
	var faint := Image.load_from_file(dir.path_join("frames/idle_1@0.png"))
	faint.fill_rect(Rect2i(10, 40, 20, 4), Color(0, 0, 0, 0.2))  # a soft shadow is not the foot
	faint.save_png(dir.path_join("frames/idle_1@0.png"))
	_frame(dir, "idle_1.normal.png", Rect2i(10, 8, 20, 4), Color(1.0, 0.5, 0.5))  # the rest is transparent: flat
	var said := _make(dir)
	var out := dir.path_join("out")
	var anim: Dictionary = ArtPacks.load_sheet(out.path_join("albedo.png"), out.path_join("anim.json"), false).get("anim", {})
	if not _check(said["errors"].is_empty() and not anim.is_empty(), said):
		return false
	var ok := _check(anim["animations"][0]["frames"][0]["duration"] == 9999 and anim["battle"]["walk"] == 0
		and anim["battle"]["idle"] == 1, anim)
	var c: Dictionary = anim["cells"][anim["animations"][1]["frames"][0]["cell"]]
	ok = _check(c["origin_y"] == 8 and c["h"] == 9, c) and ok
	var relief := Image.load_from_file(out.path_join("normal.png"))
	var flat := relief.get_pixel((c["x"] + 2) * 4, (c["y"] + 5) * 4)
	ok = _check(flat.to_html(false) == "8080ff", flat) and ok
	# one more of the same number, and a map of another size: only they are blamed
	_frame(dir, "idle_01.normal.png", Rect2i(10, 8, 20, 4))
	_frame(dir, "attack_1.emissive.png", Rect2i(0, 0, 4, 4), Color.RED, Vector2i(20, 20))
	_frame(dir, "attack_1.png", Rect2i(10, 8, 20, 32))
	said = _make(dir, 4, true)
	ok = _check(said["errors"].size() == 2, said) and ok
	Packs.new()._remove_tree(dir)
	return ok


func test_a_long_sheet_has_rows() -> bool:
	var dir := _fresh("rows")
	for i in 6:
		_frame(dir, "idle_%d.png" % (i + 1), Rect2i(0, 0, 1000, 40), Color(0.1 * i, 1, 0), Vector2i(1000, 48))
	var said := _make(dir, 8)
	var out := dir.path_join("out")
	var art := ArtPacks.load_sheet(out.path_join("albedo.png"), out.path_join("anim.json"), false)
	var ok := _check(said["errors"].is_empty() and said["size"] == Vector2i(4056, 88), said)
	for i in 6:
		var c: Dictionary = art["anim"]["cells"][i]
		var at := (art["image"] as Image).get_pixel(c["x"] * 8 + 500, c["y"] * 8 + 20)
		ok = _check(absf(at.r - 0.1 * i) < 0.01, [i, at]) and ok
	Packs.new()._remove_tree(dir)
	return ok
