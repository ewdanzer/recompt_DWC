class_name DigimonSprite
extends AnimatedSprite3D
## A Digimon on the farm: its cells (from an art pack or the ROM cache, as ArtPacks chooses) as the frames of a Y-axis
## billboard with sharp pixels. One texel of the original sprite is 1/32 m. The cells' anchor, where the
## original's stands on the ground, is just above the node's origin: some fly over it, and some effects go under.

const TEXELS_PER_METER := 32.0
const SOLE := 3.0  ## texels: how far under the anchor the feet are drawn (2 or 3 in most of the original's)
const RELIEF := preload("res://shaders/digimon_relief.gdshader")

var sprite_base := ""  ## the ROM cache's sprite set shown by load_species; "" otherwise
## Where the frames came from: "pack", "upscaled" (the local upscale), "original", "silhouette", or "" before any.
var source := ""
## True while the dark ellipse stands in for the cells (show_silhouette).
var silhouette := false
## The battle's poses ("idle", "walk", "attack", "special", "hurt", "down", "win") -> animation name, from anim.json's
## "battle" (docs/rom-facts.md, "Sprites dos Digimon", "Na luta"); empty when the art has none.
var poses := {}
## For _mirror, in the image's pixels: "left" and "right" of the anchor, and "cells": [atlas, the room on its left, on its right].
var _sides := {}
var tall := 1.0  ## metres from the ground to the top of its standing cells
var _textures: ArtPacks.Textures  ## kept, so that the others of the species share it


func _init() -> void:
	billboard = BaseMaterial3D.BILLBOARD_FIXED_Y
	texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
	alpha_cut = SpriteBase3D.ALPHA_CUT_DISCARD
	shaded = true
	centered = false


## Builds the frames from the ROM cache's sheet(_hd).png and anim.json; false when the cache does not have this
## sprite set or its files do not pass the checks (ArtPacks.load_sheet).
func load_species(base: String, hd: bool = true) -> bool:
	var dir := RomCache.sprite_dir(base)
	var art := ArtPacks.load_sheet(dir.path_join("sheet_hd.png" if hd else "sheet.png"), dir.path_join("anim.json"),
			not hd)
	if art.has("error"):
		return false
	art["source"] = "upscaled" if hd else "original"
	show_art(art)
	sprite_base = base
	return true


## Shows art that ArtPacks chose and checked ({"image" or "textures", "anim", "source"}): one animation per entry of anim.json,
## named anim_0, anim_1...; one texel of the original stays 1/32 m whatever the image's scale.
func show_art(art: Dictionary) -> void:
	var anim: Dictionary = art["anim"]
	var textures: ArtPacks.Textures = art.get("textures")
	if textures == null:
		textures = ArtPacks.Textures.new()
		textures.sheet = ImageTexture.create_from_image(art["image"])
	var sheet := textures.sheet
	var scale := int(anim["scale"])
	var cells: Array = anim["cells"]

	# Every frame gets the same size, with the anchor at the same place: pad each cell to the union of all of them.
	var left := 0
	var right := 0
	var top := 0
	var bottom := 0
	for c in cells:
		left = maxi(left, int(c["origin_x"]))
		right = maxi(right, int(c["w"]) - int(c["origin_x"]))
		top = maxi(top, int(c["origin_y"]))
		bottom = maxi(bottom, int(c["h"]) - int(c["origin_y"]))
	var regions: Array[AtlasTexture] = []
	for c in cells:
		var atlas := AtlasTexture.new()
		atlas.atlas = sheet
		atlas.region = Rect2(int(c["x"]) * scale, int(c["y"]) * scale, int(c["w"]) * scale, int(c["h"]) * scale)
		atlas.margin = Rect2((left - int(c["origin_x"])) * scale, (top - int(c["origin_y"])) * scale,
				(left + right - int(c["w"])) * scale, (top + bottom - int(c["h"])) * scale)
		regions.append(atlas)

	var frames := SpriteFrames.new()
	var animations: Array = anim["animations"]
	for i in animations.size():
		var name := "anim_%d" % i
		frames.add_animation(name)
		frames.set_animation_speed(name, 60.0)
		frames.set_animation_loop(name, true)
		for f in animations[i]["frames"]:
			frames.add_frame(name, regions[int(f["cell"])], maxf(1.0, float(f["duration"])))
	if frames.has_animation(&"default") and animations.size() > 0:
		frames.remove_animation(&"default")

	sprite_frames = frames
	material_override = null
	_textures = textures
	if textures.relief != null or textures.glow != null:
		var material := ShaderMaterial.new()
		material.shader = RELIEF
		material.set_shader_parameter("sheet", sheet)
		if textures.relief != null:
			material.set_shader_parameter("relief", textures.relief)
		if textures.glow != null:
			material.set_shader_parameter("glow", textures.glow)
		material_override = material
	pixel_size = 1.0 / TEXELS_PER_METER / scale
	offset = Vector2(-left * scale, (SOLE - bottom) * scale)
	_sides = {"left": left * scale, "right": right * scale, "cells": []}
	for atlas in regions:
		_sides["cells"].append([atlas, atlas.margin.position.x, atlas.margin.size.x - atlas.margin.position.x])
	_mirror()
	sprite_base = ""
	source = String(art.get("source", ""))
	silhouette = false
	poses.clear()
	var battle: Dictionary = anim.get("battle", {})
	var high := 0
	if not animations.is_empty():
		for f in animations[mini(int(battle.get("idle", 0)), animations.size() - 1)]["frames"]:
			high = maxi(high, int(cells[int(f["cell"])]["origin_y"]))
	tall = (high + SOLE) / TEXELS_PER_METER
	for pose in battle:
		poses[pose] = StringName("anim_%d" % int(battle[pose]))


## Turns it to where `dx` goes: to the right above 0, to the left below; it stays as it is for (almost) nothing. The
## original's sheets, and so the packs', face left.
func look(dx: float) -> void:
	if absf(dx) > 0.001 and flip_h != (dx > 0.0):
		flip_h = dx > 0.0
		_mirror()


## Swaps the room on each cell's sides, and the anchor's place with it: flip_h turns only what is inside the cell.
func _mirror() -> void:
	if _sides.is_empty():
		return
	for cell: Array in _sides["cells"]:
		var atlas: AtlasTexture = cell[0]
		atlas.margin = Rect2(Vector2(cell[2 if flip_h else 1], atlas.margin.position.y), atlas.margin.size)
	offset.x = -_sides["right" if flip_h else "left"]


## Plays the battle's `pose` (a BattleCore snapshot's "anim"); without "battle" in the art, the farm's walk
## (anim_0). An animation already playing goes on.
func play_pose(pose: String) -> void:
	var name: StringName = poses.get(pose, &"anim_0")
	if sprite_frames == null or not sprite_frames.has_animation(name):
		name = &"anim_0"
	if animation != name or not is_playing():
		play(name)


## A dark ellipse in place of the cells, for a species the game does not know or whose sprites are missing. Drawn
## here with Image (no art file); one animation, "anim_0", of one frame, standing on the node's origin like the cells.
func show_silhouette() -> void:
	var image := silhouette_image()
	var frames := SpriteFrames.new()
	frames.add_animation(&"anim_0")
	frames.add_frame(&"anim_0", ImageTexture.create_from_image(image))
	if frames.has_animation(&"default"):
		frames.remove_animation(&"default")
	sprite_frames = frames
	material_override = null
	_textures = null
	pixel_size = 1.0 / TEXELS_PER_METER
	offset = Vector2(-image.get_width() / 2.0, 0)
	tall = image.get_height() / TEXELS_PER_METER
	_sides = {}
	sprite_base = ""
	source = "silhouette"
	silhouette = true
	poses.clear()


## The silhouette's ellipse, 28 x 22 texels in `color` (the guide draws it lighter, on its dark cards).
static func silhouette_image(color := Color(0.07, 0.08, 0.12, 1.0)) -> Image:
	const W := 28
	const H := 22
	var image := Image.create_empty(W, H, false, Image.FORMAT_RGBA8)
	var half := Vector2(W, H) / 2.0
	for y in H:
		for x in W:
			var p := (Vector2(x, y) + Vector2(0.5, 0.5) - half) / half
			image.set_pixel(x, y, color if p.length_squared() <= 1.0 else Color(0, 0, 0, 0))
	return image
