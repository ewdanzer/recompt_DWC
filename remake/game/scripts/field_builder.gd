class_name FieldBuilder
extends RefCounted
## The hunt's field (docs/desenho-remake-caca.md, "Como fica"; docs/plano-remake-caca.md, task 12): 48 x 32 m of ground
## in one of 8 themes, from the gate's terrain (the 16 names the ROM gives, ov012:0x02114444), with pieces of simple
## geometry spread by a seed and a sun that is low and blue at night. The themes, their colours and pieces are
## invented: docs/desenho-remake-caca.md, "Escolhas do remake". The tamer starts at the middle: no piece stands within
## CLEAR_RADIUS of it.

const SIZE := Vector2(48.0, 32.0)
const CLEAR_RADIUS := 4.0
const MARGIN := 1.5  ## no piece on the field's edge
const PIECES := 46

const GRASS := preload("res://art/tiles/grass.png")
const SAND := preload("res://art/tiles/sand.png")
const STONE := preload("res://art/tiles/stone.png")
const LEAVES := preload("res://art/tiles/leaves.png")
## theme -> the ground's tile (remake/tools/make_tiles.py), in the theme's colour: the grass 1 m wide, as the farm's, the others 2
const TILES := {"meadow": GRASS, "forest": GRASS, "swamp": GRASS, "coast": SAND, "rock": STONE, "mine": STONE,
		"snow": preload("res://art/tiles/snow.png"), "heat": SAND}
const GROWS := ["meadow", "forest", "swamp"]  ## the themes whose green follows the seasons

## terrain -> theme
const TERRAINS := {"Grass": "meadow", "Savanna": "meadow", "Oasis": "meadow", "Forest": "forest", "Jungle": "forest",
		"Damp": "swamp", "Sewer": "swamp", "Seaside": "coast", "Canyon": "rock", "Crag": "rock", "Mine": "mine",
		"Factory": "mine", "Ice": "snow", "Volcano": "heat", "Desert": "heat", "Ruins": "heat"}

## theme -> the ground, the sky, and the pieces ([kind, weight, colour]): tree (a trunk and a crown), bush (a ball),
## rock (a squat box), pillar (a tall box), crystal (a thin cone), pool (a flat disc).
const THEMES := {
	"meadow": {"ground": Color(0.42, 0.62, 0.3), "sky": Color(0.45, 0.65, 0.92),
		"pieces": [["tree", 3, Color(0.25, 0.5, 0.22)], ["bush", 4, Color(0.32, 0.58, 0.26)], ["rock", 1, Color(0.6, 0.58, 0.52)]]},
	"forest": {"ground": Color(0.26, 0.42, 0.22), "sky": Color(0.4, 0.58, 0.72),
		"pieces": [["tree", 6, Color(0.16, 0.38, 0.18)], ["bush", 3, Color(0.2, 0.44, 0.2)], ["rock", 1, Color(0.45, 0.45, 0.4)]]},
	"swamp": {"ground": Color(0.3, 0.36, 0.24), "sky": Color(0.5, 0.56, 0.5),
		"pieces": [["pool", 3, Color(0.22, 0.32, 0.3)], ["bush", 3, Color(0.3, 0.4, 0.2)], ["tree", 2, Color(0.28, 0.36, 0.2)]]},
	"coast": {"ground": Color(0.86, 0.8, 0.6), "sky": Color(0.5, 0.75, 0.95),
		"pieces": [["pool", 2, Color(0.25, 0.55, 0.75)], ["rock", 3, Color(0.62, 0.6, 0.55)], ["tree", 2, Color(0.3, 0.55, 0.25)]]},
	"rock": {"ground": Color(0.66, 0.5, 0.36), "sky": Color(0.6, 0.72, 0.88),
		"pieces": [["rock", 4, Color(0.6, 0.42, 0.3)], ["pillar", 3, Color(0.55, 0.38, 0.28)], ["bush", 1, Color(0.45, 0.5, 0.3)]]},
	"mine": {"ground": Color(0.34, 0.32, 0.32), "sky": Color(0.36, 0.38, 0.44),
		"pieces": [["pillar", 4, Color(0.45, 0.45, 0.5)], ["rock", 3, Color(0.36, 0.34, 0.33)], ["crystal", 2, Color(0.55, 0.75, 0.95)]]},
	"snow": {"ground": Color(0.74, 0.8, 0.88), "sky": Color(0.7, 0.8, 0.92),
		"pieces": [["crystal", 3, Color(0.7, 0.85, 1.0)], ["rock", 2, Color(0.8, 0.84, 0.9)], ["tree", 2, Color(0.25, 0.4, 0.35)]]},
	"heat": {"ground": Color(0.78, 0.56, 0.32), "sky": Color(0.9, 0.7, 0.5),
		"pieces": [["rock", 4, Color(0.5, 0.3, 0.22)], ["pillar", 3, Color(0.72, 0.6, 0.45)], ["pool", 1, Color(0.95, 0.4, 0.12)]]},
}


## The theme of a gate's terrain; "meadow" for a name the ROM does not give.
static func theme_of(terrain: String) -> String:
	return TERRAINS.get(terrain, "meadow")


## The field of `terrain`: Ground (the plane), Pieces (one Node3D per piece, the same places for the same seed, by day or
## at night) and Light (the sun). Its metas "theme" and "night" say what it was built for.
## `weather` (Weather.of) colours the ground and the leaves where things grow, and its snow lies where it falls.
static func build(terrain: String, seed: int, night: bool, weather := Weather.CLEAR) -> Node3D:
	var theme := theme_of(terrain)
	var look: Dictionary = THEMES[theme]
	var here := Weather.at(terrain, weather)
	var season: int = here["season"]
	var kind: String = here["kind"]
	var lies: int = here["lies"]
	var field := Node3D.new()
	field.name = "Field"
	field.set_meta("theme", theme)
	field.set_meta("night", night)
	field.set_meta("weather", here)

	var ground := MeshInstance3D.new()
	ground.name = "Ground"
	var plane := PlaneMesh.new()
	plane.size = SIZE + Vector2(16, 16)  # beyond the edge, so the camera never sees the void
	ground.mesh = plane
	var grain := StandardMaterial3D.new()
	grain.albedo_texture = Weather.tinted(TILES[theme], (look["ground"] as Color).lightened(0.08))
	grain.uv1_scale = Vector3.ONE if TILES[theme] == GRASS else Vector3(0.5, 0.5, 1)
	Weather.dress(grain, here)
	ground.material_override = lay(grain, plane.size)
	(ground.material_override as StandardMaterial3D).albedo_color = Color(0.92, 0.92, 0.92)
	field.add_child(ground)
	var edge := MeshInstance3D.new()  # the field itself, a shade lighter than what lies beyond
	edge.name = "Area"
	var area := PlaneMesh.new()
	area.size = SIZE
	edge.mesh = area
	edge.position.y = 0.004
	edge.material_override = lay(grain, SIZE)
	edge.set_meta("grain", grain)
	field.add_child(edge)

	var pieces := Node3D.new()
	pieces.name = "Pieces"
	field.add_child(pieces)
	var rng := RandomNumberGenerator.new()
	rng.seed = seed
	var kinds: Array = look["pieces"]
	var total := 0
	for k: Array in kinds:
		total += int(k[1])
	for i in PIECES:
		var place := Vector2.ZERO
		while place.length() < CLEAR_RADIUS:
			place = Vector2(rng.randf_range(-SIZE.x / 2.0 + MARGIN, SIZE.x / 2.0 - MARGIN),
					rng.randf_range(-SIZE.y / 2.0 + MARGIN, SIZE.y / 2.0 - MARGIN))
		var pick := rng.randi_range(0, total - 1)
		var piece_kind: Array = kinds[0]
		for k: Array in kinds:
			pick -= int(k[1])
			if pick < 0:
				piece_kind = k
				break
		var color: Color = piece_kind[2]
		if piece_kind[0] in ["tree", "bush"]:
			color = Weather.under_snow(Weather.green(color, season, true), lies, 0.45)
		var piece := _piece(String(piece_kind[0]), color, rng.randf_range(0.8, 1.3))
		piece.position = Vector3(place.x, 0, place.y)
		piece.rotation.y = rng.randf_range(0.0, TAU)
		pieces.add_child(piece)

	var sun := DirectionalLight3D.new()
	sun.name = "Light"
	sun.shadow_enabled = true
	sun.rotation_degrees = Vector3(-25, 160, 0) if night else Vector3(-55, 30, 0)
	sun.light_color = Color(0.6, 0.7, 1.0) if night else Color(1.0, 0.97, 0.9)
	sun.light_energy = 0.3 if night else 0.85  # more, and the grass turns white
	if not kind.is_empty():
		sun.light_energy *= 0.6 if night else 0.77
	field.add_child(sun)
	return field


## The sky and the ambient light of a theme, by day or at night, for the scene's camera.
static func environment(theme: String, night: bool, falls := "") -> Environment:
	var look: Dictionary = THEMES.get(theme, THEMES["meadow"])
	var sky_color: Color = look["sky"]
	if night:
		sky_color = sky_color.darkened(0.75).lerp(Color(0.1, 0.12, 0.3), 0.4)
	if not falls.is_empty():
		var grey := sky_color.get_luminance()
		sky_color = sky_color.lerp(Color(grey, grey, grey * 1.08), 0.7)
	var sky_material := ProceduralSkyMaterial.new()
	sky_material.sky_top_color = sky_color
	sky_material.sky_horizon_color = sky_color.lightened(0.25)
	sky_material.ground_horizon_color = sky_material.sky_horizon_color
	var sky := Sky.new()
	sky.sky_material = sky_material
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.45, 0.5, 0.75) if night else Color(0.8, 0.86, 0.95)
	env.ambient_light_energy = 0.35 if night else 0.5
	env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	env.glow_enabled = true
	env.glow_intensity = 0.8
	env.glow_bloom = 0.1
	return env


## `grain` (a tile and how much of it is in a metre) on a flat plane of `size`, laid from its middle.
static func lay(grain: StandardMaterial3D, size: Vector2) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_texture = grain.albedo_texture
	m.uv1_scale = grain.uv1_scale * Vector3(size.x, size.y, 1)
	m.uv1_offset = Vector3(-m.uv1_scale.x / 2.0, -m.uv1_scale.y / 2.0, 0)
	m.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC
	m.roughness = 0.95
	return m


static func textured(color: Color, tile: Texture2D = null) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	if tile != null:
		var mean := Weather.mean(tile)
		m.albedo_color = Color(color.r / mean.r, color.g / mean.g, color.b / mean.b)
		m.albedo_texture = tile
		m.uv1_triplanar = true
		m.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST_WITH_MIPMAPS
	m.roughness = 0.9
	return m


static func _piece(kind: String, color: Color, scale: float) -> Node3D:
	var piece := Node3D.new()
	piece.name = kind.capitalize()
	piece.set_meta("kind", kind)
	match kind:
		"tree":
			var trunk := CylinderMesh.new()
			trunk.top_radius = 0.12
			trunk.bottom_radius = 0.18
			trunk.height = 1.4 * scale
			_add(piece, trunk, Color(0.4, 0.28, 0.18), Vector3(0, trunk.height / 2.0, 0))
			var crown := SphereMesh.new()
			crown.radius = 0.9 * scale
			crown.height = 1.6 * scale
			_add(piece, crown, color, Vector3(0, trunk.height + crown.height * 0.35, 0), LEAVES)
		"bush":
			var ball := SphereMesh.new()
			ball.radius = 0.5 * scale
			ball.height = 0.8 * scale
			_add(piece, ball, color, Vector3(0, ball.height * 0.4, 0), LEAVES)
		"rock":
			var box := BoxMesh.new()
			box.size = Vector3(1.0, 0.6, 0.8) * scale
			_add(piece, box, color, Vector3(0, box.size.y / 2.0, 0), STONE)
		"pillar":
			var tall := BoxMesh.new()
			tall.size = Vector3(0.6, 2.2, 0.6) * scale
			_add(piece, tall, color, Vector3(0, tall.size.y / 2.0, 0), STONE)
		"crystal":
			var cone := CylinderMesh.new()
			cone.top_radius = 0.0
			cone.bottom_radius = 0.3 * scale
			cone.height = 1.3 * scale
			_add(piece, cone, color, Vector3(0, cone.height / 2.0, 0))
		"pool":
			var disc := CylinderMesh.new()
			disc.top_radius = 1.2 * scale
			disc.bottom_radius = 1.2 * scale
			disc.height = 0.02
			_add(piece, disc, color, Vector3(0, 0.012, 0))
	return piece


static func _add(piece: Node3D, mesh: Mesh, color: Color, at: Vector3, tile: Texture2D = null) -> void:
	var node := MeshInstance3D.new()
	node.mesh = mesh
	node.material_override = textured(color, tile)
	node.position = at
	piece.add_child(node)
