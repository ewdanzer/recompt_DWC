class_name FarmPlots
extends Node3D
## The cages in the field (docs/desenho-remake-fazenda.md, "Tela"): 5 x 4 cells of 4 x 3 m, the 20 of the original's top
## rank. The Waiting Room takes the four by the barn; the others follow, in the farm's order, on a path that keeps each
## cage's cells together. Each has its ground's colour, a low fence and a sign. A cage past the last cell is not drawn.

const CELL := Vector2(4.0, 3.0)
const ORIGIN := Vector2(-10.0, -6.0)
const ROOM := "waiting_room"
const ROOM_CELLS: Array[Vector2i] = [Vector2i(0, 0), Vector2i(1, 0), Vector2i(0, 1), Vector2i(1, 1)]
const ROOM_WALK: Array[Vector2i] = [Vector2i(0, 1), Vector2i(1, 1)]  ## the barn stands on the other two
## The other 16 cells, each one beside the next.
const PATH: Array[Vector2i] = [Vector2i(2, 0), Vector2i(2, 1), Vector2i(3, 1), Vector2i(3, 0), Vector2i(4, 0),
		Vector2i(4, 1), Vector2i(4, 2), Vector2i(4, 3), Vector2i(3, 3), Vector2i(3, 2), Vector2i(2, 2), Vector2i(2, 3),
		Vector2i(1, 3), Vector2i(1, 2), Vector2i(0, 2), Vector2i(0, 3)]
const MARGIN := 0.5  ## the Digimon keep from the edges of a cell
## The ground's colour by a word of the cage's ID; any other keeps the dirt's.
const GROUND := {"volcano": Color(0.55, 0.2, 0.12), "beach": Color(0.93, 0.82, 0.55), "ice": Color(0.72, 0.88, 0.98),
		"garden": Color(0.9, 0.55, 0.7), "mountain": Color(0.5, 0.45, 0.42), "infirmary": Color(0.92, 0.95, 0.95),
		"gym": Color(0.8, 0.5, 0.25), "playground": Color(0.85, 0.72, 0.35), "cave": Color(0.3, 0.28, 0.36),
		"grassland": Color(0.5, 0.68, 0.3), "forest": Color(0.24, 0.42, 0.2), "jungle": Color(0.3, 0.52, 0.2),
		"ranch": Color(0.55, 0.62, 0.32), "desert": Color(0.88, 0.7, 0.42), "factory": Color(0.45, 0.47, 0.5),
		"graveyard": Color(0.4, 0.38, 0.42), "springs": Color(0.45, 0.75, 0.85), "waiting_room": Color(0.7, 0.62, 0.45)}
const DIRT := Color(0.6, 0.48, 0.32)
const DIRT_MEAN := Color(0.573, 0.426, 0.282)  ## the mean colour of res://art/tiles/dirt.png, which the ground wears tinted

const WARM := ["volcano", "springs"]  ## the cages where no snow lies

## Snow on the ground of every cage but the WARM ones.
var snow := 0:
	set(value):
		if value != snow:
			snow = value
			_snowed = null
			for id: String in _floors:
				_paint(id)

var _floors := {}  ## cage id -> its ground's material
var _snowed: Texture2D  ## the dirt under the snow, made when first shown
var _cells := {}  ## cage id -> Array[Vector2i]
var _drawn := []  ## the cages drawn, as apply got them


## Lays out `cages` (the snapshot's: [{"id", "name", "cells"}] in the farm's order); nothing to do when they are the same.
func apply(cages: Array) -> void:
	var now := cages.map(func(c: Dictionary) -> Array: return [c["id"], c["name"], c["cells"]])
	if now == _drawn:
		return
	_drawn = now
	_cells.clear()
	_floors.clear()
	for child in get_children():
		remove_child(child)
		child.queue_free()
	var next := 0
	for c: Dictionary in cages:
		var id := String(c["id"])
		if id == ROOM:
			_cells[id] = ROOM_CELLS
		else:
			var count := maxi(int(c["cells"]), 1)
			if next + count > PATH.size():
				continue
			_cells[id] = PATH.slice(next, next + count)
			next += count
		_draw_cage(id, String(c["name"]))


## The cells of cage `id` a Digimon walks, in metres (x, z); those of the Waiting Room for one that is not drawn; none on
## a farm without cages.
func area(id: String) -> Array[Rect2]:
	var out: Array[Rect2] = []
	for cell in _walk_cells(id):
		out.append(_rect(cell).grow(-MARGIN))
	return out


## The cage whose cells `id` uses: itself, or the Waiting Room when it is not drawn.
func drawn_as(id: String) -> String:
	return id if _cells.has(id) else ROOM


## Whether any of `points` is outside the cage; false on a farm without cages.
func outside(id: String, points: Array) -> bool:
	var cells := _walk_cells(id)
	if cells.is_empty():
		return false
	return points.any(func(p: Vector3) -> bool:
		return not cells.any(func(cell: Vector2i) -> bool: return _rect(cell).has_point(Vector2(p.x, p.z))))


## A point of the cage that a straight walk from `from` reaches without leaving it: in the same cell or in one beside it.
func point(id: String, rng: RandomNumberGenerator, from: Vector3) -> Vector3:
	var cells := _walk_cells(id)
	var here := _cell_of(from)
	var near := cells.filter(func(cell: Vector2i) -> bool:
		return absi(cell.x - here.x) + absi(cell.y - here.y) <= 1)
	return _point_in(near if cells.has(here) else cells, rng)


## Where to walk straight to next, on the way from `from` to `to` in cage `id`: `to` itself, or the middle of the next cell.
## `to` when there is no way (one of them is outside the cage).
func way(id: String, from: Vector3, to: Vector3) -> Vector3:
	var cells := _walk_cells(id)
	var here := _cell_of(from)
	var there := _cell_of(to)
	var next := {there: there}  # cell -> the one after it on the way, found from the end
	var edge: Array[Vector2i] = [there]
	while not edge.is_empty() and not next.has(here):
		var cell: Vector2i = edge.pop_front()
		for side: Vector2i in [Vector2i.LEFT, Vector2i.RIGHT, Vector2i.UP, Vector2i.DOWN]:
			if cells.has(cell + side) and not next.has(cell + side):
				next[cell + side] = cell
				edge.append(cell + side)
	var after: Vector2i = next.get(here, there)
	return to if after == there else _at(_rect(after).get_center(), to.y)


static func _cell_of(p: Vector3) -> Vector2i:
	return Vector2i(((Vector2(p.x, p.z) - ORIGIN) / CELL).floor())


## A point anywhere in the cage.
func anywhere(id: String, rng: RandomNumberGenerator) -> Vector3:
	return _point_in(_walk_cells(id), rng)


func _walk_cells(id: String) -> Array:
	return ROOM_WALK if id == ROOM or not _cells.has(id) and _cells.has(ROOM) else _cells.get(id, [])


static func _point_in(cells: Array, rng: RandomNumberGenerator) -> Vector3:
	var r := _rect(cells[rng.randi_range(0, cells.size() - 1)]).grow(-MARGIN)
	return Vector3(rng.randf_range(r.position.x, r.end.x), 0.0, rng.randf_range(r.position.y, r.end.y))


static func _rect(cell: Vector2i) -> Rect2:
	return Rect2(ORIGIN + Vector2(cell) * CELL, CELL)


static func _ground(id: String) -> Color:
	for word: String in GROUND:
		if id.contains(word):
			return GROUND[word]
	return DIRT


## One mesh for the ground and one for the fence, and the sign at the front.
func _draw_cage(id: String, title: String) -> void:
	var cells: Array = _cells[id]
	var ground := SurfaceTool.new()
	ground.begin(Mesh.PRIMITIVE_TRIANGLES)
	var fence := SurfaceTool.new()
	fence.begin(Mesh.PRIMITIVE_TRIANGLES)
	var posts := {}
	for cell: Vector2i in cells:
		var r := _rect(cell)
		var plane := PlaneMesh.new()
		plane.size = CELL
		ground.append_from(plane, 0, Transform3D(Basis(), _at(r.get_center(), 0.012)))
		for side: Array in [[Vector2i(0, -1), r.position, Vector2(r.end.x, r.position.y)],
				[Vector2i(0, 1), Vector2(r.position.x, r.end.y), r.end],
				[Vector2i(-1, 0), r.position, Vector2(r.position.x, r.end.y)],
				[Vector2i(1, 0), Vector2(r.end.x, r.position.y), r.end]]:
			if cells.has(cell + side[0]):
				continue
			var a: Vector2 = side[1]
			var b: Vector2 = side[2]
			var rail := BoxMesh.new()
			rail.size = Vector3(absf(b.x - a.x) + 0.06, 0.07, absf(b.y - a.y) + 0.06)
			fence.append_from(rail, 0, Transform3D(Basis(), _at((a + b) / 2.0, 0.28)))
			posts[a] = true
			posts[b] = true
	for corner: Vector2 in posts:
		var post := BoxMesh.new()
		post.size = Vector3(0.12, 0.42, 0.12)
		fence.append_from(post, 0, Transform3D(Basis(), _at(corner, 0.21)))
	var colour := StandardMaterial3D.new()
	_floors[id] = colour
	_paint(id)
	colour.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC
	colour.uv1_scale = Vector3(CELL.x, CELL.y, 1)
	colour.roughness = 0.95
	var floor_mesh := _add_mesh(ground.commit(), colour)
	floor_mesh.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_add_mesh(fence.commit(), preload("res://art/materials/fence.tres"))
	var front := _rect(cells[0])  # the sign stands on the cell nearest the camera, the leftmost of them
	for cell: Vector2i in cells:
		var r := _rect(cell)
		if r.end.y > front.end.y or (r.end.y == front.end.y and r.position.x < front.position.x):
			front = r
	var sign_label := Label3D.new()
	sign_label.name = "Sign_" + id
	sign_label.text = title
	sign_label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	# in the opaque pass: the tilt-shift draws over the transparent one
	sign_label.alpha_cut = Label3D.ALPHA_CUT_DISCARD
	sign_label.font_size = 48
	sign_label.outline_size = 16
	sign_label.pixel_size = 0.009
	sign_label.position = _at(Vector2(front.position.x + CELL.x / 2.0, front.end.y - 0.05), 0.5)
	add_child(sign_label)


## The colour one sees on cage `id`'s ground, on the average.
func ground_color(id: String) -> Color:
	var color := _ground(id)
	return Weather.under_snow(color, snow, 0.6) if _snow_on(id) else color


func _snow_on(id: String) -> bool:
	return snow > 0 and not WARM.any(func(word: String) -> bool: return id.contains(word))


## The ground of cage `id`: the dirt, or the snow over it, tinted to ground_color.
func _paint(id: String) -> void:
	var dirt: Texture2D = preload("res://art/tiles/dirt.png")
	var mean := DIRT_MEAN
	if _snow_on(id):
		if _snowed == null:
			_snowed = Weather.snowed(dirt, snow)
		dirt = _snowed
		mean = Weather.under_snow(mean, snow)
	var g := ground_color(id)
	var material: StandardMaterial3D = _floors[id]
	material.albedo_texture = dirt
	material.albedo_color = Color(g.r / mean.r, g.g / mean.g, g.b / mean.b)


func _add_mesh(mesh: Mesh, material: Material) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	node.mesh = mesh
	node.material_override = material
	add_child(node)
	return node


static func _at(p: Vector2, y: float) -> Vector3:
	return Vector3(p.x, y, p.y)
