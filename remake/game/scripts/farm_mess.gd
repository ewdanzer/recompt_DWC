class_name FarmMess
extends Node3D
## What lies on the farm's ground (docs/desenho-remake-fazenda.md, "Comida e sujeira no chão"): each portion of food
## served, good or gone bad, and each waste, in the cage it is in. Each cage has its places, and a thing keeps its own for
## as long as it lies there: nothing else moves when something is taken away.
## Drawn by code, without the ROM's art.

const STEP := 0.6  ## metres between two places
const SHIFT := 0.05  ## how far from its place a thing may be, each way
const REACH := 0.25  ## no thing is wider than this from its middle: two of them never touch
const BACK := 0.25  ## towards the back: the cage's sign would hide the front ones
const MOST := 100  ## of one kind of thing in a cage; far more than its places
const WASTE := Color(0.42, 0.27, 0.15)
const MEAT := Color(0.72, 0.33, 0.2)
const ROTTEN := Color(0.38, 0.44, 0.2)
const BONE := Color(0.95, 0.92, 0.82)

var _shown := {"waste": [], "food": [], "rotten": []}
var _held := {}  ## cage -> {thing: its place}
var _dirt := []  ## [its cage, where it is] of what can be cleaned
var _served := {}  ## farm.digimon index -> (the number of its oldest portion, how many): the oldest is eaten first


func _init() -> void:
	for kind: String in _shown:
		var node := MultiMeshInstance3D.new()
		node.name = kind
		node.multimesh = MultiMesh.new()
		node.multimesh.transform_format = MultiMesh.TRANSFORM_3D
		node.multimesh.mesh = _pile() if kind == "waste" else _meat(MEAT if kind == "food" else ROTTEN)
		add_child(node)


## Draws what is on the ground of `cages` and of who lives there (the snapshot's), at the places `plots` has for them.
func apply(cages: Array, digimon: Array, plots: FarmPlots) -> void:
	var served := {}
	var dirt := []
	var cage_of := {}  # thing -> its cage, of what can be cleaned
	var here := {}  # where it lies -> {what it is, one key for each thing: its kind}
	for c: Dictionary in cages:
		var id := String(c["id"])
		var things: Dictionary = here.get_or_add(plots.drawn_as(id), {})
		for i in mini(int(c.get("waste", 0)), MOST):
			things["%s|waste|%d" % [id, i]] = "waste"
			cage_of["%s|waste|%d" % [id, i]] = id
		for d in digimon.size():
			if digimon[d].get("home", "") == id:
				var count := mini(int(digimon[d].get("portions", 0)), MOST)
				var had: Vector2i = _served.get(d, Vector2i.ZERO)
				served[d] = Vector2i(had.x + maxi(had.y - count, 0) if count > 0 else 0, count)
				for i in range(served[d].x, served[d].x + count):
					things["%d|food|%d" % [d, i]] = "rotten" if digimon[d].get("rotten", false) else "food"
					if digimon[d].get("rotten", false):
						cage_of["%d|food|%d" % [d, i]] = id
	var now := {"waste": [], "food": [], "rotten": []}
	var held := {}
	for id: String in here:
		if here[id].is_empty():
			continue
		held[id] = _settle(here[id], _held.get(id, {}), _places(id, plots.area(id)))
		for key: String in here[id]:
			if held[id].has(key):
				now[here[id][key]].append(held[id][key])
				if cage_of.has(key):
					dirt.append([cage_of[key], held[id][key]])
	_held = held
	_served = served
	_dirt = dirt
	if now == _shown:
		return
	_shown = now
	for kind: String in now:
		_place(get_node(kind), now[kind])


## Where each of `things` lies: where it was (`held`), or the first of `places` nothing holds, from the end for the food.
## Those left without a place are not drawn.
static func _settle(things: Dictionary, held: Dictionary, places: Array[Vector3]) -> Dictionary:
	var out := {}
	var free := places.duplicate()
	for key: String in things:
		if held.has(key) and places.has(held[key]):
			out[key] = held[key]
			free.erase(held[key])
	for of_food: bool in [true, false]:
		for key: String in things:
			if not out.has(key) and (things[key] != "waste") == of_food and not free.is_empty():
				out[key] = free.pop_back() if of_food else free.pop_front()
	return out


## kind ("waste", "food", "rotten") -> where each one is.
func shown() -> Dictionary:
	return _shown


## The waste, or the food gone bad, under `pos` (viewport pixels), the nearest to it: [its cage, where it is], [] for none.
func dirt_at(pos: Vector2, camera: Camera3D) -> Array:
	var out := []
	var nearest := INF
	for one: Array in _dirt:
		var middle: Vector3 = one[1] + Vector3(0, 0.12, 0)
		if camera.is_position_behind(middle):
			continue
		var at := camera.unproject_position(middle)
		var reach := at.distance_to(camera.unproject_position(middle + camera.global_basis.x * (REACH + 0.05)))
		var far := pos.distance_to(at)
		if far <= reach and far < nearest:
			nearest = far
			out = one
	return out


## Where the portion farm.digimon[index] eats now lies: the one that goes next. Vector3.INF with none drawn.
func food_of(index: int) -> Vector3:
	var key := "%d|food|%d" % [index, _served.get(index, Vector2i.ZERO).x]
	for id: String in _held:
		if _held[id].has(key):
			return _held[id][key]
	return Vector3.INF


static func _place(node: MultiMeshInstance3D, at: Array) -> void:
	var many := node.multimesh
	if many.instance_count < at.size():
		many.instance_count = at.size()
	many.visible_instance_count = at.size()
	for i in at.size():
		var p: Vector3 = at[i]
		var turn := fposmod(p.x * 7.0 + p.z * 13.0, TAU)
		many.set_instance_transform(i, Transform3D(Basis(Vector3.UP, turn), p))


## The places of cage `id`, always in the same order.
static func _places(id: String, area: Array[Rect2]) -> Array[Vector3]:
	var rng := RandomNumberGenerator.new()
	rng.seed = id.hash()
	var out: Array[Vector3] = []
	for r in area:
		for x in int(r.size.x / STEP + 0.01):
			for z in int(r.size.y / STEP + 0.01):
				var p := r.position + Vector2(x + 0.5, z + 0.5) * STEP
				out.append(Vector3(p.x + rng.randf_range(-SHIFT, SHIFT), 0.0, p.y - BACK + rng.randf_range(-SHIFT, SHIFT)))
	for i in range(out.size() - 1, 0, -1):
		var k := rng.randi_range(0, i)
		var one := out[i]
		out[i] = out[k]
		out[k] = one
	return out


static func _pile() -> ArrayMesh:
	var tool := _begin()
	var y := 0.0
	for ring: Array in [[0.17, 0.1], [0.12, 0.09], [0.07, 0.1]]:
		var part := CylinderMesh.new()
		part.bottom_radius = ring[0]
		part.top_radius = ring[0] * 0.55
		part.height = ring[1]
		part.radial_segments = 10
		part.rings = 0
		_add(tool, part, Transform3D(Basis(), Vector3(0, y + ring[1] / 2.0, 0)), WASTE.lightened(y))
		y += ring[1] * 0.85
	return _end(tool)


## Meat on the bone, lying down.
static func _meat(colour: Color) -> ArrayMesh:
	var tool := _begin()
	var meat := SphereMesh.new()
	meat.radius = 0.12
	meat.height = 0.24
	meat.radial_segments = 12
	meat.rings = 6
	_add(tool, meat, Transform3D(Basis.from_scale(Vector3(1.25, 0.9, 1.0)), Vector3(-0.09, 0.11, 0)), colour)
	var bone := BoxMesh.new()
	bone.size = Vector3(0.2, 0.05, 0.05)
	_add(tool, bone, Transform3D(Basis(), Vector3(0.1, 0.1, 0)), BONE)
	var knob := BoxMesh.new()
	knob.size = Vector3(0.05, 0.07, 0.13)
	_add(tool, knob, Transform3D(Basis(), Vector3(0.21, 0.1, 0)), BONE)
	return _end(tool)


static func _begin() -> SurfaceTool:
	var tool := SurfaceTool.new()
	tool.begin(Mesh.PRIMITIVE_TRIANGLES)
	return tool


static func _add(tool: SurfaceTool, part: PrimitiveMesh, at: Transform3D, colour: Color) -> void:
	var arrays := part.get_mesh_arrays()
	var normals := at.basis.inverse().transposed()
	for i: int in arrays[Mesh.ARRAY_INDEX]:
		tool.set_color(colour)
		tool.set_normal((normals * (arrays[Mesh.ARRAY_NORMAL][i] as Vector3)).normalized())
		tool.add_vertex(at * (arrays[Mesh.ARRAY_VERTEX][i] as Vector3))


static func _end(tool: SurfaceTool) -> ArrayMesh:
	var paint := StandardMaterial3D.new()
	paint.vertex_color_use_as_albedo = true
	paint.vertex_color_is_srgb = true
	paint.roughness = 0.85
	tool.set_material(paint)
	return tool.commit()
