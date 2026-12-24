extends RefCounted
## DigimonSprite: a Digimon's sprite from the ROM cache (remake-extract), as a Y-axis billboard with sharp pixels.


func test_load_botamon() -> Variant:
	if not RomCache.can_extract():
		return "skip: " + RomCache.last_error
	if not RomCache.ensure(PackedStringArray(["m007_botamon"])):
		printerr(RomCache.last_error)
		return false
	var anim_path := RomCache.sprite_dir("m007_botamon").path_join("anim.json")
	var anim: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(anim_path))
	var sprite := DigimonSprite.new()
	var ok := sprite.load_species("m007_botamon")
	for file in RomCache.LAYER_FILES:  # the whole base layer, of this extractor format
		ok = ok and RomCache.layer_is_current(RomCache.cache_dir.path_join("data").path_join(file))
	var frames := sprite.sprite_frames
	ok = ok and frames != null and frames.get_animation_names().size() == anim["animations"].size()
	if ok:
		for i in anim["animations"].size():
			ok = ok and frames.get_frame_count("anim_%d" % i) == anim["animations"][i]["frames"].size()
	ok = ok and sprite.texture_filter == BaseMaterial3D.TEXTURE_FILTER_NEAREST
	ok = ok and sprite.billboard == BaseMaterial3D.BILLBOARD_FIXED_Y
	ok = ok and sprite.alpha_cut == SpriteBase3D.ALPHA_CUT_DISCARD and sprite.shaded
	ok = ok and is_equal_approx(sprite.pixel_size, 1.0 / 32.0 / 4.0)
	sprite.free()
	return ok


func test_unknown_species_fails_cleanly() -> bool:
	var sprite := DigimonSprite.new()
	var ok := not sprite.load_species("m999_nothing")
	sprite.free()
	return ok
