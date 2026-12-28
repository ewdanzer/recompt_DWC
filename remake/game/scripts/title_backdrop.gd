class_name TitleBackdrop
extends Node3D
## What is behind the title: a field in the season, the weather and the hour of the save that Continue opens (a clear
## spring day without any), with its Digimon walking about. Only those with art at hand show: nothing is extracted here.

const TERRAIN := "Grass"
const SEED := 23
const WALK := Vector2(6.8, 5.0)  ## half the width and the depth of where they walk
const NEAR := -4.0  ## the far edge of it
const SPEED := 0.7  ## metres a second
const MOST := 6
const SWAY := 1.2  ## metres the camera goes to each side

var walkers: Array[DigimonSprite] = []

var _goals: Array[Vector3] = []
var _rests: Array[float] = []
var _shown := {"none": true}  ## the summary on the screen
var _camera := Camera3D.new()
var _rng := RandomNumberGenerator.new()
var _time := 0.0


func _ready() -> void:
	_camera.fov = 30.0
	_camera.rotation_degrees.x = -26.5  # the field's far edge stays above the screen
	_camera.position = Vector3(0, 6.6, 13.5)
	add_child(_camera)
	_camera.add_child(preload("res://scenes/post_fx.tscn").instantiate())
	_camera.make_current()
	_rng.seed = SEED


## Lays out the field for `summary` (FarmCore.peek's; empty without a save), unless it is the one shown.
func show_farm(summary: Dictionary) -> void:
	if summary == _shown:
		return
	_shown = summary.duplicate(true)
	for sprite in walkers:
		sprite.queue_free()
	walkers.clear()
	_goals.clear()
	_rests.clear()
	var old := get_node_or_null("Field")
	if old != null:
		remove_child(old)
		old.queue_free()
	var hour := int(summary.get("minute_of_day", 12 * 60)) / 60
	var night := hour < 6 or hour >= 19
	var weather := Weather.CLEAR if summary.is_empty() else Weather.now(summary)
	var field := FieldBuilder.build(TERRAIN, SEED, night, weather)
	var pieces := field.get_node("Pieces")
	for piece: Node3D in pieces.get_children():  # what would stand before the camera or where they walk
		if piece.position.z > NEAR - 1.0:
			piece.position.z = NEAR - 1.0 - absf(piece.position.z) * 0.6
	(field.get_node("Light") as DirectionalLight3D).light_energy *= 0.75  # it is seen from low, and bright
	add_child(field)
	var falls := String((field.get_meta("weather") as Dictionary)["kind"])
	Weather.fall(field, falls)
	_camera.environment = FieldBuilder.environment(String(field.get_meta("theme")), night, falls)
	_bring(summary.get("species", PackedStringArray()))


## The Digimon of `species` that a pack or the cache draws.
func _bring(species: PackedStringArray) -> void:
	if species.is_empty():
		return
	var bases := {}
	var layer := RomCache.layer_path("species.json")
	if FileAccess.file_exists(layer):
		var known: Variant = JSON.parse_string(FileAccess.get_file_as_string(layer))
		if known is Dictionary:
			for s: Dictionary in known.get("species", []):
				bases[String(s.get("id", ""))] = String(s.get("sprite_base", ""))
	var packs := ArtPacks.new()
	packs.scan()
	for id in species.slice(0, MOST):
		var art := packs.choose(id, String(bases.get(id, "")), RomCache.cache_dir)
		if art.is_empty() or art.has("error"):
			continue
		var sprite := DigimonSprite.new()
		sprite.show_art(art)
		let_in(sprite)


## Puts `sprite` on the field, to walk about.
func let_in(sprite: DigimonSprite) -> void:
	sprite.position = _somewhere()
	add_child(sprite)
	sprite.play_pose("walk")
	walkers.append(sprite)
	_goals.append(_somewhere())
	_rests.append(0.0)


## The panel hides the middle: they go from side to side of it, or before it.
func _somewhere() -> Vector3:
	var side := -1.0 if _rng.randf() < 0.5 else 1.0
	return Vector3(side * _rng.randf_range(3.5, WALK.x), 0, NEAR + _rng.randf_range(0.0, WALK.y))


func _process(delta: float) -> void:
	_time += delta
	_camera.position.x = sin(_time * 0.1) * SWAY
	for i in walkers.size():
		if _rests[i] > 0.0:
			_rests[i] -= delta
			continue
		var sprite := walkers[i]
		var way := _goals[i] - sprite.position
		if way.length() <= SPEED * delta:
			sprite.position = _goals[i]
			_goals[i] = _somewhere()
			_rests[i] = _rng.randf_range(1.0, 4.0)
			sprite.play_pose("idle")
			continue
		sprite.play_pose("walk")
		sprite.look(way.x)
		sprite.position += way.normalized() * SPEED * delta
