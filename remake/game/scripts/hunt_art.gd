class_name HuntArt
extends RefCounted
## How the hunt's items look on its field, from the cache's field/<set>/ (remake-extract; docs/rom-facts.md, "Loja"):
## each a DigimonSprite of only the animations asked for, so that its feet are on the ground whatever the size of the
## set's others. Without the cache there is none, and the caller draws its simple shape. The wires have none.

const SETS := {
	"shot_a": "bullet_nomal", "shot_b": "bullet_nomal", "rapid_shot_a": "bullet_nomal", "rapid_shot_b": "bullet_nomal",
	"shot_burst_a": "bullet_nomal", "shot_burst_b": "bullet_nomal", "sleep_shot_a": "bullet_sleep",
	"sleep_shot_b": "bullet_sleep", "stun_shot_a": "bullet_stun", "stun_shot_b": "bullet_stun",
	"stunshot_a": "bullet_stun", "stunshot_b": "bullet_stun",
	"normal_meat": "niku_nomal", "large_meat": "niku_big", "poison_meat": "niku_poison", "paralysis_meat": "niku_stun",
	"decoy": "decoy", "decoy_ev": "decoy2", "yellow_light": "digilight", "blue_light": "digilight2",
	"normal_bomb": "bom_nomal", "sleep_bomb": "bom_sleep", "stun_bomb": "bom_stun", "flash_bomb": "bom_flash",
	"normal_mine": "smallmine", "huge_mine": "hugemine", "digicatch": "digicach", "digiprison": "digiprison"}
## A set's animations while it lies there; [0] for the others. The meat: whole, then its bites; a bomb: lit, and white.
const STAND := {"niku_nomal": [0, 1, 2, 3], "niku_big": [0, 1, 2, 3], "niku_poison": [0, 1, 2, 3], "niku_stun": [0, 1, 2, 3],
	"bom_nomal": [0, 1], "bom_sleep": [0, 1], "bom_stun": [0, 1], "bom_flash": [0, 1], "digicach": [3]}
## What plays once, by the kind of set (its name's beginning).
const BURSTS := {"bom": {"boom": 3}, "smallmine": {"boom": 3}, "hugemine": {"boom": 3}, "bullet": {"hit": 0, "smoke": 2},
	"digicach": {"shut": 1, "bars": 2}, "digiprison": {"shut": 1, "bars": 2}}

static var _art := {}  ## set -> ArtPacks.from_folder's, its "textures" shared by the sprites


static func forget() -> void:
	_art.clear()


## The art of item `id`; {} when there is none. Read once.
static func of(id: String) -> Dictionary:
	if not SETS.has(id):
		return {}
	var of_set: String = SETS[id]
	if not _art.has(of_set):
		var dir := RomCache.cache_dir.path_join("field").path_join(of_set)
		var art := ArtPacks.from_folder(dir) if FileAccess.file_exists(dir.path_join("anim.json")) else {"error": "none"}
		if not art.has("error"):
			var textures := ArtPacks.Textures.new()
			textures.sheet = ImageTexture.create_from_image(art["image"])
			art = {"anim": art["anim"], "textures": textures, "source": art["source"]}
		_art[of_set] = {} if art.has("error") else art
	return _art[of_set]


## Item `id` as it lies on the field, playing its first animation; null when there is none.
static func stand(id: String) -> DigimonSprite:
	return _sprite(id, STAND.get(SETS.get(id, ""), [0]))


## Plays `part` of BURSTS once at `at`, `scale` times its size, and is gone; false when there is none.
static func burst(parent: Node, id: String, part: String, at: Vector3, scale := 1.0) -> bool:
	for kind: String in BURSTS:
		if not String(SETS.get(id, "")).begins_with(kind) or not (BURSTS[kind] as Dictionary).has(part):
			continue
		var sprite := _sprite(id, [BURSTS[kind][part]])
		if sprite == null:
			return false
		sprite.name = "Burst"
		sprite.shaded = false
		sprite.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		sprite.sprite_frames.set_animation_loop(&"anim_0", false)
		sprite.animation_finished.connect(sprite.queue_free)
		sprite.position = at
		sprite.scale = Vector3.ONE * scale
		parent.add_child(sprite, true)
		return true
	return false


static func _sprite(id: String, animations: Array) -> DigimonSprite:
	var art := of(id)
	if art.is_empty():
		return null
	var anim: Dictionary = art["anim"]
	var cells := []
	var at := {}  # the set's cell -> its place in `cells`
	var played := []
	for k: int in animations:
		if k >= (anim["animations"] as Array).size():
			return null
		var frames := []
		for f: Dictionary in anim["animations"][k]["frames"]:
			var cell := int(f["cell"])
			if not at.has(cell):
				at[cell] = cells.size()
				cells.append(anim["cells"][cell])
			frames.append({"cell": at[cell], "duration": f["duration"]})
		played.append({"frames": frames})
	var sprite := DigimonSprite.new()
	sprite.show_art({"anim": {"scale": anim["scale"], "cells": cells, "animations": played}, "textures": art["textures"],
		"source": art["source"]})
	sprite.offset.y = 0.0  # these cells' anchor is their middle: the lowest edge lies on the ground
	sprite.play(&"anim_0")
	return sprite
