## The hunt's tamer (docs/desenho-remake-caca.md, "O domador"): it looks where it goes and steps by the metre.
extends RefCounted

const Layers := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


static func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("tamer: %s" % [what])
	return ok


func test_it_looks_where_it_goes() -> bool:
	var tamer := TamerSprite.new()
	var ok := true
	for want: Array in [[Vector2(1, 0), 1, false], [Vector2(-1, 0), 1, true], [Vector2(0, 1), 0, false], [Vector2(0, -1), 2, false],
			[Vector2(1, -1).normalized(), 1, false], [Vector2(-0.3, 0.9), 0, false]]:
		tamer.look(want[0])
		ok = _check(tamer.frame_coords.y == want[1] and tamer.flip_h == want[2], [want, tamer.frame_coords, tamer.flip_h]) and ok
	tamer.free()
	return ok


func test_it_steps_as_it_walks() -> bool:
	var tamer := TamerSprite.new()
	var ok := _check(tamer.frame_coords.x == 0, "it stands")
	var seen := []
	for i in 40:
		tamer.walk(0.05)
		if seen.is_empty() or seen[-1] != tamer.frame_coords.x:
			seen.append(tamer.frame_coords.x)
	ok = _check(seen.slice(0, 5) == [1, 0, 2, 0, 1], seen) and ok
	tamer.stand()
	ok = _check(tamer.frame_coords.x == 0, "it stands again") and ok
	tamer.walk(0.05)
	ok = _check(tamer.frame_coords.x == 1, "it sets off at once") and ok
	tamer.free()
	return ok


func test_in_the_hunt() -> bool:
	var core := Layers.core_as(Files._fresh("tamer_hunt"), "koromon", 2)
	var hunt := core.begin_hunt("gate_0")
	var scene: HuntScene = load("res://scenes/hunt.tscn").instantiate()
	(Engine.get_main_loop() as SceneTree).root.add_child(scene)
	scene.start(core, hunt, {"id": "gate_0", "terrain": "Grass", "night": false, "name": "Meadow"})
	scene.wander = false
	var tamer: TamerSprite = scene.get_node("Tamer/Body")
	var image: Texture2D = tamer.texture
	var ok := _check(image != null and image.get_size() == Vector2(480, 672) and tamer.hframes == 3 and tamer.vframes == 3, "the sheet")
	scene.input_override = {"move": Vector2(0, -1)}
	scene._physics_process(1.0 / 60.0)
	ok = _check(tamer.frame_coords == Vector2i(1, 2), ["up", tamer.frame_coords]) and ok
	scene.input_override = {"move": Vector2.ZERO}
	scene._physics_process(1.0 / 60.0)
	ok = _check(tamer.frame_coords == Vector2i(0, 2), ["still", tamer.frame_coords]) and ok
	scene.input_override = {"move": Vector2(0, -1)}
	scene._physics_process(1.0 / 60.0)
	scene._scan_frames = 10
	scene._physics_process(1.0 / 60.0)
	ok = _check(tamer.frame_coords.x == 0, "it stands to scan") and ok
	core.finish_hunt(hunt, PackedInt32Array())
	scene.free()
	core.free()
	return ok
