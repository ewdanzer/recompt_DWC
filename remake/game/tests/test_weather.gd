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
	var ok := _check(Weather.of(0, 0) == {"season": 0, "kind": "", "lies": 0}, "a new farm begins on a clear day")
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


## It grows on the days it snows, melts on the others, a step a day, and is gone from the spring's third day on.
func test_the_snow_gathers_and_melts() -> bool:
	var ok := _check(Weather.lying({"season": 3, "kind": "snow"}) == Weather.DEEP and Weather.lying({"season": 3, "kind": ""}) == 0,
		"a weather that does not say")
	var seen := {}
	for year in 30:
		for day in range(23, 40):  # the winter, and the next spring
			var w := Weather.of(year + day / 32, day % 32)
			var before := Weather.of(year + (day - 1) / 32, (day - 1) % 32)
			var want: int = mini(Weather.DEEP, before["lies"] + 2) if w["kind"] == "snow" else maxi(0, before["lies"] - 1)
			ok = ok and w["lies"] == want and (day < 35 or w["lies"] == 0)
			seen[w["lies"]] = true
	ok = _check(ok and seen.size() == Weather.DEEP + 1, seen)
	var grass := Color(0.3, 0.6, 0.2)
	for step in Weather.DEEP:
		ok = _check(Weather.under_snow(grass, step + 1).b > Weather.under_snow(grass, step).b, step) and ok
	ok = _check(Weather.at("Mine", {"season": 3, "kind": "", "lies": 2})["lies"] == 0
		and Weather.at("Grass", {"season": 3, "kind": "", "lies": 2})["lies"] == 2, "nor under a roof") and ok
	return ok


## Thin snow lies in patches over the season's grass, more of them the more there is.
func test_the_patches() -> bool:
	var tile: Texture2D = load("res://art/tiles/grass.png")
	var ok := true
	for lies in [1, 2]:
		var material := StandardMaterial3D.new()
		material.albedo_texture = tile
		material.uv1_scale = Vector3(32, 16, 1)
		Weather.dress(material, {"season": 0, "kind": "", "lies": lies})
		var image := material.albedo_texture.get_image()
		var white := 0
		for y in range(0, 512, 4):
			for x in range(0, 512, 4):
				white += 1 if image.get_pixel(x, y).b > 0.75 else 0
		ok = _check(image.get_size() == Vector2i(512, 512) and material.uv1_scale == Vector3(2, 1, 1), "16 tiles wide") and ok
		ok = _check(absf(white / 16384.0 - Weather.PATCHES[lies]) < 0.03, [lies, white / 16384.0]) and ok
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
	var want := {}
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
		want[[w["season"], w["lies"]]] = true
		ok = _check((farm.get_node("Plots") as FarmPlots).snow == w["lies"], [day, "cages"]) and ok
		var roof: BaseMaterial3D = (farm.get_node("Barn/Roof") as MeshInstance3D).get_active_material(0)
		ok = _check((roof.albedo_texture == load("res://art/tiles/roof.png")) == (w["lies"] == 0), [day, "roof"]) and ok
	ok = _check(looks.size() == want.size() and want.size() > 4, "one for each season and snow: %s" % [want]) and ok
	var grass: BaseMaterial3D = load("res://art/materials/grass.tres")
	ok = _check(grass.albedo_texture == load("res://art/tiles/grass.png"), "the resource stays as it is") and ok
	farm.queue_free()
	await tree.process_frame
	return ok


## A hunt on the year's first rainy and first clear day: the rain falls round the tamer, and stays with it.
## The rain is heard where it is seen: the farm stays in the tree, hidden, during a hunt or a battle.
func test_the_rain_is_heard() -> bool:
	var tree := Engine.get_main_loop() as SceneTree
	var place := Node3D.new()
	tree.root.add_child(place)
	Weather.fall(place, "snow")
	var ok := _check(place.find_children("*", "AudioStreamPlayer", true, false).is_empty(), "the snow is silent")
	Weather.fall(place, "rain")
	var sounds := place.find_children("*", "AudioStreamPlayer", true, false)
	ok = _check(sounds.size() == 1, sounds) and ok
	var rain: AudioStreamPlayer = sounds[0]
	var stream: AudioStreamWAV = rain.stream
	ok = _check(rain.bus == "Effects" and rain.playing and rain.volume_linear == 0.0, "it begins silent") and ok
	ok = _check(stream.loop_mode == AudioStreamWAV.LOOP_FORWARD and stream.loop_end * 2 == stream.data.size(), "it goes round") and ok
	var top := 0
	var most := 0  # between two samples, the end and the beginning apart
	for i in stream.loop_end:
		top = maxi(top, absi(stream.data.decode_s16(i * 2)))
		if i > 0:
			most = maxi(most, absi(stream.data.decode_s16(i * 2) - stream.data.decode_s16(i * 2 - 2)))
	ok = _check(top > 3000 and top < 32767, "neither silent nor cut: %d" % top) and ok
	ok = _check(absi(stream.data.decode_s16(0) - stream.data.decode_s16(stream.data.size() - 2)) <= most, "no click") and ok
	rain._process(10.0)
	ok = _check(is_equal_approx(rain.volume_linear, RainSound.LOUD), "it is heard") and ok
	place.visible = false
	rain._process(RainSound.FADE / 2.0)
	ok = _check(rain.volume_linear > 0.0 and rain.volume_linear < RainSound.LOUD, "it fades") and ok
	rain._process(RainSound.FADE)
	ok = _check(rain.volume_linear == 0.0, "hidden, it is not") and ok
	place.free()
	return ok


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
			scene.wander = false
			var wild := scene.wild_sprites()
			for i in wild.size():
				wild[i].position = Vector3(6.5, 0, -3) if i == 0 else Vector3(-20, 0, -14 + i)
			for act in [false, true]:
				scene.input_override = {"act": act}
				scene._physics_process(1.0 / 60.0)
			ok = _check(scene.fight_scene() != null and scene.fight_scene().get_node_or_null("Falling") != null, "the fight") and ok
			var ground: Node = scene.fight_scene().get_node_or_null("Field")
			ok = _check(ground != null and ground.get_meta("theme") == "meadow", "the gate's ground") and ok
			ok = _check(not falling.is_visible_in_tree(), "one rain at a time") and ok
		core.finish_hunt(hunt, PackedInt32Array())
		scene.free()
		core.free()
	return ok


## Snow lies on the cages too, but for the warm ones, and is gone with it.
func test_the_cages_under_the_snow() -> bool:
	var plots := FarmPlots.new()
	plots.apply([{"id": "waiting_room", "name": "a", "cells": 4}, {"id": "mini_volcano", "name": "b", "cells": 1}])
	var room := plots.ground_color("waiting_room")
	var volcano := plots.ground_color("mini_volcano")
	plots.snow = 1
	var thin := plots.ground_color("waiting_room").v
	plots.snow = Weather.DEEP
	var ok := _check(plots.ground_color("waiting_room").v > room.v and plots.ground_color("mini_volcano") == volcano, "snow")
	ok = _check(thin > room.v and thin < plots.ground_color("waiting_room").v, "thin snow") and ok
	plots.apply([{"id": "waiting_room", "name": "a", "cells": 4}])
	ok = _check(plots.ground_color("waiting_room").v > room.v, "a new cage in the snow") and ok
	plots.snow = 0
	ok = _check(plots.ground_color("waiting_room") == room, "melted") and ok
	plots.free()
	return ok


## A battle has the weather it is told, and leaves the scene's own look as it is for the next.
func test_a_battle_in_the_weather() -> bool:
	var ok := true
	var suns := []
	for weather: Dictionary in [{"season": 0, "kind": ""}, {"season": 2, "kind": "rain"}, {"season": 3, "kind": "snow"}, {"season": 0, "kind": ""}]:
		var scene: BattleScene = load("res://scenes/battle.tscn").instantiate()
		(Engine.get_main_loop() as SceneTree).root.add_child(scene)
		scene.show_weather(weather)
		var falling := scene.get_node_or_null("Falling")
		ok = _check((falling != null) == (weather["kind"] != "") and (falling == null or falling.get_meta("kind") == weather["kind"]),
			[weather, falling]) and ok
		var grass: StandardMaterial3D = (scene.get_node("Ground") as MeshInstance3D).get_active_material(0)
		ok = _check((grass.albedo_texture == load("res://art/tiles/grass.png")) == (weather["season"] == 0), [weather, "grass"]) and ok
		var sky: ProceduralSkyMaterial = (scene.get_node("Camera") as Camera3D).environment.sky.sky_material
		suns.append([(scene.get_node("Sun") as DirectionalLight3D).light_energy, sky.sky_top_color])
		scene.free()
	ok = _check(suns[0] == suns[3] and suns[1][0] < suns[0][0] and suns[2][0] < suns[0][0] and suns[1][1] != suns[0][1], suns) and ok
	return ok


## The farm and the hunt tell a battle the weather of the day: here, the year's first rain.
func test_the_battles_of_a_rainy_day() -> bool:
	var tree := Engine.get_main_loop() as SceneTree
	var day := range(1, 8).filter(func(d: int) -> bool: return Weather.of(0, d)["kind"] == "rain")[0] as int
	var dir := Files._fresh("weather_battles")
	Layers.core_with(dir, 1, {'"minutes": 520': '"minutes": %d' % (day * 1440 + 600)}).free()
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	var core: FarmCore = farm.get_node("FarmCore")
	core.species_json = dir.path_join("layers/species.json")
	core.set_growth_json(dir.path_join("layers/evolutions.json"), dir.path_join("layers/facilities.json"),
		dir.path_join("layers/rules.json"))
	farm.source = "core"
	farm.save_dir = dir
	tree.root.add_child(farm)
	await tree.process_frame
	core.paused = true
	var ok := _check(farm.get_node_or_null("Falling") != null, "the farm")
	var battle := BattleCore.new()
	farm._on_battle_started(battle, {})
	ok = _check(farm.battle_scene.get_node_or_null("Falling") != null, "a battle") and ok
	farm._on_battle_finished({})
	battle = BattleCore.new()
	farm._on_replay_started(battle)
	ok = _check(farm.battle_scene.get_node_or_null("Falling") != null, "a replay") and ok
	farm._on_battle_finished({})
	farm.queue_free()
	await tree.process_frame
	return ok


## What a hunt's fight is under: what falls on its field.
func test_a_fight_in_the_hunt() -> bool:
	var ok := true
	for want: Array in [["Grass", {"season": 2, "kind": "rain", "lies": 0}], ["Mine", {"season": 0, "kind": "", "lies": 0}], ["Ice", {"season": 0, "kind": "snow", "lies": 2}]]:
		var got := Weather.at(want[0], {"season": 2, "kind": "rain"})
		ok = _check(got == want[1], [want, got]) and ok
	return ok


## A hunt's fight is on the gate's own ground, with nothing standing on the arena nor between it and the camera.
func test_the_ground_of_a_hunts_fight() -> bool:
	var ok := true
	for terrain in ["Grass", "Forest", "Damp", "Seaside", "Canyon", "Mine", "Ice", "Volcano"]:
		var night: bool = terrain == "Mine"
		var fight: BattleScene = load("res://scenes/battle.tscn").instantiate()
		(Engine.get_main_loop() as SceneTree).root.add_child(fight)
		fight.show_field(terrain, 7, night, {"season": 2, "kind": "rain"})
		var field: Node3D = fight.get_node_or_null("Field")
		var theme := FieldBuilder.theme_of(terrain)
		ok = _check(field != null and field.get_meta("theme") == theme and field.get_meta("night") == night, terrain) and ok
		ok = _check(not fight.get_node("Ground").visible and not fight.get_node("Sun").visible, "one ground, one sun") and ok
		var pieces := field.get_node("Pieces").get_children()
		for piece: Node3D in pieces:
			var at := piece.position
			ok = _check(at.z < -4.0 or (absf(at.x) > 6.0 and at.z < 2.8), [terrain, piece.name, at]) and ok
		var seen := pieces.filter(func(p: Node3D) -> bool: return absf(p.position.x) < 6.5 and p.position.z > -10.0)
		ok = _check(seen.size() >= 4, [terrain, "behind the arena", seen.size()]) and ok
		var sun: DirectionalLight3D = field.get_node("Light")
		ok = _check(sun.light_energy >= 0.6 and -sun.global_basis.z.z < 0.0, [terrain, "the fighters are lit from the front"]) and ok
		var falls: String = Weather.at(terrain, {"season": 2, "kind": "rain"})["kind"]
		ok = _check((fight.get_node_or_null("Falling") != null) == (falls != ""), [terrain, falls]) and ok
		var sky: ProceduralSkyMaterial = (fight.get_node("Camera") as Camera3D).environment.sky.sky_material
		var want: ProceduralSkyMaterial = FieldBuilder.environment(theme, night, falls).sky.sky_material
		ok = _check(sky.sky_top_color == want.sky_top_color, [terrain, "the sky"]) and ok
		fight.free()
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


## The colour one sees on the ground, on the average.
static func _ground(field: Node3D) -> Color:
	var material: StandardMaterial3D = (field.get_node("Ground") as MeshInstance3D).material_override
	return Weather.mean(material.albedo_texture) * material.albedo_color
