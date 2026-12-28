extends RefCounted
## FieldBuilder: the hunt's field, 48 x 32 m, built from the gate's terrain and a seed (docs/plano-remake-caca.md,
## task 12).

const TERRAINS := ["Grass", "Savanna", "Oasis", "Forest", "Jungle", "Damp", "Sewer", "Seaside", "Canyon", "Crag",
		"Mine", "Factory", "Ice", "Volcano", "Desert", "Ruins"]


func _places(field: Node3D) -> Array:
	var out := []
	for piece: Node3D in field.get_node("Pieces").get_children():
		out.append(piece.position)
	return out


func test_field_themes() -> bool:
	var themes := {}
	for t: String in TERRAINS:
		themes[FieldBuilder.theme_of(t)] = true
	var ok := themes.size() == 8
	for theme: String in themes:
		ok = ok and FieldBuilder.THEMES.has(theme)
	ok = ok and FieldBuilder.theme_of("Grass") == "meadow" and FieldBuilder.theme_of("Factory") == "mine"
	ok = ok and FieldBuilder.theme_of("Ruins") == "heat" and FieldBuilder.theme_of("Nowhere") == "meadow"
	var a := FieldBuilder.build("Forest", 7, false)
	var b := FieldBuilder.build("Forest", 7, true)
	var c := FieldBuilder.build("Forest", 8, false)
	ok = ok and _places(a) == _places(b) and not _places(a).is_empty() and _places(a) != _places(c)
	ok = ok and a.get_meta("theme") == "forest" and not a.get_meta("night") and b.get_meta("night")
	for place: Vector3 in _places(a):
		ok = ok and absf(place.x) <= FieldBuilder.SIZE.x / 2.0 and absf(place.z) <= FieldBuilder.SIZE.y / 2.0
		ok = ok and Vector2(place.x, place.z).length() >= FieldBuilder.CLEAR_RADIUS
	var light: DirectionalLight3D = a.get_node("Light")
	ok = ok and light.light_energy > (b.get_node("Light") as DirectionalLight3D).light_energy
	for field in [a, b, c]:
		field.free()
	return ok


## Each theme's ground is a tile in its colour, laid from the field's middle, so that the plane beyond the edge and a
## fight's arena go on from it; the leaves and the rocks have theirs.
func test_the_ground_has_a_tile() -> bool:
	var ok := true
	for terrain: String in FieldBuilder.TERRAINS:
		var field := FieldBuilder.build(terrain, 7, false)
		var area: MeshInstance3D = field.get_node("Area")
		var ground: MeshInstance3D = field.get_node("Ground")
		var material: StandardMaterial3D = area.material_override
		var want: Color = (FieldBuilder.THEMES[FieldBuilder.theme_of(terrain)]["ground"] as Color).lightened(0.08)
		var mean := Weather.mean(material.albedo_texture)
		if absf(mean.r - want.r) + absf(mean.g - want.g) + absf(mean.b - want.b) > 0.06:
			push_error("field: %s: %s, not %s" % [terrain, mean, want])
			ok = false
		for node in [area, ground]:
			var m: StandardMaterial3D = node.material_override
			var size: Vector2 = (node.mesh as PlaneMesh).size
			var middle := Vector2(0.5, 0.5) * Vector2(m.uv1_scale.x, m.uv1_scale.y) + Vector2(m.uv1_offset.x, m.uv1_offset.y)
			ok = ok and middle.is_zero_approx() and is_equal_approx(m.uv1_scale.x / size.x, m.uv1_scale.y / size.y)
		for piece in field.get_node("Pieces").get_children():
			var top: MeshInstance3D = piece.get_child(-1)
			var has: bool = (top.material_override as StandardMaterial3D).albedo_texture != null
			ok = ok and has == (piece.get_meta("kind") in ["tree", "bush", "rock", "pillar"])
		field.free()
	return ok
