class_name FarmWoods
extends Node3D
## The trees, bushes and rocks round the farm (docs/desenho-remake-fazenda.md, "O entorno"), the hunt's own pieces
## (FieldBuilder): behind the fence and beside it, never before the camera. They only are to be seen.

const PIECES := 44
const SEED := 5
const FRONT := 1.0  ## none nearer the camera than this z
const BESIDE := 14.5  ## metres from the middle, where the ones beside begin
const BEHIND := -10.5
const FAR := Vector2(25.0, -18.5)
const APART := 1.7
const TREE := Color(0.25, 0.5, 0.22)
const BUSH := Color(0.32, 0.58, 0.26)
const ROCK := Color(0.6, 0.58, 0.52)

var _greens := {}  ## kind -> its leaves' material, one for all of the kind


func _init() -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = SEED
	var taken: Array[Vector2] = []
	while taken.size() < PIECES:
		var at := Vector2(rng.randf_range(-FAR.x, FAR.x), rng.randf_range(FAR.y, FRONT))
		if (at.y > BEHIND and absf(at.x) < BESIDE) or taken.any(func(t: Vector2) -> bool: return t.distance_to(at) < APART):
			continue
		taken.append(at)
		var pick := rng.randf()
		var kind := "tree" if pick < 0.6 else "bush" if pick < 0.9 else "rock"
		var piece := FieldBuilder._piece(kind, {"tree": TREE, "bush": BUSH, "rock": ROCK}[kind], rng.randf_range(0.9, 1.4))
		piece.position = Vector3(at.x, 0, at.y)
		piece.rotation.y = rng.randf_range(0.0, TAU)
		add_child(piece)
		if kind != "rock":
			var crown: MeshInstance3D = piece.get_child(-1)
			if not _greens.has(kind):
				_greens[kind] = crown.material_override
			crown.material_override = _greens[kind]


## The leaves in the season and under the snow of `weather`.
func dress(weather: Dictionary) -> void:
	for kind: String in _greens:
		var color := Weather.green(TREE if kind == "tree" else BUSH, weather["season"], true)
		color = Weather.under_snow(color, Weather.lying(weather), 0.45)
		(_greens[kind] as StandardMaterial3D).albedo_color = FieldBuilder.textured(color, FieldBuilder.LEAVES).albedo_color


## The colour the trees' leaves wear.
func leaves() -> Color:
	return (_greens["tree"] as StandardMaterial3D).albedo_color
