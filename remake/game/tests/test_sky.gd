extends RefCounted
## FarmSky: sun, moon and ambient light from the game's clock (docs/plano-remake-hd2d.md, Task 12).

# The plan's key points: minute -> sun elevation (degrees), colour, energy.
const KEYS := {
	420: [10.0, Color(1.0, 0.8, 0.6), 0.6],   # 07:00, warm
	720: [60.0, Color(1.0, 1.0, 1.0), 1.0],   # 12:00, white
	1080: [8.0, Color(1.0, 0.55, 0.3), 0.5],  # 18:00, orange
	1200: [35.0, Color(0.6, 0.7, 1.0), 0.25], # 20:00, the moon, bluish
}


func test_key_points_are_exact() -> bool:
	var ok := true
	for minute in KEYS:
		var s := FarmSky.sky_at(minute)
		var key: Array = KEYS[minute]
		var good: bool = (is_equal_approx(s["sun_elevation"], key[0]) and s["sun_color"].is_equal_approx(key[1])
				and is_equal_approx(s["sun_energy"], key[2]))
		if not good:
			print("sky at %d: %s" % [minute, s])
		ok = ok and good
	for k in ["sun_azimuth", "ambient_color", "ambient_energy", "lamps_on"]:
		ok = ok and FarmSky.sky_at(720).has(k)
	return ok


func test_energy_changes_slowly() -> bool:
	var last: float = FarmSky.sky_at(420)["sun_energy"]
	for minute in range(421, 1321):
		var energy: float = FarmSky.sky_at(minute)["sun_energy"]
		if absf(energy - last) > 0.01:
			print("sky: energy jumps %.3f at minute %d" % [energy - last, minute])
			return false
		last = energy
	return true


func test_night_before_seven_and_lamps_at_seven_pm() -> bool:
	var ok := FarmSky.sky_at(300) == FarmSky.sky_at(1320) and FarmSky.sky_at(0) == FarmSky.sky_at(1320)
	ok = ok and not FarmSky.sky_at(1139)["lamps_on"] and FarmSky.sky_at(1140)["lamps_on"]
	ok = ok and FarmSky.sky_at(300)["lamps_on"] and not FarmSky.sky_at(420)["lamps_on"]
	return ok


func test_scene_light_follows_the_clock() -> bool:
	var tree := Engine.get_main_loop() as SceneTree
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.get_node("OracleBridge").dwc_native_path = "/nonexistent/dwc-native"
	tree.root.add_child(farm)
	await tree.process_frame
	var director: FarmDirector = farm.get_node("FarmDirector")
	var sun: DirectionalLight3D = farm.get_node("Sun")
	director.force_minute = 1080
	var dusk := sun.light_energy
	var lamps_at_dusk: bool = farm.get_node("Lamps").visible
	director.force_minute = 1290
	var ok := is_equal_approx(dusk, 0.5) and is_equal_approx(sun.light_energy, 0.25)
	ok = ok and not lamps_at_dusk and farm.get_node("Lamps").visible
	ok = ok and sun.shadow_enabled and sun.directional_shadow_mode == DirectionalLight3D.SHADOW_PARALLEL_2_SPLITS
	farm.free()
	return ok
