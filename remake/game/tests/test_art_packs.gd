extends RefCounted
## Art packs (remake/packs/README.md): PackReader's checks, ArtPacks' scan and the order pack -> local upscale ->
## original sheet, and the farm drawing what they choose. Every pack and cache here is drawn by code in
## user://test_packs_<name>/; ArtPacks.packs_dir points there, never at the player's user://packs.

const ROOT := "user://test_packs_"
const NO_PACKS := "user://test_packs_none"  ## a folder that is never made: no packs
const CELL := Vector2i(8, 6)  ## original texels of every test cell


func _fresh(name: String) -> String:
	var dir := ROOT + name
	_remove_tree(dir)
	DirAccess.make_dir_recursive_absolute(dir.path_join("packs"))
	ArtPacks.packs_dir = dir.path_join("packs")
	return dir


func _remove_tree(path: String) -> void:
	if not path.begins_with(ROOT) or not DirAccess.dir_exists_absolute(path):
		return
	var dir := DirAccess.open(path)
	dir.include_hidden = true  # the packs' order
	for sub in dir.get_directories():
		_remove_tree(path.path_join(sub))
	for file in dir.get_files():
		DirAccess.remove_absolute(path.path_join(file))
	DirAccess.remove_absolute(path)


func _write_text(path: String, text: String) -> void:
	DirAccess.make_dir_recursive_absolute(path.get_base_dir())
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()


## `cells` cells of CELL texels in a row, at `scale` pixels per texel, all in `color`.
func _sheet(cells: int, scale: int, color: Color) -> Image:
	var image := Image.create_empty(cells * CELL.x * scale, CELL.y * scale, false, Image.FORMAT_RGBA8)
	image.fill(color)
	return image


func _anim_text(cells: int, scale: int) -> String:
	var list := []
	for i in cells:
		list.append('{"x": %d, "y": 0, "w": %d, "h": %d, "origin_x": %d, "origin_y": %d}' % [i * CELL.x, CELL.x,
				CELL.y, CELL.x / 2, CELL.y - 1])
	return '{"scale_hd": %d, "cells": [%s], "animations": [{"frames": [{"cell": 0, "duration": 8}, {"cell": %d, "duration": 8}]}]}' % [
			scale, ", ".join(list), cells - 1]


## species/<id>/albedo.png and anim.json in pack folder `folder`.
func _write_art(folder: String, id: String, cells: int, scale: int, color: Color) -> void:
	var dir := ArtPacks.packs_dir.path_join(folder).path_join("species").path_join(id)
	DirAccess.make_dir_recursive_absolute(dir)
	_sheet(cells, scale, color).save_png(dir.path_join("albedo.png"))
	_write_text(dir.path_join("anim.json"), _anim_text(cells, scale))


func _write_manifest(folder: String, species: Array) -> void:
	var ids := ", ".join(species.map(func(s: String) -> String: return '"%s"' % s))
	_write_text(ArtPacks.packs_dir.path_join(folder).path_join("pack.json"),
			'{"format": 1, "name": "Pack %s", "version": "1", "author": "Tests", "license": "CC0-1.0", "species": [%s]}'
			% [folder, ids])


## A ROM cache in `dir`/cache with sprite set `base`: sheet.png (1x), sheet_hd.png (4x) and anim.json.
func _write_cache(dir: String, base: String) -> String:
	var cache := dir.path_join("cache")
	var sprites := cache.path_join("sprites").path_join(base)
	DirAccess.make_dir_recursive_absolute(sprites)
	_sheet(2, 1, Color.BLUE).save_png(sprites.path_join("sheet.png"))
	_sheet(2, 4, Color.GREEN).save_png(sprites.path_join("sheet_hd.png"))
	_write_text(sprites.path_join("anim.json"), _anim_text(2, 4))
	return cache


func _done(dir: String, ok: bool) -> bool:
	_remove_tree(dir)
	ArtPacks.packs_dir = NO_PACKS
	return ok


func test_reader_checks_a_manifest() -> bool:
	var good := PackReader.read_manifest('{"format": 1, "name": "N", "version": "2", "author": "A", "license": "L", "species": ["botamon", "newmon"]}'.to_utf8_buffer())
	var ok: bool = not good.has("error") and good["name"] == "N" and good["license"] == "L"
	ok = ok and good["species"] == PackedStringArray(["botamon", "newmon"])
	var bad := PackReader.read_manifest('{"format": 1, "name": "N"'.to_utf8_buffer())
	ok = ok and String(bad.get("error", "")).begins_with("pack.json:")
	if not ok:
		printerr(good, bad)
	return ok


func test_reader_gives_integers_and_checks_the_cells() -> bool:
	var text := _anim_text(3, 2).to_utf8_buffer()
	var hd := PackReader.read_anim(text, 3 * CELL.x * 2, CELL.y * 2, false)
	var ok: bool = not hd.has("error") and hd["scale"] == 2 and typeof(hd["scale"]) == TYPE_INT
	ok = ok and hd["cells"].size() == 3 and typeof(hd["cells"][1]["x"]) == TYPE_INT and hd["cells"][1]["x"] == CELL.x
	ok = ok and hd["animations"][0]["frames"][1]["cell"] == 2
	var original := PackReader.read_anim(text, 3 * CELL.x, CELL.y, true)
	ok = ok and not original.has("error") and original["scale"] == 1
	var small := PackReader.read_anim(text, 3 * CELL.x * 2 - 1, CELL.y * 2, false)
	ok = ok and "outside" in String(small.get("error", ""))
	if not ok:
		printerr(hd, original, small)
	return ok


func test_reader_reads_the_png_size_from_the_header() -> bool:
	var png := _sheet(3, 2, Color.RED).save_png_to_buffer()
	var ok := PackReader.png_size(png.slice(0, 24)) == Vector2i(3 * CELL.x * 2, CELL.y * 2)
	return ok and PackReader.png_size("not a png at all, really".to_utf8_buffer()) == Vector2i.ZERO


func test_no_packs_folder_means_no_packs() -> bool:
	ArtPacks.packs_dir = NO_PACKS
	var packs := ArtPacks.new()
	packs.scan()
	return packs.packs.is_empty() and packs.problems.is_empty()


func test_scan_reads_folders_in_name_order_and_skips_broken_ones() -> bool:
	var dir := _fresh("scan")
	_write_manifest("b_soft", ["botamon"])
	_write_manifest("a_sharp", ["koromon"])
	_write_text(ArtPacks.packs_dir.path_join("c_broken/pack.json"), '{"format": 1,')
	DirAccess.make_dir_recursive_absolute(ArtPacks.packs_dir.path_join("d_empty"))
	_write_manifest(".hidden", ["botamon"])
	_write_text(ArtPacks.packs_dir.path_join("loose.png"), "a file, not a pack")
	var packs := ArtPacks.new()
	packs.scan()
	var folders := packs.packs.map(func(p: Dictionary) -> String: return p["folder"])
	var ok: bool = folders == ["a_sharp", "b_soft"] and packs.packs[0]["name"] == "Pack a_sharp"
	ok = ok and packs.problems.size() == 2 and packs.problems[0].begins_with("c_broken: pack.json:")
	ok = ok and packs.problems[1].begins_with("d_empty: ") and "pack.json" in packs.problems[1]
	if not ok:
		printerr(folders, packs.problems)
	return _done(dir, ok)


func test_pack_wins_over_the_cache() -> bool:
	var dir := _fresh("wins")
	var cache := _write_cache(dir, "m007_botamon")
	_write_manifest("a_pack", ["botamon"])
	_write_art("a_pack", "botamon", 3, 2, Color.RED)
	var packs := ArtPacks.new()
	packs.scan()
	var art := packs.choose("botamon", "m007_botamon", cache)
	var ok: bool = art.get("source") == "pack" and art["pack"] == "Pack a_pack" and art["anim"]["scale"] == 2
	ok = ok and Vector2i((art["textures"] as ArtPacks.Textures).sheet.get_size()) == Vector2i(3 * CELL.x * 2, CELL.y * 2)
	if not ok:
		printerr(art)
	return _done(dir, ok)


func test_first_pack_in_name_order_wins() -> bool:
	var dir := _fresh("first")
	_write_manifest("b_pack", ["botamon"])
	_write_art("b_pack", "botamon", 2, 3, Color.RED)
	_write_manifest("a_pack", ["botamon"])
	_write_art("a_pack", "botamon", 1, 5, Color.RED)
	var packs := ArtPacks.new()
	packs.scan()
	var art := packs.from_packs("botamon")
	return _done(dir, art.get("pack") == "Pack a_pack" and art["anim"]["scale"] == 5)


func test_broken_art_falls_to_the_next_pack_then_the_cache() -> bool:
	var dir := _fresh("broken")
	var cache := _write_cache(dir, "m007_botamon")
	_write_manifest("a_pack", ["botamon"])
	_write_art("a_pack", "botamon", 2, 2, Color.RED)
	# Too small for its cells: anim.json says scale 2, the image is at 1.
	_sheet(2, 1, Color.RED).save_png(ArtPacks.packs_dir.path_join("a_pack/species/botamon/albedo.png"))
	_write_manifest("b_pack", ["botamon"])
	_write_art("b_pack", "botamon", 2, 3, Color.RED)
	var packs := ArtPacks.new()
	packs.scan()
	var art := packs.choose("botamon", "m007_botamon", cache)
	var ok: bool = art.get("pack") == "Pack b_pack" and packs.problems.size() == 1
	ok = ok and packs.problems[0].begins_with("a_pack: botamon: anim.json: cells[") and "outside" in packs.problems[0]
	# Without b_pack, the cache's upscale.
	_remove_tree(ArtPacks.packs_dir.path_join("b_pack"))
	packs.scan()
	var cached := packs.choose("botamon", "m007_botamon", cache)
	ok = ok and cached.get("source") == "upscaled" and packs.problems.size() == 1
	if not ok:
		printerr(art, cached, packs.problems)
	return _done(dir, ok)


func test_cache_gives_the_upscale_then_the_original() -> bool:
	var dir := _fresh("cache")
	var cache := _write_cache(dir, "m007_botamon")
	var hd := ArtPacks.from_cache("m007_botamon", cache)
	var ok: bool = hd.get("source") == "upscaled" and hd["anim"]["scale"] == 4
	DirAccess.remove_absolute(cache.path_join("sprites/m007_botamon/sheet_hd.png"))
	var original := ArtPacks.from_cache("m007_botamon", cache)
	ok = ok and original.get("source") == "original" and original["anim"]["scale"] == 1
	ok = ok and (original["image"] as Image).get_size() == Vector2i(2 * CELL.x, CELL.y)
	DirAccess.remove_absolute(cache.path_join("sprites/m007_botamon/sheet.png"))
	ok = ok and ArtPacks.from_cache("m007_botamon", cache).has("error")
	ok = ok and ArtPacks.from_cache("", cache).has("error")
	if not ok:
		printerr(hd, original)
	return _done(dir, ok)


func test_a_species_without_a_rom_sprite_takes_its_art_from_a_pack() -> bool:
	var dir := _fresh("newmon")
	var cache := dir.path_join("cache")
	var packs := ArtPacks.new()
	packs.scan()
	var ok := packs.choose("newmon", "", cache).has("error")
	_write_manifest("a_pack", ["newmon"])
	_write_art("a_pack", "newmon", 2, 2, Color.RED)
	packs.scan()
	ok = ok and packs.choose("newmon", "", cache).get("source") == "pack"
	return _done(dir, ok)


func test_an_albedo_that_is_not_a_png_is_refused() -> bool:
	var dir := _fresh("notpng")
	_write_manifest("a_pack", ["botamon"])
	_write_art("a_pack", "botamon", 2, 2, Color.RED)
	_write_text(ArtPacks.packs_dir.path_join("a_pack/species/botamon/albedo.png"), "GIF89a, not a PNG at all")
	var packs := ArtPacks.new()
	packs.scan()
	var ok := packs.from_packs("botamon").is_empty() and packs.problems.size() == 1
	ok = ok and "not a PNG" in packs.problems[0]
	if not ok:
		printerr(packs.problems)
	return _done(dir, ok)


func test_a_huge_image_is_refused_before_decoding() -> bool:
	var dir := _fresh("huge")
	_write_manifest("a_pack", ["botamon"])
	_write_art("a_pack", "botamon", 2, 2, Color.RED)
	# A PNG header that claims 9000 x 12 pixels, and nothing after it: decoding would fail, the size check comes first.
	var head := PackedByteArray([0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 13, 0x49, 0x48, 0x44, 0x52,
			0, 0, 0x23, 0x28, 0, 0, 0, 12])
	var f := FileAccess.open(ArtPacks.packs_dir.path_join("a_pack/species/botamon/albedo.png"), FileAccess.WRITE)
	f.store_buffer(head)
	f.close()
	var packs := ArtPacks.new()
	packs.scan()
	var ok := packs.from_packs("botamon").is_empty() and packs.problems.size() == 1
	ok = ok and "8192" in packs.problems[0]
	if not ok:
		printerr(packs.problems)
	return _done(dir, ok)


func test_sprite_shows_pack_art_at_its_scale() -> bool:
	var dir := _fresh("sprite")
	_write_manifest("a_pack", ["botamon"])
	_write_art("a_pack", "botamon", 3, 2, Color.RED)
	var packs := ArtPacks.new()
	packs.scan()
	var sprite := DigimonSprite.new()
	sprite.show_art(packs.from_packs("botamon"))
	var ok := sprite.source == "pack" and is_equal_approx(sprite.pixel_size, 1.0 / 32.0 / 2.0)
	ok = ok and sprite.sprite_frames.get_frame_count(&"anim_0") == 2 and not sprite.silhouette
	sprite.free()
	return _done(dir, ok)


func _write_map(folder: String, id: String, file: String, image: Image) -> void:
	image.save_png(ArtPacks.packs_dir.path_join(folder).path_join("species").path_join(id).path_join(file))


func test_relief_and_glow_come_with_the_art() -> bool:
	var dir := _fresh("maps")
	_write_manifest("a", ["mon"])
	_write_art("a", "mon", 2, 4, Color.RED)
	var packs := ArtPacks.new()
	packs.scan()
	var plain := packs.from_packs("mon")
	var plain_textures: ArtPacks.Textures = plain["textures"]
	var ok: bool = plain_textures.relief == null and plain_textures.glow == null and packs.problems.is_empty()
	_write_map("a", "mon", "normal.png", _sheet(2, 4, Color(0.5, 0.5, 1.0)))
	_write_map("a", "mon", "emissive.png", _sheet(2, 4, Color.GREEN))
	var art := packs.from_packs("mon")
	var textures: ArtPacks.Textures = art["textures"]
	ok = ok and textures.relief != null and textures.glow != null and packs.problems.is_empty()
	ok = ok and packs.from_packs("mon")["textures"] == textures and ArtPacks.new().packs.is_empty()
	var others := ArtPacks.new()  # the hunt's
	others.scan()
	ok = ok and others.from_packs("mon")["textures"] == textures  # one set for all the sprites of the species
	var without := packs.from_packs("mon", false)  # a menu's picture does not need them
	ok = ok and without.has("image") and not without.has("textures")
	var sprite := DigimonSprite.new()
	sprite.show_art(art)
	var material := sprite.material_override as ShaderMaterial
	ok = ok and material != null and material.get_shader_parameter("relief") is Texture2D \
			and material.get_shader_parameter("glow") is Texture2D
	sprite.show_art(plain)
	ok = ok and sprite.material_override == null
	sprite.show_art(art)
	sprite.show_silhouette()
	ok = ok and sprite.material_override == null
	var weak: WeakRef = weakref(textures)
	sprite.show_art(art)
	art.clear()
	textures = null
	ok = ok and weak.get_ref() != null
	sprite.show_silhouette()
	ok = ok and weak.get_ref() == null  # nobody shows it: the memory goes
	sprite.free()
	return _done(dir, ok)


## The three pictures together take no more than one albedo.png may.
func test_maps_have_no_room_beside_a_large_sheet() -> bool:
	var dir := _fresh("large_maps")
	_write_manifest("a", ["mon"])
	_write_art("a", "mon", 2, 1, Color.RED)
	var large := Image.create_empty(8192, 4096, false, Image.FORMAT_L8)
	for file in ["albedo.png", "normal.png", "emissive.png"]:
		_write_map("a", "mon", file, large)
	var packs := ArtPacks.new()
	packs.scan()
	var textures: ArtPacks.Textures = packs.from_packs("mon")["textures"]
	var ok: bool = textures.sheet != null and textures.relief != null and textures.glow == null
	ok = ok and Array(packs.problems) == ["a: mon: emissive.png: too large beside the others"]
	if not ok:
		push_error("packs: %s" % [packs.problems])
	return _done(dir, ok)


## A picture saved as greys is the same as in colours.
func test_a_grey_map_is_read_in_colours() -> bool:
	var dir := _fresh("grey_maps")
	_write_manifest("a", ["mon"])
	_write_art("a", "mon", 2, 4, Color.RED)
	var grey := _sheet(2, 4, Color(0.5, 0.5, 0.5))
	grey.convert(Image.FORMAT_L8)
	_write_map("a", "mon", "emissive.png", grey)
	_write_map("a", "mon", "albedo.png", grey)
	var packs := ArtPacks.new()
	packs.scan()
	var textures: ArtPacks.Textures = packs.from_packs("mon")["textures"]
	var ok := textures.glow.get_image().get_format() == Image.FORMAT_RGBA8 and textures.sheet.get_image().get_format() == Image.FORMAT_RGBA8
	return _done(dir, ok)


## A map that is wrong is left out, and told; the art stays.
func test_a_wrong_map_does_not_take_the_art_away() -> bool:
	var dir := _fresh("wrong_maps")
	_write_manifest("a", ["mon"])
	_write_art("a", "mon", 2, 4, Color.RED)
	_write_map("a", "mon", "normal.png", _sheet(1, 4, Color(0.5, 0.5, 1.0)))
	_write_text(ArtPacks.packs_dir.path_join("a/species/mon/emissive.png"), "not a picture")
	var packs := ArtPacks.new()
	packs.scan()
	packs.from_packs("mon")
	var textures: ArtPacks.Textures = packs.from_packs("mon")["textures"]  # again: told once
	var ok: bool = textures.sheet != null and textures.relief == null and textures.glow == null
	ok = ok and Array(packs.problems) == ["a: mon: normal.png: not the size of albedo.png", "a: mon: emissive.png is not a PNG"]
	if not ok:
		push_error("packs: %s" % [packs.problems])
	return _done(dir, ok)


## For who makes a pack: all that is wrong with it at once, as the game would read it, and what it would never read.
func test_check_tells_all_that_is_wrong() -> bool:
	var dir := _fresh("check")
	_write_manifest("a", ["mon", "gone"])
	_write_art("a", "mon", 2, 4, Color.RED)
	var good := ArtPacks.packs_dir.path_join("a")
	var ok := Array(ArtPacks.check(good)["errors"]) == ["species/gone: anim.json: missing"]
	_write_manifest("a", ["mon"])
	var title: GDScript = load("res://scripts/title.gd")
	ok = ok and title._check_pack(good) == 0 and title._check_pack(dir) == 1  # the exit code of --check-pack
	var said := ArtPacks.check(good, PackedStringArray(["mon"]))
	ok = ok and said["errors"].is_empty() and said["notes"].is_empty()
	_write_art("a", "extra", 1, 1, Color.RED)
	_write_map("a", "mon", "Normal.png", _sheet(2, 4, Color.RED))
	_write_map("a", "mon", "emissive.png", _sheet(1, 1, Color.RED))
	_write_text(good.path_join("music/SEQ_X.ogg"), "not a song")
	said = ArtPacks.check(good, PackedStringArray(["koromon"]))
	ok = ok and Array(said["errors"]) == ["species/mon: emissive.png: not the size of albedo.png"]
	ok = ok and Array(said["notes"]) == ["music/SEQ_X.ogg: not read (pack.json does not list it)",
		"species/extra: not read (pack.json does not list it)", "species/mon/Normal.png: not read",
		"species/mon: the game has no species with this ID"]
	if not ok:
		push_error("packs: %s" % [said])
	_write_text(good.path_join("pack.json"), '{"format": 1, "name": "A", "version": "1", "author": "T", "license": "X", "fusions": [{"a": "koromon", "b": "botamon", "to": "numemon"}, {"a": "koromon", "b": "pagumon", "to": "numemon"}]}')
	var core := preload("res://tests/hunt_layers.gd").core_as("user://test_save_pack_check", "koromon", 2)
	said = ArtPacks.check(good, PackedStringArray(), core)
	core.free()
	ok = ok and Array(said["errors"]) == ["pack.json: fusions: koromon + botamon: the stages do not follow"]
	_write_text(good.path_join("pack.json"), '{"format": 1, "name": "A", "version": "1", "author": "T", "license": "X", "music": ["SEQ_X"]}')
	said = ArtPacks.check(good)
	ok = ok and Array(said["errors"]) == ["music/SEQ_X.ogg: not an Ogg Vorbis file"]
	_write_text(good.path_join("pack.json"), "{")
	ok = ok and ArtPacks.check(good)["errors"].size() == 1 and String(ArtPacks.check(good)["errors"][0]).begins_with("pack.json: ")
	ok = ok and Array(ArtPacks.check(dir.path_join("nowhere"))["errors"]) == ["pack.json: missing"]
	return _done(dir, ok)


func _director() -> FarmDirector:
	var director := FarmDirector.new()
	director.digimon = DigimonSprite.new()
	director.add_child(director.digimon)
	director.status_label = Label.new()
	director.add_child(director.status_label)
	return director


func test_farm_draws_a_species_only_a_pack_has() -> bool:
	var dir := _fresh("farm")
	_write_manifest("a_pack", ["newmon"])
	_write_art("a_pack", "newmon", 2, 2, Color.RED)
	var director := _director()
	director.apply_snapshot({"minute_of_day": 600, "minutes": 600,
			"digimon": [{"species": "newmon", "name": "NEWMON", "sprite_base": "", "stage": 3, "unknown": false}]})
	var ok := director.digimon.source == "pack" and director.current_species == "pack:a_pack:newmon"
	ok = ok and director.digimon.visible
	if not ok:
		printerr(director.current_species, " ", director.digimon.source)
	director.free()
	return _done(dir, ok)


## The farm gives the core the recipes of the packs that are on, and tells once of the one that is no good.
func test_farm_takes_the_packs_recipes() -> bool:
	var dir := _fresh("recipes")
	for pack: Array in [["a", '{"a": "koromon", "b": "tokomon", "to": "numemon"}, {"a": "koromon", "b": "nomon", "to": "numemon"}'],
			["b", '{"a": "koromon", "b": "pagumon", "to": "numemon"}']]:
		_write_text(ArtPacks.packs_dir.path_join(pack[0]).path_join("pack.json"),
				'{"format": 1, "name": "P", "version": "1", "author": "T", "license": "X", "fusions": [%s]}' % pack[1])
	ArtPacks.set_on("b", false)
	var core := preload("res://tests/hunt_layers.gd").core_as("user://test_save_pack_recipes", "koromon", 2)
	var director := _director()
	director.connect_core(core)
	var told := director.status_label.text
	director.connect_core(core)
	var pairs := core.fusions().map(func(f: Dictionary) -> String: return "%s+%s" % [f["a"], f["b"]])
	var problems := Array(director.art_packs().problems)
	var ok := pairs.has("koromon+tokomon") and not pairs.has("koromon+pagumon")
	ok = ok and problems == ["a: fusions: koromon + nomon: the game has no species nomon"] and "nomon" in told
	if not ok:
		push_error("packs: %s %s %s" % [pairs, problems, told])
	director.free()
	core.free()
	return _done(dir, ok)


func test_farm_tells_about_a_broken_pack() -> bool:
	var dir := _fresh("tells")
	_write_text(ArtPacks.packs_dir.path_join("c_broken/pack.json"), '{"format": 1,')
	var director := _director()
	director.apply_snapshot({"minute_of_day": 600, "minutes": 600,
			"digimon": [{"species": "ghostmon", "name": "", "sprite_base": "", "stage": 3, "unknown": true}]})
	var ok := "c_broken" in director.status_label.text and director.digimon.silhouette
	ok = ok and director.current_species == "silhouette:ghostmon"
	if not ok:
		printerr(director.status_label.text)
	director.free()
	return _done(dir, ok)
