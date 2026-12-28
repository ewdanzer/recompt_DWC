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


## Art of three one-cell animations, as ArtPacks gives it; `battle` is anim.json's pose map (none when empty).
func _art(battle: Dictionary) -> Dictionary:
	var image := Image.create_empty(4, 4, false, Image.FORMAT_RGBA8)
	image.fill(Color.RED)
	var cell := {"x": 0, "y": 0, "w": 2, "h": 2, "origin_x": 1, "origin_y": 2}
	var one := {"frames": [{"cell": 0, "duration": 4}]}
	var anim := {"scale": 1, "cells": [cell], "animations": [one, one, one]}
	if not battle.is_empty():
		anim["battle"] = battle
	return {"image": image, "anim": anim, "source": "original"}


## The battle plays a pose by its name through anim.json's "battle"; art without it plays the farm's walk (anim_0).
func test_battle_poses() -> bool:
	var sprite := DigimonSprite.new()
	sprite.show_art(_art({"idle": 0, "walk": 1, "attack": 2, "special": 1, "hurt": 2, "down": 0, "win": 1}))
	sprite.play_pose("attack")
	var ok := sprite.animation == &"anim_2" and sprite.is_playing()
	sprite.play_pose("special")
	ok = ok and sprite.animation == &"anim_1"
	sprite.show_art(_art({}))
	sprite.play_pose("attack")
	ok = ok and sprite.animation == &"anim_0" and sprite.poses.is_empty()
	sprite.show_silhouette()
	sprite.play_pose("hurt")
	ok = ok and sprite.animation == &"anim_0"
	sprite.free()
	return ok


## The anchor stands on the ground whatever the largest cell is, and "tall" is how high the standing cells go.
func test_the_feet_on_the_ground() -> bool:
	var sprite := DigimonSprite.new()
	var art := _art({"idle": 0, "walk": 1, "special": 2})
	var image := Image.create_empty(16, 64, false, Image.FORMAT_RGBA8)
	image.fill(Color.RED)
	art["image"] = image
	art["anim"]["cells"] = [{"x": 0, "y": 0, "w": 16, "h": 24, "origin_x": 8, "origin_y": 21},
			{"x": 0, "y": 0, "w": 16, "h": 64, "origin_x": 8, "origin_y": 40}]  # an effect, far above and below
	art["anim"]["animations"] = [{"frames": [{"cell": 0, "duration": 4}]}, {"frames": [{"cell": 0, "duration": 4}]},
			{"frames": [{"cell": 1, "duration": 4}]}]
	sprite.show_art(art)
	var ok := true
	for name: StringName in [&"anim_0", &"anim_2"]:
		var texture: AtlasTexture = sprite.sprite_frames.get_frame_texture(name, 0)
		var origin := 21.0 if name == &"anim_0" else 40.0
		var up := texture.get_height() - texture.margin.position.y - origin + sprite.offset.y  # the anchor's height
		ok = ok and is_equal_approx(up, DigimonSprite.SOLE)
	ok = ok and is_equal_approx(sprite.tall, (21.0 + DigimonSprite.SOLE) / 32.0)
	sprite.show_silhouette()
	ok = ok and sprite.offset.y == 0.0 and is_equal_approx(sprite.tall, 22.0 / 32.0)
	sprite.free()
	return ok
