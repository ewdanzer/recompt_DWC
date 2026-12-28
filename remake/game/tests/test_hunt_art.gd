## The items on the hunt's field (docs/desenho-remake-icones.md, "No campo da caça"): drawn from the cache's field/, and
## in simple shapes when it is not there. The drawings here are invented.
extends RefCounted

const Hunt := preload("res://tests/test_hunt_scene.gd")
const Files := preload("res://tests/test_save_files.gd")
const CACHE := "user://test_save_field_cache"


static func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("hunt art: %s" % [what])
	return ok


## `run` with a cache that has every set of HuntArt: 8 animations of one cell each, animation k's 8 texels wide and
## 8 + k high, with its anchor in the middle.
static func _with(run: Callable) -> bool:
	var before := RomCache.cache_dir
	Files._remove_tree(CACHE)
	RomCache.cache_dir = CACHE
	HuntArt.forget()
	var cells := []
	var animations := []
	for k in 8:
		cells.append({"x": 9 * k, "y": 0, "w": 8, "h": 8 + k, "origin_x": 4, "origin_y": 4})
		animations.append({"frames": [{"cell": k, "duration": 3}]})
	for id: String in HuntArt.SETS:
		var dir := CACHE.path_join("field").path_join(HuntArt.SETS[id])
		DirAccess.make_dir_recursive_absolute(dir)
		var image := Image.create(72 * 4, 16 * 4, false, Image.FORMAT_RGBA8)
		image.fill(Color.WHITE)
		image.save_png(dir.path_join("sheet_hd.png"))
		Files._write(dir.path_join("anim.json"), JSON.stringify({"scale_hd": 4, "cells": cells, "animations": animations}))
	var ok: bool = await run.call()
	RomCache.cache_dir = before
	HuntArt.forget()
	Files._remove_tree(CACHE)
	return ok


static func _high(sprite: DigimonSprite) -> int:
	return int(sprite.sprite_frames.get_frame_texture(sprite.animation, 0).get_height()) / 4


func test_only_the_asked_animations() -> bool:
	return await _with(func() -> bool:
		var mine := HuntArt.stand("normal_mine")
		var ok := _check(mine != null and mine.sprite_frames.get_animation_names().size() == 1 and _high(mine) == 8 and mine.is_playing(),
			"it stands on the ground whatever its explosion's size")
		var meat := HuntArt.stand("normal_meat")
		ok = _check(meat.sprite_frames.get_animation_names().size() == 4 and _high(meat) == 11, "the meat's bites") and ok
		ok = _check(HuntArt.stand("normal_wire_a") == null, "a wire has none") and ok
		ok = _check(mine.offset.y == 0.0 and meat.offset.y == 0.0, "its lowest edge, and not its anchor, is on the ground") and ok
		mine.free()
		meat.free()
		return ok)


func test_without_a_cache() -> bool:
	var before := RomCache.cache_dir
	RomCache.cache_dir = "user://test_save_no_cache"
	HuntArt.forget()
	var ground := HuntGround.new()
	var item := ground.add("normal_mine", {"ground": "mine", "index": 0, "length": 0.0, "reach": 0.0, "hold": 2.0, "status": "",
		"seconds": 0}, Vector2.ZERO, Vector2(1, 0), Vector2(1, 0))
	var ok := _check(HuntArt.stand("normal_mine") == null and not HuntArt.burst(ground, "normal_mine", "boom", Vector3.ZERO)
		and (item["node"] as Node).find_children("*", "MeshInstance3D", true, false).size() == 2, "simple shapes")
	ground.free()
	RomCache.cache_dir = before
	HuntArt.forget()
	return ok


func test_on_the_ground() -> bool:
	return await _with(func() -> bool:
		var ground := HuntGround.new()
		var info := {"index": 0, "length": 0.0, "reach": 6.0, "hold": 4.0, "status": "", "seconds": 60}
		var lamp := ground.add("blue_light", info.merged({"ground": "light"}), Vector2.ZERO, Vector2(1, 0), Vector2(1, 0))
		var ok := _check((lamp["node"] as Node).get_node_or_null("Art") is DigimonSprite
			and (lamp["node"] as Node).find_children("*", "OmniLight3D", true, false).size() == 1
			and (lamp["node"] as Node).find_children("*", "MeshInstance3D", true, false).is_empty(), "a light still lights")
		var meat := ground.add("normal_meat", info.merged({"ground": "meat"}), Vector2(3, 0), Vector2(1, 0), Vector2(1, 0))
		var art: DigimonSprite = (meat["node"] as Node).get_node("Art")
		ground.tick(1.0)
		ok = _check(art.animation == &"anim_0", "whole") and ok
		meat["eaten"] = true
		meat["left"] = 4.0
		var seen := []
		for i in 39:
			ground.tick(0.1)
			if seen.is_empty() or seen[-1] != String(art.animation):
				seen.append(String(art.animation))
		ok = _check(seen == ["anim_1", "anim_2", "anim_3"], seen) and ok
		ground.free()
		return ok)


func test_the_bomb_goes_off() -> bool:
	return await _with(func() -> bool:
		var hunt := Hunt.new()
		var parts: Array = await hunt._armed("bomb_art", {"normal_bomb": 3}, ["normal_bomb"])
		var scene: HuntScene = parts[2]
		hunt._tap(scene, "use")
		hunt._run(scene, {}, 10)
		var art := scene._bomb.get_node_or_null("Art") as DigimonSprite
		var ok := _check(art != null and scene._bomb.mesh == null and scene._bomb.visible, "the bomb's drawing")
		hunt._run(scene, {}, 60)
		var bursts := scene.find_children("Burst*", "", true, false)
		ok = _check(not scene._bomb.visible and bursts.size() == 1 and not scene._blast.visible, ["it goes off", bursts]) and ok
		if bursts.size() == 1:
			var burst: DigimonSprite = bursts[0]
			ok = _check(not burst.sprite_frames.get_animation_loop(burst.animation) and is_equal_approx(burst.scale.x, HuntScene.BLAST_M * HuntScene.BOOM), "once, by its reach") and ok
			scene._show_field(false)
			ok = _check(not burst.is_visible_in_tree(), "not over a fight") and ok
			burst.animation_finished.emit()
			ok = _check(burst.is_queued_for_deletion(), "and it is gone") and ok
		hunt._done(parts)
		return ok)
