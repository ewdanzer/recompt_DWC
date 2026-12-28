class_name ArenaStands
extends Node3D
## What stands round a match's arena (docs/desenho-remake-batalha.md, "A arena"): a low wall, the two sides' flags, and
## steps behind it with spectators, who cheer at what they see. The people are the remake's own (make_tamer.py).

const ARENA := Vector2(9.6, 5.6)  ## battle.tscn's
const STONE := Color(0.62, 0.6, 0.56)
const BLUE := Color(0.2, 0.42, 0.85)  ## the player's side, on the left
const RED := Color(0.82, 0.24, 0.2)
const ROWS := [Vector2(-4.3, 0.25), Vector2(-5.0, 0.55), Vector2(-5.7, 0.85)]  ## z and height of each step
const WIDE := 15.0
const PERSON := Vector2(0.67, 0.94)
const CHEER := {"critical": 0.8, "fell": 2.0, "over": 4.0}  ## seconds

var seats: Array[Vector3] = []  ## where each spectator is
var _left := 0.0
var _people: ShaderMaterial


func _init() -> void:
	name = "Stands"
	var half := ARENA / 2.0
	for side: float in [-1.0, 1.0]:
		_box(Vector3(ARENA.x + 0.6, 0.24, 0.3), Vector3(0, 0.12, side * (half.y + 0.15)))
		_box(Vector3(0.3, 0.24, ARENA.y), Vector3(side * (half.x + 0.15), 0.12, 0))
		_flag(Vector3(side * (half.x + 0.15), 0, -half.y - 0.15), BLUE if side < 0.0 else RED)  # none in front, over the fight
	for row: Vector2 in ROWS:
		_box(Vector3(WIDE, row.y, 0.7), Vector3(0, row.y / 2.0, row.x))
	_seat_the_crowd()


## Seconds the crowd still cheers.
func cheering() -> float:
	return _left


## The crowd saw `what` (a key of CHEER; nothing for any other).
func cheer(what: String) -> void:
	if CHEER.has(what):
		_left = maxf(_left, CHEER[what])
		_people.set_shader_parameter("cheer", 1.0)


## The crowd cheers without end; quiet again with `on` false.
func party(on := true) -> void:
	_left = INF if on else 0.0
	_people.set_shader_parameter("cheer", 1.0 if on else 0.0)


func _process(delta: float) -> void:
	if _left <= 0.0:
		return
	_left = maxf(0.0, _left - delta)
	_people.set_shader_parameter("cheer", minf(1.0, _left / 0.4))


func _box(size: Vector3, at: Vector3) -> void:
	var node := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	node.mesh = box
	node.material_override = FieldBuilder.textured(STONE, FieldBuilder.STONE)
	node.position = at
	add_child(node)


func _flag(at: Vector3, color: Color) -> void:
	var pole := MeshInstance3D.new()
	var stick := CylinderMesh.new()
	stick.top_radius = 0.035
	stick.bottom_radius = 0.045
	stick.height = 1.7
	pole.mesh = stick
	pole.material_override = FieldBuilder.textured(Color(0.45, 0.32, 0.2))
	pole.position = at + Vector3(0, stick.height / 2.0, 0)
	add_child(pole)
	var cloth := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(0.8, 0.5)
	plane.orientation = PlaneMesh.FACE_Z
	plane.subdivide_width = 8
	cloth.mesh = plane
	var material := ShaderMaterial.new()
	material.shader = preload("res://shaders/flag.gdshader")
	material.set_shader_parameter("color", color)
	cloth.material_override = material
	cloth.position = at + Vector3(0.43, 1.42, 0)
	add_child(cloth)


func _seat_the_crowd() -> void:
	_people = ShaderMaterial.new()
	_people.shader = preload("res://shaders/crowd.gdshader")
	_people.set_shader_parameter("people", preload("res://art/tamer/crowd.png"))
	var quad := QuadMesh.new()
	quad.size = PERSON
	quad.center_offset = Vector3(0, PERSON.y / 2.0, 0)
	quad.material = _people
	var rng := RandomNumberGenerator.new()
	rng.seed = 11
	for row: Vector2 in ROWS:
		var x := -WIDE / 2.0 + rng.randf_range(0.3, 0.6)
		while x < WIDE / 2.0 - 0.3:
			if rng.randf() < 0.85:  # some seats are empty
				seats.append(Vector3(x, row.y, row.x + rng.randf_range(-0.08, 0.08)))
			x += rng.randf_range(0.6, 0.74)
	var crowd := MultiMeshInstance3D.new()
	crowd.name = "Crowd"
	crowd.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var many := MultiMesh.new()
	many.transform_format = MultiMesh.TRANSFORM_3D
	many.use_custom_data = true
	many.mesh = quad
	many.instance_count = seats.size()
	for i in seats.size():
		many.set_instance_transform(i, Transform3D(Basis(), seats[i]))
		many.set_instance_custom_data(i, Color(rng.randi_range(0, 5), rng.randf(), 0, 0))
	crowd.multimesh = many
	add_child(crowd)
