## The seasons and the weather one sees (docs/desenho-remake-clima.md): the same day has the same weather, each season its
## own, and the farm and the hunt's field show it.
extends RefCounted

const Layers := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


static func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("weather: %s" % [what])
	return ok


func test_the_days() -> bool:
	var ok := _check(Weather.of(0, 0) == {"season": 0, "kind": ""}, "a new farm begins on a clear day")
	var kinds := [{}, {}, {}, {}]
	for year in 50:
		for day in 32:
			var w := Weather.of(year, day)
			ok = ok and w == Weather.of(year, day) and w["season"] == day / 8
			kinds[w["season"]][w["kind"]] = kinds[w["season"]].get(w["kind"], 0) + 1
	for season in 4:
		var wet := "snow" if season == 3 else "rain"
		var share: float = kinds[season].get(wet, 0) / 400.0
		var want: float = Weather.CHANCE[season]
		ok = _check(kinds[season].size() == 2 and absf(share - want) < 0.07, [season, kinds[season], want]) and ok
	return ok


func test_what_falls_where() -> bool:
	var ok := true
	for want: Array in [["Grass", "rain", "rain"], ["Forest", "snow", "snow"], ["Mine", "rain", ""], ["Factory", "snow", ""],
			["Sewer", "rain", ""], ["Ice", "rain", "snow"], ["Ice", "", ""], ["Desert", "rain", ""], ["Volcano", "snow", ""]]:
		ok = _check(Weather.on(want[0], want[1]) == want[2], want) and ok
	return ok


func test_the_light_under_the_clouds() -> bool:
	var ok := true
	for minute in [420, 720, 1080, 1290]:
		var clear := FarmSky.sky_at(minute)
		var rain := FarmSky.overcast(clear, "rain")
		ok = _check(FarmSky.overcast(clear, "") == clear, "clear") and ok
		ok = _check(rain["sun_energy"] < clear["sun_energy"] and rain["lamps_on"] == clear["lamps_on"], minute) and ok
		ok = _check((rain["sky_top"] as Color).s < (clear["sky_top"] as Color).s, "greyer") and ok
	return ok


func test_the_farm_follows_the_calendar() -> bool:
	var tree := Engine.get_main_loop() as SceneTree
	var dir := Files._fresh("weather_farm")
	Layers.core_with(dir, 1).free()
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "core"
	farm.save_dir = dir
	tree.root.add_child(farm)
	await tree.process_frame
	(farm.get_node("FarmCore") as FarmCore).paused = true
	var director: FarmDirector = farm.get_node("FarmDirector")
	var ok := true
	var looks := {}
	for day in 32:
		var s: Dictionary = director.last_snapshot.duplicate(true)
		s.merge({"minutes": day * 1440 + 720, "minute_of_day": 720, "year": 0}, true)
		director.apply_snapshot(s)
		var w := Weather.of(0, day)
		var falling: Node = farm.get_node_or_null("Falling")
		ok = _check((falling != null) == (w["kind"] != "") and (falling == null or falling.get_meta("kind") == w["kind"]),
			[day, w, falling]) and ok
		var fly: bool = w["season"] != 3 and w["kind"] == ""
		var leaves: CPUParticles3D = farm.get_node("Leaves")
		ok = _check(leaves.emitting == fly and leaves.visible == fly, [day, "leaves"]) and ok
		var ground: BaseMaterial3D = (farm.get_node("Ground") as MeshInstance3D).get_active_material(0)
		looks[ground.albedo_texture] = true
	ok = _check(looks.size() == 5, "spring, summer, autumn, winter and the snow: %d" % looks.size()) and ok
	var grass: BaseMaterial3D = load("res://art/materials/grass.tres")
	ok = _check(grass.albedo_texture == load("res://art/tiles/grass.png"), "the resource stays as it is") and ok
	farm.queue_free()
	await tree.process_frame
	return ok


## A hunt on the year's first rainy and first clear day: the rain falls round the tamer, and stays with it.
func test_the_hunt_under_the_rain() -> bool:
	var ok := true
	for kind in ["rain", ""]:
		var day := range(1, 8).filter(func(d: int) -> bool: return Weather.of(0, d)["kind"] == kind)[0] as int
		var core := Layers.core_as(Files._fresh("weather_hunt"), "koromon", 2, {'"minutes": 520': '"minutes": %d' % (day * 1440 + 540)})
		var hunt := core.begin_hunt("gate_0")
		var scene: HuntScene = load("res://scenes/hunt.tscn").instantiate()
		(Engine.get_main_loop() as SceneTree).root.add_child(scene)
		scene.start(core, hunt, {"id": "gate_0", "terrain": "Grass", "night": false, "name": "Meadow"})
		scene.set_tamer(Vector2(5, -3), Vector2(1, 0))
		var falling: Node3D = scene.find_child("Falling", true, false)
		ok = _check((falling != null) == (kind == "rain"), [day, kind, falling]) and ok
		if falling:
			ok = _check(falling.position == Vector3(5, Weather.HIGH, -3), falling.position) and ok
		core.finish_hunt(hunt, PackedInt32Array())
		scene.free()
		core.free()
	return ok


func test_the_field_in_season() -> bool:
	var ok := true
	var colours := {}
	for season in 4:
		var field := FieldBuilder.build("Forest", 7, false, {"season": season, "kind": ""})
		colours[_ground(field)] = true
		field.free()
	var snow := FieldBuilder.build("Forest", 7, false, {"season": 3, "kind": "snow"})
	var spring := FieldBuilder.build("Forest", 7, false)
	ok = _check(colours.size() == 4 and colours.has(_ground(spring)) and _ground(snow).v > _ground(spring).v, colours) and ok
	ok = _check(snow.get_node("Pieces").get_child_count() == spring.get_node("Pieces").get_child_count(), "pieces") and ok
	snow.free()
	spring.free()
	for terrain in ["Mine", "Ice", "Desert"]:
		var a := FieldBuilder.build(terrain, 7, false, {"season": 0, "kind": ""})
		var b := FieldBuilder.build(terrain, 7, false, {"season": 2, "kind": ""})
		ok = _check(_ground(a) == _ground(b), terrain) and ok
		a.free()
		b.free()
	return ok


static func _ground(field: Node3D) -> Color:
	return ((field.get_node("Ground") as MeshInstance3D).material_override as StandardMaterial3D).albedo_color
