class_name TamerSprite
extends Sprite3D
## The tamer on the hunt's field: the remake's own drawing (remake/tools/make_tamer.py), standing on the node's origin
## like the Digimon. Rows of the sheet: seen from the front, from its right side and from the back; columns: standing
## and the two steps.

const STEP_M := 0.45  ## metres to a step's half (invented)
const STEPS := [1, 0, 2, 0]
const FRONT := 0
const SIDE := 1
const BACK := 2

var _walked := 0.0


func _init() -> void:
	texture = preload("res://art/tamer/tamer.png")
	hframes = 3
	vframes = 3
	billboard = BaseMaterial3D.BILLBOARD_FIXED_Y
	texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
	alpha_cut = SpriteBase3D.ALPHA_CUT_DISCARD
	shaded = true
	pixel_size = 1.0 / DigimonSprite.TEXELS_PER_METER / 4.0
	offset = Vector2(0, 104)  # its feet, 8 pixels over the frame's bottom, on the origin


## Turns to `way` (x to the right, y towards the camera); slantwise it is seen from the side.
func look(way: Vector2) -> void:
	if way.is_zero_approx():
		return
	var row := SIDE if absf(way.x) >= absf(way.y) * 0.9 else FRONT if way.y > 0.0 else BACK
	frame_coords.y = row
	flip_h = row == SIDE and way.x < 0.0


func walk(metres: float) -> void:
	frame_coords.x = STEPS[int(_walked / STEP_M) % STEPS.size()]
	_walked += metres


func stand() -> void:
	_walked = 0.0
	frame_coords.x = 0
