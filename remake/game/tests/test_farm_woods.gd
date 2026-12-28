extends RefCounted
## The trees round the farm (docs/desenho-remake-fazenda.md, "O entorno"): outside the fence, none before the camera, the
## same each time, and in the season's colours.


func test_they_stand_outside_the_fence() -> bool:
	var woods := FarmWoods.new()
	var again := FarmWoods.new()
	var ok: bool = woods.get_child_count() == FarmWoods.PIECES and again.get_child_count() == FarmWoods.PIECES
	var kinds := {}
	for i in woods.get_child_count():
		var piece: Node3D = woods.get_child(i)
		var at := piece.position
		kinds[piece.get_meta("kind")] = true
		ok = ok and not Rect2(-13.0, -9.0, 26.0, 40.0).has_point(Vector2(at.x, at.z))  # the 24 x 16 m fence, and a crown
		ok = ok and at.z <= FarmWoods.FRONT and at == (again.get_child(i) as Node3D).position
	ok = ok and kinds.size() == 3
	woods.free()
	again.free()
	return ok


func test_the_season_colours_them() -> bool:
	var woods := FarmWoods.new()
	var seen := []
	for look: Array in [[0, 0], [2, 0], [3, 0], [3, 3]]:
		woods.dress({"season": look[0], "kind": "", "lies": look[1]})
		seen.append(woods.leaves())
	var ok := true
	for i in seen.size():
		for j in i:
			ok = ok and not (seen[i] as Color).is_equal_approx(seen[j])
	ok = ok and (seen[3] as Color).get_luminance() > (seen[2] as Color).get_luminance()  # the snow on them
	woods.free()
	return ok
