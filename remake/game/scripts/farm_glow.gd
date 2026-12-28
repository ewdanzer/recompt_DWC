class_name FarmGlow
extends Node3D
## The light over a Digimon that changes form (docs/desenho-remake-fazenda.md, "A luz de quem muda de forma"): a column
## that hides the change and thins out, and sparks that rise. FarmDirector tells who; while `waiting` (a menu is over the
## farm) it holds them. One light comes and goes once: nothing blinks.

const SECONDS := 1.8
const SIDES := 24
const SPARKS := 18
const BRIGHT := 0.85  ## more than this and the environment's glow turns it all white
const COLORS := {"evolved": Color(1.0, 0.78, 0.25), "hatched": Color(0.4, 0.72, 1.0)}

var waiting := false
var director: FarmDirector
var _next := {}  ## index in the farm -> kind, of those yet to be lit
var _lit := {}  ## index -> {"node", "done"}


## Lights farm.digimon[index] from the next advance on; `kind` is one of COLORS.
func start(index: int, kind: String) -> void:
	_next[index] = kind


## farm.digimon[index] is gone: the places after it are one less.
func left(index: int) -> void:
	if _lit.has(index):
		_put_out(index)
	_next.erase(index)
	for of: Dictionary in [_next, _lit]:
		var old := of.duplicate()
		of.clear()
		for i: int in old:
			of[i - 1 if i > index else i] = old[i]


## index -> how far its light is, 0 to 1.
func shown() -> Dictionary:
	var out := {}
	for index: int in _lit:
		out[index] = _lit[index]["done"]
	return out


func _process(delta: float) -> void:
	if not _lit.is_empty() or not _next.is_empty():
		advance(delta)


func advance(delta: float) -> void:
	var sprites := director.pen_sprites() if director else ([] as Array[DigimonSprite])
	if not waiting:
		for index: int in _lit.keys():
			if not _held(_lit[index], sprites, index):
				_lit[index]["done"] += delta / SECONDS
			if _lit[index]["done"] >= 1.0:
				_put_out(index)
		for index: int in _next:
			if _lit.has(index):
				_put_out(index)
			if index >= 0 and index < sprites.size() and sprites[index].visible:
				_light_up(index, _next[index], sprites[index])
		_next.clear()
	for index: int in _lit.keys():
		if index < sprites.size():
			_show(_lit[index]["node"], _lit[index]["done"], sprites[index].position)
		else:
			_put_out(index)


func _light_up(index: int, kind: String, sprite: DigimonSprite) -> void:
	var node := _column(_size(sprite), COLORS[kind])
	add_child(node)
	_lit[index] = {"node": node, "done": 0.0, "kind": kind, "early": director.extracting()}


## A form never seen here is drawn as a silhouette until its art is extracted: the light stays full until then, and gets
## the size of what came.
func _held(light: Dictionary, sprites: Array[DigimonSprite], index: int) -> bool:
	if not light["early"]:
		return false
	if director.extracting():
		return true
	if index < sprites.size():
		_put_out(index)
		_light_up(index, light["kind"], sprites[index])
	return false


func _put_out(index: int) -> void:
	var node: Node = _lit[index]["node"]
	remove_child(node)
	node.queue_free()
	_lit.erase(index)


## Full at first, over the change; then narrower and fainter while the sparks go up.
static func _show(node: Node3D, done: float, at: Vector3) -> void:
	node.position = at
	var left := 1.0 - smoothstep(0.15, 1.0, done)
	var beam: MeshInstance3D = node.get_child(0)
	beam.scale = Vector3(0.35 + 0.65 * left, 1.0, 0.35 + 0.65 * left)
	(beam.material_override as StandardMaterial3D).albedo_color.a = left
	var sparks: MeshInstance3D = node.get_child(1)
	sparks.position.y = 1.4 * done
	(sparks.material_override as StandardMaterial3D).albedo_color.a = 1.0 - done * done


## [half the width, the height] of `sprite` in metres.
static func _size(sprite: DigimonSprite) -> Vector2:
	var texture := sprite.sprite_frames.get_frame_texture(sprite.animation, sprite.frame) if sprite.sprite_frames else null
	var size := texture.get_size() * sprite.pixel_size if texture else Vector2.ONE
	return Vector2(clampf(size.x * 0.5, 0.5, 1.6), clampf(size.y, 1.0, 3.5))


static func _column(size: Vector2, colour: Color) -> Node3D:
	var node := Node3D.new()
	var beam := SurfaceTool.new()
	beam.begin(Mesh.PRIMITIVE_TRIANGLES)
	var high := size.y * 1.8
	for ring: Array in [[0.5, Color(colour.lerp(Color.WHITE, 0.55), 0.9)], [1.0, Color(colour, 0.6)]]:  # a paler core in the light
		for i in SIDES:
			var a := Vector3(cos(TAU * i / SIDES), 0, sin(TAU * i / SIDES)) * size.x * float(ring[0])
			var b := Vector3(cos(TAU * (i + 1) / SIDES), 0, sin(TAU * (i + 1) / SIDES)) * size.x * float(ring[0])
			var top := Vector3(0, high, 0)
			for corner: Array in [[a, 1], [b, 1], [b + top, 0], [a, 1], [b + top, 0], [a + top, 0]]:
				beam.set_color(Color(ring[1], (ring[1] as Color).a * int(corner[1])))
				beam.add_vertex(corner[0])
	node.add_child(_light(beam))
	var sparks := SurfaceTool.new()
	sparks.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in SPARKS:
		var turn := TAU * i * 0.618
		var at := Vector3(cos(turn), 0, sin(turn)) * size.x * (0.5 + 0.6 * fposmod(i * 0.37, 1.0))
		at.y = size.y * fposmod(i * 0.53, 1.0)
		var half := 0.03 + 0.03 * fposmod(i * 0.71, 1.0)
		for corner: Vector2 in [Vector2(-1, 0), Vector2(0, -1), Vector2(1, 0), Vector2(-1, 0), Vector2(1, 0), Vector2(0, 1)]:
			sparks.set_color(colour.lerp(Color.WHITE, 0.4))
			sparks.add_vertex(at + Vector3(corner.x, corner.y, 0) * half)
	node.add_child(_light(sparks))
	return node


static func _light(surface: SurfaceTool) -> MeshInstance3D:
	var paint := StandardMaterial3D.new()
	paint.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	# With the opaque things: post_fx.tscn draws the screen again from those, over whatever is blended.
	paint.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_HASH
	paint.albedo_color = Color(BRIGHT, BRIGHT, BRIGHT)
	paint.cull_mode = BaseMaterial3D.CULL_DISABLED
	paint.vertex_color_use_as_albedo = true
	paint.vertex_color_is_srgb = true
	var out := MeshInstance3D.new()
	out.mesh = surface.commit()
	out.material_override = paint
	out.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return out
