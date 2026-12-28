class_name HuntGround
extends Node3D
## The items the tamer puts on the hunt's ground (docs/desenho-remake-loja.md, "Os itens de chão (c3b)";
## docs/plano-remake-itens-chao.md): where each lies, how long it lasts and what is near it. What an item does to a wild
## Digimon is the core's (HuntCore.touch); HuntScene walks the wild ones and tells it. Every number here is invented (the
## same documents); those of each item come from FarmCore.place_item.

const AHEAD_M := 1.5  ## in front of the tamer
const APART_M := 1.0  ## from a wild one and from another item
const WIRE_M := 0.3  ## how near a wire a wild one gets
const CORNER_M := 0.45  ## how far from a wire's end the way round it turns
const STEP_M := {"mine": 0.75, "catch": 0.75, "meat": 0.5}
const TOY_SPEED := 1.5  ## a decoy's walk; one drawn to anything goes at least this fast
const STOP_M := {"meat": 0.4, "decoy": 1.0, "light": 1.0}  ## where one drawn to it stops
const LURES := ["decoy", "meat"]
const COLORS := {"normal_wire": Color(0.75, 0.75, 0.78), "magnet_wire": Color(0.35, 0.55, 1.0),
	"spark_wire": Color(1.0, 0.85, 0.2), "poison_meat": Color(0.6, 0.3, 0.75), "paralysis_meat": Color(0.85, 0.75, 0.2),
	"yellow_light": Color(1.0, 0.85, 0.35), "blue_light": Color(0.4, 0.65, 1.0), "digicatch": Color(0.35, 0.9, 1.0),
	"digiprison": Color(0.8, 0.45, 1.0), "huge_mine": Color(0.75, 0.2, 0.15)}

## One per item on the ground: {id, index (HuntCore.touch's), ground, at, from and to (a wire's ends; at, for the others),
## reach, hold, status (what it gives), left (seconds; INF until stepped on), eaten, way (a decoy's), told (who was
## already refused), node}
var items: Array[Dictionary] = []


## The ends of what `info` (length, 0 for all but wires) would take at `at`, facing `facing`.
static func ends(at: Vector2, facing: Vector2, length: float) -> Array[Vector2]:
	var half := facing.orthogonal() * length / 2.0
	return [at - half, at + half]


## Whether there is room for it there: on the field, APART_M from every place of `wild` and from the other items.
func has_room(at: Vector2, facing: Vector2, length: float, wild: Array) -> bool:
	if not inside(at):
		return false
	var e := ends(at, facing, length)
	for place: Vector2 in wild:
		if Geometry2D.get_closest_point_to_segment(place, e[0], e[1]).distance_to(place) < APART_M:
			return false
	for item in items:
		if _apart(e[0], e[1], item["from"], item["to"]) < APART_M:
			return false
	return true


static func inside(at: Vector2) -> bool:
	var half := FieldBuilder.SIZE / 2.0 - Vector2.ONE
	return absf(at.x) <= half.x and absf(at.y) <= half.y


## The distance between two segments, either of which may be a point.
static func _apart(a: Vector2, b: Vector2, c: Vector2, d: Vector2) -> float:
	if a != b and c != d and Geometry2D.segment_intersects_segment(a, b, c, d) != null:
		return 0.0
	return minf(
		minf(Geometry2D.get_closest_point_to_segment(a, c, d).distance_to(a),
			Geometry2D.get_closest_point_to_segment(b, c, d).distance_to(b)),
		minf(Geometry2D.get_closest_point_to_segment(c, a, b).distance_to(c),
			Geometry2D.get_closest_point_to_segment(d, a, b).distance_to(d)))


## Puts down `id` (`info`: FarmCore.place_item's answer); `way` is where a decoy walks.
func add(id: String, info: Dictionary, at: Vector2, facing: Vector2, way: Vector2) -> Dictionary:
	var kind := String(info["ground"])
	var e := ends(at, facing, float(info["length"]))
	var node := _shape(id, kind, float(info["length"]))
	node.position = Vector3(at.x, 0, at.y)
	node.rotation.y = atan2(-facing.y, facing.x)
	add_child(node)
	var item := {"id": id, "index": int(info["index"]), "ground": kind, "at": at, "from": e[0], "to": e[1],
		"reach": float(info["reach"]), "hold": float(info["hold"]), "status": String(info["status"]),
		"eaten": false, "way": way, "told": {}, "node": node,
		"left": float(info["seconds"]) if int(info["seconds"]) > 0 else INF}
	items.append(item)
	return item


func remove(item: Dictionary) -> void:
	(item["node"] as Node).queue_free()
	items.erase(item)


func clear() -> void:
	for item in items:
		(item["node"] as Node).queue_free()
	items.clear()


## The time passes: what lasts so long goes, and the decoys walk, turning back at the field's edges.
func tick(delta: float) -> void:
	for item: Dictionary in items.duplicate():
		item["left"] = float(item["left"]) - delta
		if float(item["left"]) <= 0.0:
			remove(item)
		elif item["eaten"]:
			var art := (item["node"] as Node).get_node_or_null("Art") as DigimonSprite
			if art != null:  # bite by bite, down to the bone
				var gone := 1.0 - float(item["left"]) / float(item["hold"])
				art.play("anim_%d" % clampi(1 + int(gone * 3.0), 1, 3))
		elif item["ground"] == "decoy":
			var at: Vector2 = item["at"]
			var way: Vector2 = item["way"]
			var next := at + way * TOY_SPEED * delta
			var half := FieldBuilder.SIZE / 2.0 - Vector2.ONE
			if absf(next.x) > half.x:
				way.x = -signf(next.x) * absf(way.x)
			if absf(next.y) > half.y:
				way.y = -signf(next.y) * absf(way.y)
			at = (at + way * TOY_SPEED * delta).clamp(-half, half)
			item.merge({"way": way, "at": at, "from": at, "to": at}, true)
			var node: Node3D = item["node"]
			node.position = Vector3(at.x, 0.06 * absf(sin(float(item["left"]) * 9.0)), at.y)
			node.rotation.y = atan2(-way.y, way.x)


## What draws one standing at `at`: the nearest meat or decoy whose reach it is in (never with `strong`), else the light
## `called` (its index) that brought it; {} for none.
func lure(at: Vector2, called: int, strong: bool) -> Dictionary:
	var best := {}
	var nearest := INF
	for item in items:
		var d := at.distance_to(item["at"])
		if item["ground"] == "light" and item["index"] == called and best.is_empty():
			best = item
		elif not strong and LURES.has(item["ground"]) and not item["eaten"] and d <= float(item["reach"]) and d < nearest:
			best = item
			nearest = d
	return best


## The mine, trap or meat not eaten yet that one standing at `at` steps on; {} for none.
func under(at: Vector2) -> Dictionary:
	for item in items:
		if STEP_M.has(item["ground"]) and not item["eaten"] and at.distance_to(item["at"]) <= float(STEP_M[item["ground"]]):
			return item
	return {}


## The wire that stops a step from `at` to `next`; {} for none.
func wire_between(at: Vector2, next: Vector2) -> Dictionary:
	for item in items:
		if item["ground"] != "wire":
			continue
		var from: Vector2 = item["from"]
		var to: Vector2 = item["to"]
		var d := Geometry2D.get_closest_point_to_segment(next, from, to).distance_to(next)
		if Geometry2D.segment_intersects_segment(at, next, from, to) != null \
				or (d < WIRE_M and d < Geometry2D.get_closest_point_to_segment(at, from, to).distance_to(at) - 0.0001):
			return item
	return {}


## The shortest way from `at` to `goal` round every wire: the points between them, at the wires' corners; [] when nothing
## is in the way or there is no way.
func way_round(at: Vector2, goal: Vector2) -> Array[Vector2]:
	var half := FieldBuilder.SIZE / 2.0 - Vector2.ONE
	var points: Array[Vector2] = [at, goal]
	for item in items:
		if item["ground"] != "wire":
			continue
		var along: Vector2 = (item["to"] - item["from"]).normalized() * CORNER_M
		for tip: Array in [[item["from"], -along], [item["to"], along]]:
			for side: float in [-1.0, 1.0]:
				var corner: Vector2 = tip[0] + tip[1] + (along.orthogonal() * side)
				corner = corner.clamp(-half, half)
				if not in_a_wire(corner):
					points.append(corner)
	# Dijkstra over so few points: a corner or two of each wire
	var length := []
	var before := []
	var open := range(points.size())
	for k in points.size():
		length.append(0.0 if k == 0 else INF)
		before.append(-1)
	while not open.is_empty():
		var k: int = open[0]
		for other: int in open:
			if length[other] < length[k]:
				k = other
		open.erase(k)
		if k == 1 or length[k] == INF:
			break
		for other: int in open:
			var far: float = length[k] + points[k].distance_to(points[other])
			if far < length[other] and _clear(points[k], points[other]):
				length[other] = far
				before[other] = k
	var out: Array[Vector2] = []
	var k: int = before[1]
	while k > 0:
		out.push_front(points[k])
		k = before[k]
	return out


## Whether one can walk straight from `from` to `to`: no wire within WIRE_M, but for one it starts near and leaves.
func _clear(from: Vector2, to: Vector2) -> bool:
	for item in items:
		if item["ground"] != "wire":
			continue
		var apart := _apart(from, to, item["from"], item["to"])
		if apart < WIRE_M and (apart <= 0.0 or _apart(from, from, item["from"], item["to"]) > apart + 0.001):
			return false
	return true


## Whether a wild one could not stand at `at` for a wire.
func in_a_wire(at: Vector2) -> bool:
	for item in items:
		if item["ground"] == "wire" \
				and Geometry2D.get_closest_point_to_segment(at, item["from"], item["to"]).distance_to(at) < WIRE_M:
			return true
	return false


## The item's drawing in the ROM (HuntArt), else simple shapes, as for the wires. A wire lies along the node's z.
func _shape(id: String, kind: String, length: float) -> Node3D:
	var node := Node3D.new()
	var color: Color = COLORS.get(id, COLORS.get(id.trim_suffix("_a").trim_suffix("_b"), Color(0.8, 0.8, 0.8)))
	var art := HuntArt.stand(id)
	if art != null:
		art.name = "Art"
		node.add_child(art)
		if kind == "light":
			node.add_child(_lamp(color))
		return node
	match kind:
		"wire":
			for end in [-0.5, 0.5]:
				_part(node, _cylinder(0.05, 0.05, 0.7), Color(0.35, 0.28, 0.2), Vector3(0, 0.35, end * length))
			for height in [0.25, 0.55]:
				var line := BoxMesh.new()
				line.size = Vector3(0.04, 0.04, length)
				_part(node, line, color, Vector3(0, height, 0), true)
		"meat":
			var big := 1.25 if id == "large_meat" else 1.0
			_part(node, _ball(0.28 * big), COLORS.get(id, Color(0.75, 0.35, 0.22)), Vector3(0, 0.25 * big, 0))
			var bone := _part(node, _cylinder(0.06 * big, 0.06 * big, 0.9 * big), Color(0.95, 0.92, 0.85), Vector3(0, 0.25 * big, 0))
			bone.rotation.z = PI / 2.0
		"decoy":
			var body := Color(0.95, 0.6, 0.2) if id == "decoy" else Color(0.3, 0.75, 0.5)
			_part(node, _cylinder(0.18, 0.3, 0.5), body, Vector3(0, 0.25, 0))
			_part(node, _ball(0.24), body, Vector3(0, 0.65, 0))
			_part(node, _ball(0.07), Color(0.1, 0.1, 0.12), Vector3(0.2, 0.7, 0.09))
			_part(node, _ball(0.07), Color(0.1, 0.1, 0.12), Vector3(0.2, 0.7, -0.09))
		"light":
			_part(node, _cylinder(0.05, 0.08, 1.1), Color(0.3, 0.3, 0.34), Vector3(0, 0.55, 0))
			_part(node, _ball(0.2), color, Vector3(0, 1.2, 0), true)
			node.add_child(_lamp(color))
		"mine":
			var wide := 0.42 if id == "huge_mine" else 0.32
			_part(node, _cylinder(wide * 0.8, wide, 0.14), Color(0.25, 0.26, 0.3), Vector3(0, 0.07, 0))
			_part(node, _ball(0.09), Color(1.0, 0.25, 0.2), Vector3(0, 0.16, 0), true)
		"catch":
			var ring := TorusMesh.new()
			ring.inner_radius = 0.55
			ring.outer_radius = 0.7
			_part(node, ring, color, Vector3(0, 0.06, 0), true)
			_part(node, _cylinder(0.12, 0.16, 0.1), color.darkened(0.4), Vector3(0, 0.05, 0))
	return node


static func _lamp(color: Color) -> OmniLight3D:
	var lamp := OmniLight3D.new()
	lamp.light_color = color
	lamp.light_energy = 3.0
	lamp.omni_range = 7.0
	lamp.position = Vector3(0, 1.4, 0)
	return lamp


static func _cylinder(top: float, bottom: float, height: float) -> CylinderMesh:
	var mesh := CylinderMesh.new()
	mesh.top_radius = top
	mesh.bottom_radius = bottom
	mesh.height = height
	return mesh


static func _ball(radius: float) -> SphereMesh:
	var mesh := SphereMesh.new()
	mesh.radius = radius
	mesh.height = radius * 2.0
	return mesh


static func _part(node: Node3D, mesh: Mesh, color: Color, at: Vector3, glows := false) -> MeshInstance3D:
	var part := MeshInstance3D.new()
	part.mesh = mesh
	var material := StandardMaterial3D.new()
	material.albedo_color = color
	material.roughness = 0.9
	if glows:
		material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	part.material_override = material
	part.position = at
	node.add_child(part)
	return part
