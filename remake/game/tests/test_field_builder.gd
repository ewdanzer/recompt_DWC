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
