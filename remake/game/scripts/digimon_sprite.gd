class_name DigimonSprite
extends AnimatedSprite3D
## A Digimon on the farm: its cells from the ROM cache as the frames of a Y-axis billboard with sharp pixels.
## One texel of the original sprite is 1/32 m. The bottom of the cells (all of them aligned on their anchor) stands
## on the node's origin.

const TEXELS_PER_METER := 32.0

var sprite_base := ""


func _init() -> void:
	billboard = BaseMaterial3D.BILLBOARD_FIXED_Y
	texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
	alpha_cut = SpriteBase3D.ALPHA_CUT_DISCARD
	shaded = true
	centered = false


## Builds the frames from sheet(_hd).png and anim.json; false when the cache does not have this sprite set.
func load_species(base: String, hd: bool = true) -> bool:
	var dir := RomCache.sprite_dir(base)
	var anim_path := dir.path_join("anim.json")
	var sheet_path := dir.path_join("sheet_hd.png" if hd else "sheet.png")
	if not FileAccess.file_exists(anim_path) or not FileAccess.file_exists(sheet_path):
		return false
	var anim: Variant = JSON.parse_string(FileAccess.get_file_as_string(anim_path))
	if typeof(anim) != TYPE_DICTIONARY or anim.get("cells", []).is_empty():
		return false
	var image := Image.load_from_file(sheet_path)
	if image == null or image.is_empty():
		return false
	var sheet := ImageTexture.create_from_image(image)
	var scale := int(anim["scale_hd"]) if hd else 1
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
	var textures: Array[AtlasTexture] = []
	for c in cells:
		var atlas := AtlasTexture.new()
		atlas.atlas = sheet
		atlas.region = Rect2(int(c["x"]) * scale, int(c["y"]) * scale, int(c["w"]) * scale, int(c["h"]) * scale)
		atlas.margin = Rect2((left - int(c["origin_x"])) * scale, (top - int(c["origin_y"])) * scale,
				(left + right - int(c["w"])) * scale, (top + bottom - int(c["h"])) * scale)
		textures.append(atlas)

	var frames := SpriteFrames.new()
	var animations: Array = anim["animations"]
	for i in animations.size():
		var name := "anim_%d" % i
		frames.add_animation(name)
		frames.set_animation_speed(name, 60.0)
		frames.set_animation_loop(name, true)
		for f in animations[i]["frames"]:
			frames.add_frame(name, textures[int(f["cell"])], maxf(1.0, float(f["duration"])))
	if frames.has_animation(&"default") and animations.size() > 0:
		frames.remove_animation(&"default")

	sprite_frames = frames
	pixel_size = 1.0 / TEXELS_PER_METER / scale
	offset = Vector2(-left * scale, 0)
	sprite_base = base
	return true
