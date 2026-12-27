extends RefCounted
## FarmDirector: the farm follows the snapshots of the recompiled game (OracleBridge).

const BOTAMON := {"minute_of_day": 530, "minutes": 530, "scene": 3,
		"digimon": [{"species": 14, "name": "BOTAMON", "sprite_base": "m007_botamon", "stage": 1}]}


func _repo() -> String:
	return ProjectSettings.globalize_path("res://").path_join("../..").simplify_path()


func _director() -> FarmDirector:
	var director := FarmDirector.new()
	director.digimon = DigimonSprite.new()
	director.add_child(director.digimon)
	return director


func test_snapshot_sets_species_and_time() -> Variant:
	if not RomCache.can_extract():
		return "skip: " + RomCache.last_error
	var director := _director()
	var minutes := []
	director.time_changed.connect(func(m: int) -> void: minutes.append(m))
	director.apply_snapshot(BOTAMON)
	var ok := director.current_species == "m007_botamon" and minutes == [530] and director.digimon.visible
	ok = ok and director.digimon.sprite_frames != null and director.digimon.is_playing()
	director.free()
	return ok


func test_empty_farm_hides_the_sprite() -> bool:
	var director := _director()
	director.apply_snapshot({"minute_of_day": 600, "minutes": 600, "digimon": []})
	var ok := not director.digimon.visible and director.current_species == ""
	director.free()
	return ok


func test_force_minute_wins_over_the_game() -> bool:
	var director := _director()
	var minutes := []
	director.time_changed.connect(func(m: int) -> void: minutes.append(m))
	director.force_minute = 1200
	director.apply_snapshot({"minute_of_day": 600, "minutes": 600, "digimon": []})
	var ok: bool = not minutes.is_empty() and minutes.back() == 1200 and not minutes.has(600)
	director.free()
	return ok


func test_scene_opens_and_shows_the_bridge_error() -> bool:
	var tree := Engine.get_main_loop() as SceneTree
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "oracle"
	farm.get_node("OracleBridge").dwc_native_path = "/nonexistent/dwc-native"
	tree.root.add_child(farm)
	await tree.process_frame  # the runner starts before the root joins the tree: _ready comes with the first frame
	var label: Label = farm.get_node("Hud/Status")
	var ok := label.visible and label.text.contains("/nonexistent/dwc-native")
	if not ok:
		print("farm status: visible %s, text %s" % [label.visible, label.text])
	farm.free()
	return ok


func test_live_species_within_10_seconds() -> Variant:
	for file in ["build/dev/dwc-native", "rom/YDIE.nds", "build/dev/remake/slice.sav"]:
		if not FileAccess.file_exists(_repo().path_join(file)):
			return "skip: missing " + file
	if not RomCache.can_extract():
		return "skip: " + RomCache.last_error
	var tree := Engine.get_main_loop() as SceneTree
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	tree.root.add_child(farm)
	var director: FarmDirector = farm.get_node("FarmDirector")
	var end := Time.get_ticks_msec() + 10000
	while Time.get_ticks_msec() < end and director.current_species != "m007_botamon":
		await tree.process_frame
	var species := director.current_species
	farm.free()
	print("farm director: species %s" % species)
	return species == "m007_botamon"


## Without --oracle the farm runs on the remake's core: no dwc-native, the Botamon, and a clock that moves.
func test_farm_runs_on_the_core_without_the_game() -> bool:
	var tree := Engine.get_main_loop() as SceneTree
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.get_node("OracleBridge").dwc_native_path = "/nonexistent/dwc-native"  # its error would show if it started
	tree.root.add_child(farm)
	await tree.process_frame
	var director: FarmDirector = farm.get_node("FarmDirector")
	var core: FarmCore = farm.get_node("FarmCore")
	var bridge: OracleBridge = farm.get_node("OracleBridge")
	var before := int(director.last_snapshot.get("minutes", -1))
	var ok: bool = before >= 520 and before < 560 and director.last_snapshot.get("frame", 0) == -1
	core.advance(2.0)
	var moved := int(director.last_snapshot.get("minutes", 0)) - before
	ok = ok and (moved == 9 or moved == 10)
	ok = ok and bridge.last_error() == "" and bridge.snapshot().is_empty()
	var status: Label = farm.get_node("Hud/Status")  # nothing but the first letter's line, with the ROM's letters
	ok = ok and (not status.visible or status.text == director.tr("NOTICE_LETTER_FROM") % core.mail()[0]["sender"])
	if RomCache.can_extract():
		ok = ok and director.current_species == "m007_botamon" and (farm.get_node("Digimon") as Node3D).visible
	if not ok:
		print("farm on the core: before %d, moved %d, bridge error '%s', species '%s'" % [before, moved,
				bridge.last_error(), director.current_species])
	farm.free()
	return ok


func test_day_started_shows_the_day() -> bool:
	TranslationServer.set_locale("pt")
	var tree := Engine.get_main_loop() as SceneTree
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	tree.root.add_child(farm)
	await tree.process_frame
	var core: FarmCore = farm.get_node("FarmCore")
	var day: Label = farm.get_node("Hud/Day")
	var ok := not day.visible
	core.paused = false
	for i in 14:
		core.advance(12.5)  # 60 minutes each: 22:00 passes
	ok = ok and day.visible and day.text == "Dia 2"
	if not ok:
		print("day banner: visible %s, text '%s', farm %s" % [day.visible, day.text, core.snapshot()])
	farm.free()
	return ok


## A letter comes in the same step as an egg's hatching (the day's start): both lines are read, one letter's at a time.
func test_a_letter_keeps_the_other_notice() -> bool:
	TranslationServer.set_locale("pt")
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	(Engine.get_main_loop() as SceneTree).root.add_child(farm)
	await (Engine.get_main_loop() as SceneTree).process_frame
	var core: FarmCore = farm.get_node("FarmCore")
	var label: Label = farm.get_node("Hud/Status")
	core.hatched.emit(0, "koromon")
	var hatched := label.text
	core.letter.emit("Ann")
	var ok := not hatched.is_empty() and label.text == hatched + "\nCarta de Ann"
	core.letter.emit("Ben")
	ok = ok and label.text == hatched + "\nCarta de Ben"
	core.hatched.emit(0, "koromon")
	ok = ok and label.text == hatched
	if not ok:
		print("letter notice: '%s'" % label.text)
	farm.free()
	return ok


## The days counter of the original does not go up at the end of a season's last day; the banner and the sheet count
## every day (from the minutes): the 8th night (the end of the season's last day) shows "Day 9".
func test_day_counts_the_season_end() -> bool:
	TranslationServer.set_locale("en")
	var tree := Engine.get_main_loop() as SceneTree
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "offline"
	tree.root.add_child(farm)
	await tree.process_frame
	var core: FarmCore = farm.get_node("FarmCore")
	var day: Label = farm.get_node("Hud/Day")
	core.paused = false
	core.minutes_per_second = 60.0
	while int(core.snapshot()["minutes"]) < 8 * 1440:
		core.advance(1.0)  # 60 minutes each
	var banner := day.text
	farm.open_status()
	var sheet: StatusMenu = farm.get_node("Hud/StatusMenu")
	var clock := String(sheet.shown().get("clock", ""))
	var ok := banner == "Day 9" and clock.begins_with("Day 9,")
	if not ok:
		print("season end: banner '%s', sheet '%s', farm %s" % [banner, clock, core.snapshot()])
	farm.free()
	return ok


const Growth := preload("res://tests/growth_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


## A director without a sprite, with a status line, on a core made from the growth fixture (layers set before
## connect_core, which keeps them).
func _noticing(dir: String, deadline := 1440) -> Array:
	var director := FarmDirector.new()
	director.status_label = Label.new()
	director.add_child(director.status_label)
	var core := Growth.core(dir, deadline)
	director.connect_core(core)
	return [director, core]


func test_evolution_is_told_and_the_sprite_swaps() -> bool:
	TranslationServer.set_locale("pt")
	var pair := _noticing("user://test_director_evolved", 30)
	var director: FarmDirector = pair[0]
	var core: FarmCore = pair[1]
	var ok: bool = core.snapshot()["digimon"][0]["species"] == "botamon"
	for i in 20:
		core.advance(12.5)
	ok = ok and director.status_label.text == "Botamon evoluiu para Koromon!"
	ok = ok and director.last_snapshot["digimon"][0]["species"] == "koromon"
	TranslationServer.set_locale("en")
	core.lost.emit(0, "digitama", false)
	ok = ok and director.status_label.text == "Koromon went back to an egg"
	core.blocked.emit(0, "numemon")
	ok = ok and director.status_label.text == "The farm is full: Koromon cannot become Numemon"
	if not ok:
		print("notices: %s; farm %s" % [director.status_label.text, core.snapshot()["digimon"]])
	TranslationServer.set_locale("pt")
	director.free()
	core.free()
	return ok


func test_egg_stands_still() -> bool:
	var director := _director()
	director.current_species = "silhouette:digitama"
	director.last_snapshot = {"digimon": [{"species": "digitama", "stage": 0, "is_egg": true}]}
	var before := director.digimon.position
	for i in 30:
		director._process(0.5)
	var ok := director.digimon.position == before
	director.last_snapshot = {"digimon": [{"species": "botamon", "stage": 1, "is_egg": false}]}
	for i in 30:
		director._process(0.5)
	ok = ok and director.digimon.position != before
	director.free()
	return ok


func test_egg_and_new_form_take_their_own_sprite_sets() -> Variant:
	if not RomCache.can_extract():
		return "skip: " + RomCache.last_error
	var director := _director()
	director.apply_snapshot(BOTAMON)
	var first := director.current_species
	director.apply_snapshot({"minute_of_day": 600, "minutes": 600, "digimon": [{"species": "koromon",
		"name": "KOROMON", "sprite_base": "m102_koromon", "stage": 2}]})
	await _settled(director)  # extracted in the background when the cache lacks it
	var second := director.current_species
	director.apply_snapshot({"minute_of_day": 600, "minutes": 600, "digimon": [{"species": "digitama_1",
		"name": "DIGITAMA", "sprite_base": "e001_digitama", "stage": 0, "is_egg": true}]})
	await _settled(director)
	var ok := first == "m007_botamon" and second == "m102_koromon" and director.current_species == "e001_digitama"
	if not ok:
		print("sprite sets: %s, %s, %s" % [first, second, director.current_species])
	director.free()
	return ok


## A stand-in for remake-extract (ROM CACHE --species BASE) in `dir`: it waits a second, then copies the test sprite
## set it was given into the cache, or fails for "m999_fails". Its path, for DWC_REMAKE_EXTRACT and DWC_ROM.
func _slow_extractor(dir: String) -> String:
	var staging := dir.path_join("staging")
	DirAccess.make_dir_recursive_absolute(staging)
	var cells := []
	for i in 2:
		cells.append('{"x": %d, "y": 0, "w": 8, "h": 6, "origin_x": 4, "origin_y": 5}' % (i * 8))
	Files._write(staging.path_join("anim.json"), '{"scale_hd": 4, "cells": [%s], "animations": [{"frames": [{"cell": 0, "duration": 8}, {"cell": 1, "duration": 8}]}]}' % ", ".join(cells))
	for hd in [false, true]:
		var image := Image.create_empty(64 if hd else 16, 24 if hd else 6, false, Image.FORMAT_RGBA8)
		image.fill(Color.GREEN)
		image.save_png(staging.path_join("sheet_hd.png" if hd else "sheet.png"))
	var from := ProjectSettings.globalize_path(staging)
	var script := ProjectSettings.globalize_path(dir.path_join("extract.sh"))
	Files._write(script, "\n".join(["#!/bin/sh", "sleep 1",
		'[ "$4" = "m999_fails" ] && { echo "no such sprite set: $4"; exit 1; }',
		'mkdir -p "$2/sprites/$4" && cp "%s/sheet.png" "%s/sheet_hd.png" "%s/anim.json" "$2/sprites/$4/"' % [from, from, from],
		""]))
	OS.execute("chmod", PackedStringArray(["+x", script]))
	return script


## A sprite set the cache lacks: the first drawing waits for it (the farm is loading), but one met in play (an
## evolution, an egg, a hatching) is extracted in the background, the silhouette shown meanwhile and the sprite when
## the extractor is done; a failure is told on the status line. The cache and the extractor are the test's own.
func test_sprite_set_met_in_play_is_extracted_in_the_background() -> bool:
	TranslationServer.set_locale("en")
	var dir := Files._fresh("director_background")
	var env := {"DWC_ROM": OS.get_environment("DWC_ROM"), "DWC_REMAKE_EXTRACT": OS.get_environment("DWC_REMAKE_EXTRACT")}
	var cache := RomCache.cache_dir
	RomCache.cache_dir = dir.path_join("cache")
	DirAccess.make_dir_recursive_absolute(RomCache.cache_dir.path_join("data"))
	for file in RomCache.LAYER_FILES:
		Files._write(RomCache.cache_dir.path_join("data").path_join(file), '{"extractor": %d}' % RomCache.LAYER_FORMAT)
	var script := _slow_extractor(dir)
	OS.set_environment("DWC_ROM", script)
	OS.set_environment("DWC_REMAKE_EXTRACT", script)
	var director := _director()
	director.status_label = Label.new()
	director.add_child(director.status_label)
	director.apply_snapshot({"minute_of_day": 600, "minutes": 600, "digimon": [{"species": "botamon",
		"name": "BOTAMON", "sprite_base": "m998_first", "stage": 1}]})
	var ok := director.current_species == "m998_first"
	var start := Time.get_ticks_msec()
	director.apply_snapshot({"minute_of_day": 600, "minutes": 600, "digimon": [{"species": "koromon",
		"name": "KOROMON", "sprite_base": "m997_next", "stage": 2}]})
	var took := Time.get_ticks_msec() - start
	ok = ok and took < 500 and director.current_species == "silhouette:koromon" and director.extracting()
	await _settled(director)
	var drawn := director.current_species
	ok = ok and drawn == "m997_next"
	director.apply_snapshot({"minute_of_day": 600, "minutes": 600, "digimon": [{"species": "pagumon",
		"name": "PAGUMON", "sprite_base": "m999_fails", "stage": 2}]})
	await _settled(director)
	var status := director.status_label.text
	ok = ok and director.current_species == "silhouette:pagumon" and "m999_fails" in status
	if not ok:
		print("background extraction: took %d ms, drawn %s, then %s, status '%s'" % [took, drawn,
				director.current_species, status])
	director.free()
	for key in env:
		OS.set_environment(key, env[key])
	RomCache.cache_dir = cache
	Files._fresh("director_background")
	return ok


## Runs the director's frames (it is not in the tree) until its background extraction is done, at most 10 s.
func _settled(director: FarmDirector) -> void:
	var start := Time.get_ticks_msec()
	while director.extracting() and Time.get_ticks_msec() - start < 10000:
		await _tree().process_frame
		director._process(0.0)


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree
