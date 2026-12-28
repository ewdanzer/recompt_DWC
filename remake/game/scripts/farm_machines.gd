class_name FarmMachines
extends Node3D
## The routine's machines the farm has bought (docs/desenho-remake-rotina.md, "No campo"), beside the barn, in the part of
## the Waiting Room where no Digimon walks: the feeder's hopper, the cleaner's bin and broom, the trainer's dummy. Each has
## three lamps on a post, one lit for each level, all dark while it is paused. At its rounds a piece of it moves: the
## feeder's lid, the broom, the dummy.

const BARN_SIDE := -4.9  ## the barn's wall, and a little more
const Z := -4.3
const PLACES := {"feeder": -4.25, "cleaner": -3.3, "trainer": -2.5}  ## x, in metres
const TOP := 3
const WOOD := Color(0.62, 0.42, 0.24)
const DARK := Color(0.16, 0.16, 0.2)
const LIT := Color(0.45, 1.0, 0.5)
## Boxes [centre, size, colour] from the machine's place on the ground; the front is +z.
const SHAPES := {
	"feeder": [
		[Vector3(0, 0.72, 0), Vector3(0.6, 0.6, 0.5), Color(0.8, 0.26, 0.2)],
		[Vector3(0, 1.06, 0), Vector3(0.7, 0.1, 0.6), Color(0.93, 0.9, 0.82)],
		[Vector3(0, 0.38, 0.06), Vector3(0.3, 0.12, 0.3), Color(0.6, 0.62, 0.66)],
		[Vector3(-0.24, 0.21, -0.18), Vector3(0.09, 0.42, 0.09), WOOD],
		[Vector3(0.24, 0.21, -0.18), Vector3(0.09, 0.42, 0.09), WOOD],
		[Vector3(0, 0.1, 0.3), Vector3(0.74, 0.2, 0.36), WOOD],
		[Vector3(0, 0.21, 0.3), Vector3(0.62, 0.04, 0.24), Color(0.95, 0.75, 0.35)]],
	"cleaner": [
		[Vector3(-0.08, 0.36, 0), Vector3(0.46, 0.72, 0.46), Color(0.22, 0.45, 0.75)],
		[Vector3(-0.08, 0.76, 0), Vector3(0.54, 0.08, 0.54), Color(0.14, 0.3, 0.54)],
		[Vector3(-0.08, 0.83, 0), Vector3(0.18, 0.06, 0.1), Color(0.6, 0.62, 0.66)],
		[Vector3(0.28, 0.66, 0.14), Vector3(0.05, 0.96, 0.05), WOOD],
		[Vector3(0.28, 0.1, 0.14), Vector3(0.2, 0.2, 0.12), Color(0.93, 0.8, 0.4)]],
	"trainer": [
		[Vector3(0, 0.05, 0), Vector3(0.5, 0.1, 0.36), WOOD],
		[Vector3(0, 0.32, 0), Vector3(0.1, 0.5, 0.1), WOOD],
		[Vector3(0, 0.78, 0), Vector3(0.38, 0.52, 0.28), Color(0.88, 0.75, 0.5)],
		[Vector3(0, 0.8, 0.15), Vector3(0.24, 0.24, 0.02), Color(0.95, 0.95, 0.92)],
		[Vector3(0, 0.8, 0.165), Vector3(0.12, 0.12, 0.02), Color(0.85, 0.2, 0.18)],
		[Vector3(0, 0.9, 0), Vector3(0.68, 0.08, 0.08), WOOD],
		[Vector3(0, 1.17, 0), Vector3(0.24, 0.24, 0.22), Color(0.88, 0.75, 0.5)]]}
## The first and the last of the boxes above that move, together.
const PIECES := {"feeder": [1, 1], "cleaner": [3, 4], "trainer": [2, 6]}
const WORK := 2.4  ## seconds a round is shown for
const LATE := 60  ## minutes: a round passed longer ago than this in one go was missed, and is not shown
## The lamps' post, behind each one.
const POST := [Vector3(0, 0.75, -0.34), Vector3(0.06, 1.5, 0.06), WOOD]
const PLATE := [Vector3(0, 1.5, -0.32), Vector3(0.5, 0.18, 0.06), DARK]
const LAMP := Vector3(0.11, 0.11, 0.04)

var _drawn := {}
var _minutes := -1  ## the farm's clock at the last apply
var _work := {}  ## id -> how far it is in its round, 0 to 1


## Draws those of `routine` (FarmCore.routine) that were bought, unless they are the same, and starts those that had a
## round since the last time; `minutes` is the farm's clock, since its first day.
func apply(routine: Array, minutes := -1) -> void:
	_draw_bought(routine)
	var passed := minutes - _minutes if _minutes >= 0 else 0
	if passed > 0 and passed <= LATE:
		for m: Dictionary in routine:
			for at: int in m.get("now", []):
				if _drawn.has(m["id"]) and bool(m["on"]) and posmod(minutes - at, 1440) < passed:
					_work[m["id"]] = 0.0
	_minutes = minutes


func _process(delta: float) -> void:
	for id: String in _work.keys():
		_work[id] = minf(_work[id] + delta / WORK, 1.0)
		(get_node(id + "/Piece") as Node3D).transform = piece_at(id, _work[id]) if _work[id] < 1.0 else Transform3D.IDENTITY
		if _work[id] >= 1.0:
			_work.erase(id)


## The IDs of those in the middle of a round.
func working() -> Array:
	return _work.keys()


## Where the moving piece of `id` is, `done` (0 to 1) of its round: the lid opens and shuts twice, the broom sweeps to
## the front, and the dummy shakes less and less.
static func piece_at(id: String, done: float) -> Transform3D:
	match id:
		"feeder":
			return Transform3D(Basis.IDENTITY, Vector3(0, 0.22 * absf(sin(TAU * done)), 0))
		"cleaner":
			var sweep := absf(sin(TAU * 1.5 * done))
			return _turned(Vector3(0.28, 0, 0.14), Vector3.RIGHT, -0.3 * sweep).translated(Vector3(0, 0, 0.45 * sweep))
	return _turned(Vector3(0, 0.1, 0), Vector3.BACK, 0.16 * sin(TAU * 4.0 * done) * (1.0 - done))


## Turned about `axis` at `foot`.
static func _turned(foot: Vector3, axis: Vector3, angle: float) -> Transform3D:
	return Transform3D(Basis(axis, angle), Vector3.ZERO).translated_local(-foot).translated(foot)


func _draw_bought(routine: Array) -> void:
	var now := {}
	for m: Dictionary in routine:
		if int(m["level"]) > 0 and SHAPES.has(m["id"]):
			now[m["id"]] = {"level": int(m["level"]), "on": bool(m["on"])}
	if now == _drawn:
		return
	_drawn = now
	_work.clear()
	for child in get_children():
		remove_child(child)
		child.queue_free()
	for id: String in now:
		var machine := MeshInstance3D.new()
		machine.name = id
		machine.mesh = _mesh(id, now[id]["level"] if now[id]["on"] else 0)
		machine.position = Vector3(PLACES[id], 0.0, Z)
		var piece := MeshInstance3D.new()
		piece.name = "Piece"
		piece.mesh = _piece(id)
		machine.add_child(piece)
		add_child(machine)


## id -> {"level", "on"} of each one drawn.
func shown() -> Dictionary:
	return _drawn


static func _mesh(id: String, lit: int) -> ArrayMesh:
	var body := _painted(1.0)
	var still: Array = SHAPES[id].slice(0, PIECES[id][0]) + SHAPES[id].slice(PIECES[id][1] + 1)
	for box: Array in still + [POST, PLATE]:
		_box(body, box[0], box[1], box[2])
	var glow := _painted(0.4)
	(glow[1] as StandardMaterial3D).emission_enabled = true
	(glow[1] as StandardMaterial3D).emission = LIT
	for i in TOP:
		var at := Vector3((i - (TOP - 1) / 2.0) * 0.15, PLATE[0].y, PLATE[0].z + 0.04)
		_box(glow if i < lit else body, at, LAMP, LIT if i < lit else Color(0.34, 0.36, 0.4))
	var mesh: ArrayMesh = (body[0] as SurfaceTool).commit()
	mesh.surface_set_material(0, body[1])
	if lit > 0:
		(glow[0] as SurfaceTool).commit(mesh)
		mesh.surface_set_material(1, glow[1])
	return mesh


static func _piece(id: String) -> ArrayMesh:
	var body := _painted(1.0)
	for box: Array in SHAPES[id].slice(PIECES[id][0], PIECES[id][1] + 1):
		_box(body, box[0], box[1], box[2])
	var mesh: ArrayMesh = (body[0] as SurfaceTool).commit()
	mesh.surface_set_material(0, body[1])
	return mesh


## [a surface being built, its material: the colour of each corner].
static func _painted(roughness: float) -> Array:
	var tool := SurfaceTool.new()
	tool.begin(Mesh.PRIMITIVE_TRIANGLES)
	var paint := StandardMaterial3D.new()
	paint.vertex_color_use_as_albedo = true
	paint.vertex_color_is_srgb = true
	paint.roughness = roughness
	return [tool, paint]


static func _box(surface: Array, centre: Vector3, size: Vector3, colour: Color) -> void:
	var tool: SurfaceTool = surface[0]
	var box := BoxMesh.new()
	box.size = size
	var arrays := box.get_mesh_arrays()
	for i: int in arrays[Mesh.ARRAY_INDEX]:
		tool.set_color(colour)
		tool.set_normal(arrays[Mesh.ARRAY_NORMAL][i])
		tool.add_vertex(arrays[Mesh.ARRAY_VERTEX][i] + centre)
