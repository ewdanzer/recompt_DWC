extends RefCounted
## The save's files: FarmCore.start, peek, save, start_new_game and the autosave, and RomCache's check of the base
## layer. Each test works in its own folder user://test_save_<name>/, emptied when it starts; the player's
## user://save is never touched.


## A save of the first version, as the build before the growth data wrote it: remake/core/tests/test_save.cpp's
## kV1Farm (Botamon eating at 11:40, food on the floor, waste) with its checksum: the slice save's few values that
## test and docs/plano-remake-hd2d.md already hold, no table from the ROM.
const V1_SAVE := '{"version": 1, "data_version": 1, "saved_at": "2026-12-23T10:00:00", "farm": {"clock": {"minutes": 700, "year": 0, "days": 0}, "money": 10000, "stock": {"food": 48, "protein": 10, "bandages": 10, "medicine": 10}, "digimon": [{"species": "botamon", "stage": 1, "satiety": 4, "hunger_clock": 103, "next_hunger": 360, "since_waste": 2, "food_on_floor": 6, "eating": true, "meal_timer": 3, "hp": 320, "tp": 11, "max_hp": 320, "max_tp": 11, "attack": 10, "defense": 11, "wisdom": 11, "speed": 11, "injured": false, "sick": false, "near_death": false}], "waste": [{"digimon": 0, "species": "botamon", "minutes": 690}]}, "checksum": 230139696}'

## A save of the second version, as the build before the battle wrote it: the same farm with the growth fields, holy
## 4 and fatigue 37, and its checksum (remake/core/tests/test_save.cpp's kV2Rookie is the core's case).
const V2_SAVE := '{"version": 2, "data_version": 1, "saved_at": "2026-12-23T10:00:00", "farm": {"clock": {"minutes": 700, "year": 0, "days": 0}, "money": 10000, "stock": {"food": 48, "protein": 10, "bandages": 10, "medicine": 10}, "digimon": [{"species": "botamon", "stage": 1, "satiety": 4, "stage_clock": 103, "next_hunger": 360, "since_waste": 2, "food_on_floor": 6, "eating": true, "meal_timer": 3, "hp": 320, "tp": 11, "max_hp": 320, "max_tp": 11, "attack": 10, "defense": 11, "wisdom": 11, "speed": 11, "injured": false, "sick": false, "near_death": false, "affinity": {"virus": 0, "vaccine": 0, "data": 0, "dragon": 0, "beast": 0, "aquatic": 0, "bird": 0, "machine": 0, "holy": 4, "insect_plant": 0, "dark": 0}, "ap": {"heat": 13, "cold": 11, "thunder": 10, "light": 10, "darkness": 10}, "generation": 0, "care_mistakes": 0, "battles": 0, "wins": 0, "renown": 0, "fatigue": 37, "deadline_extended": false, "deadline_override": 0, "hatch_at": 0}], "waste": [{"digimon": 0, "species": "botamon", "minutes": 690}], "facilities": [{"id": "mini_ice", "level": 0}, {"id": "empty_lot", "level": 0}], "rank": 0, "rng": "9e3779b97f4a7c15", "guide": {"seen": ["botamon"], "paths": []}}, "checksum": 3847544493}'


## The test's folder, empty.
static func _fresh(name: String) -> String:
	var dir := "user://test_save_" + name
	_remove_tree(dir)
	DirAccess.make_dir_recursive_absolute(dir)
	return dir


static func _remove_tree(path: String) -> void:
	if not path.begins_with("user://test_save_"):
		return
	if FileAccess.file_exists(path):
		DirAccess.remove_absolute(path)
		return
	if not DirAccess.dir_exists_absolute(path):
		return
	for sub in DirAccess.get_directories_at(path):
		_remove_tree(path.path_join(sub))
	for file in DirAccess.get_files_at(path):
		DirAccess.remove_absolute(path.path_join(file))
	DirAccess.remove_absolute(path)


static func _write(path: String, text: String) -> void:
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()


static func _read(path: String) -> String:
	return FileAccess.get_file_as_string(path) if FileAccess.file_exists(path) else ""


## A save FarmCore wrote after `hours` hours of play from the new game (minute 520 + 60 per hour), as text. The
## folder it was made in is left empty.
static func _save_text(name: String, hours: int) -> String:
	var dir := _fresh(name)
	var core := FarmCore.new()
	core.start(dir)
	core.minutes_per_second = 600.0
	for i in hours:
		core.advance(0.1)
	core.save()
	core.free()
	var text := _read(dir.path_join("farm.json"))
	_fresh(name)
	return text


## Plays until the core's day_started event (at most 40 hours); true when it came.
static func _play_to_next_day(core: FarmCore) -> bool:
	var kinds := []
	var record := func(kind: String, _digimon: int) -> void: kinds.append(kind)
	core.event.connect(record)
	core.minutes_per_second = 600.0
	for i in 40:
		core.advance(0.1)
		if "day_started" in kinds:
			break
	core.event.disconnect(record)
	return "day_started" in kinds


func test_autosave_on_day_started() -> bool:
	var dir := _fresh("autosave")
	var core := FarmCore.new()
	var started: Dictionary = core.start(dir)
	var ok: bool = started.get("outcome", "") == "new_game" and started.get("day", 0) == 1
	ok = ok and started.get("minute_of_day", 0) == 520 and not FileAccess.file_exists(dir.path_join("farm.json"))
	ok = ok and _play_to_next_day(core) and FileAccess.file_exists(dir.path_join("farm.json"))
	var again := FarmCore.new()
	var loaded: Dictionary = again.start(dir)
	ok = ok and loaded.get("outcome", "") == "loaded" and loaded.get("day", 0) == 2
	ok = ok and not String(loaded.get("saved_at", "")).is_empty() and again.snapshot() == core.snapshot()
	core.free()
	again.free()
	return ok


func test_broken_main_restores_the_backup() -> bool:
	var backup := _save_text("broken_main", 2)
	var dir := _fresh("broken_main")
	_write(dir.path_join("farm.json"), '{"vers')
	_write(dir.path_join("farm.bak.json"), backup)
	var core := FarmCore.new()
	var r: Dictionary = core.start(dir)
	var ok: bool = r.get("outcome", "") == "restored_backup" and core.snapshot()["minutes"] == 640
	ok = ok and r.get("day", 0) == 1 and r.get("minute_of_day", 0) == 640
	ok = ok and _read(dir.path_join("farm.broken-1.json")) == '{"vers'
	core.free()
	return ok


func test_both_broken_start_a_new_game() -> bool:
	var dir := _fresh("both_broken")
	_write(dir.path_join("farm.json"), "nonsense")
	_write(dir.path_join("farm.bak.json"), "{}")
	_write(dir.path_join("farm.broken-1.json"), "older")
	var core := FarmCore.new()
	var r: Dictionary = core.start(dir)
	var ok: bool = r.get("outcome", "") == "both_broken" and core.snapshot()["minutes"] == 520
	ok = ok and _read(dir.path_join("farm.broken-1.json")) == "older"
	ok = ok and _read(dir.path_join("farm.broken-2.json")) == "nonsense"
	ok = ok and _read(dir.path_join("farm.broken-3.json")) == "{}"
	ok = ok and not core.last_error().is_empty()
	core.free()
	return ok


func test_leftover_tmp_is_not_read() -> bool:
	var backup := _save_text("leftover_tmp", 2)
	var other := _save_text("leftover_tmp", 5)
	var dir := _fresh("leftover_tmp")
	_write(dir.path_join("farm.json.tmp"), other)
	_write(dir.path_join("farm.bak.json"), backup)
	var core := FarmCore.new()
	var r: Dictionary = core.start(dir)
	var ok: bool = r.get("outcome", "") == "restored_backup" and core.snapshot()["minutes"] == 640
	core.free()
	return ok


func test_newer_save_is_set_aside_before_any_write() -> bool:
	var text := _save_text("newer", 2).replace('"version": 15', '"version": 16')
	var dir := _fresh("newer")
	_write(dir.path_join("farm.json"), text)
	var core := FarmCore.new()
	var r: Dictionary = core.start(dir)
	var aside := dir.path_join("farm.broken-1.json")
	var ok: bool = text.contains('"version": 16') and r.get("outcome", "") == "both_broken" and _read(aside) == text
	ok = ok and core.save() and _read(aside) == text
	ok = ok and _read(dir.path_join("farm.json")).contains('"version": 15')
	core.free()
	return ok


func test_new_game_keeps_the_old_save_as_backup() -> bool:
	var old := _save_text("new_game", 3)
	var dir := _fresh("new_game")
	_write(dir.path_join("farm.json"), old)
	var core := FarmCore.new()
	core.start_new_game(dir)
	var saved: Variant = JSON.parse_string(_read(dir.path_join("farm.json")))
	var ok: bool = not old.is_empty() and _read(dir.path_join("farm.bak.json")) == old and saved is Dictionary
	ok = ok and int(saved["farm"]["clock"]["minutes"]) == 520 and core.snapshot()["minutes"] == 520
	core.free()
	return ok


func test_save_into_a_file_fails_and_the_farm_goes_on() -> bool:
	var dir := _fresh("not_a_folder")
	var path := dir.path_join("plain_file")
	_write(path, "x")
	var core := FarmCore.new()
	core.start(path)
	var failed := []
	core.save_failed.connect(func(error: String) -> void: failed.append(error))
	var ok: bool = _play_to_next_day(core)
	var before: int = core.snapshot()["minutes"]
	core.advance(0.1)
	ok = ok and core.snapshot()["minutes"] > before and not failed.is_empty() and not core.last_error().is_empty()
	ok = ok and not core.save() and _read(path) == "x"
	core.free()
	return ok


func test_unwritable_tmp_leaves_the_saves_alone() -> bool:
	var main := _save_text("tmp_dir", 2)
	var backup := _save_text("tmp_dir", 1)
	var dir := _fresh("tmp_dir")
	_write(dir.path_join("farm.json"), main)
	_write(dir.path_join("farm.bak.json"), backup)
	DirAccess.make_dir_recursive_absolute(dir.path_join("farm.json.tmp"))
	var core := FarmCore.new()
	var r: Dictionary = core.start(dir)
	var ok: bool = r.get("outcome", "") == "loaded" and not core.save() and not core.last_error().is_empty()
	ok = ok and _read(dir.path_join("farm.json")) == main and _read(dir.path_join("farm.bak.json")) == backup
	core.free()
	return ok


func test_without_a_save_dir_nothing_is_saved() -> bool:
	var core := FarmCore.new()
	core.start_new()
	var ok: bool = not core.save()
	core.free()
	return ok


func test_peek_copies_nothing() -> bool:
	var backup := _save_text("peek_src", 2)
	var dir := _fresh("peek")
	var core := FarmCore.new()
	var ok: bool = core.peek(dir) == {"outcome": "new_game", "replaced": false}
	_write(dir.path_join("farm.json"), "nonsense")
	_write(dir.path_join("farm.bak.json"), backup)
	var p: Dictionary = core.peek(dir)
	ok = ok and p.get("outcome", "") == "restored_backup" and p.get("day", 0) == 1 and p.get("minute_of_day", 0) == 640
	ok = ok and not FileAccess.file_exists(dir.path_join("farm.broken-1.json")) and core.snapshot().is_empty()
	ok = ok and _read(dir.path_join("farm.json")) == "nonsense"
	core.free()
	return ok


func test_file_over_4_mib_is_broken_unread() -> bool:
	var good := _save_text("big", 1)
	var backup := _save_text("big", 2)
	var dir := _fresh("big")
	var big := good + " ".repeat(5 * 1024 * 1024)  # it would load if it were read
	_write(dir.path_join("farm.json"), big)
	_write(dir.path_join("farm.bak.json"), backup)
	var core := FarmCore.new()
	var r: Dictionary = core.start(dir)
	var ok: bool = r.get("outcome", "") == "restored_backup" and core.snapshot()["minutes"] == 640
	ok = ok and FileAccess.get_file_as_bytes(dir.path_join("farm.broken-1.json")).size() == big.length()
	ok = ok and core.last_error().contains("4 MiB")
	core.free()
	return ok


func test_layer_is_current_wants_extractor_3() -> bool:
	var dir := _fresh("layer")
	var path := dir.path_join("species.json")
	var ok: bool = RomCache.LAYER_FORMAT == 12 and not RomCache.layer_is_current(path)
	_write(path, '{"layer": "base", "format": 1, "extractor": 1, "species": []}')
	ok = ok and not RomCache.layer_is_current(path)
	_write(path, '{"layer": "base", "format": 1, "species": []}')
	ok = ok and not RomCache.layer_is_current(path)
	_write(path, "[1, 2]")
	ok = ok and not RomCache.layer_is_current(path)
	_write(path, '{"layer": "base", "format": 1, "extractor": 2, "species": []}')
	ok = ok and not RomCache.layer_is_current(path)
	_write(path, '{"layer": "base", "format": 1, "extractor": 4, "species": []}')  # before the events (b3)
	ok = ok and not RomCache.layer_is_current(path)
	_write(path, '{"layer": "base", "format": 1, "extractor": 5, "species": []}')  # before the hunt (c1)
	ok = ok and not RomCache.layer_is_current(path)
	_write(path, '{"layer": "base", "format": 1, "extractor": 6, "species": []}')  # before the shop (c3)
	ok = ok and not RomCache.layer_is_current(path)
	_write(path, '{"layer": "base", "format": 1, "extractor": 7, "species": []}')  # before the letters
	ok = ok and not RomCache.layer_is_current(path)
	_write(path, '{"layer": "base", "format": 1, "extractor": 8, "species": []}')  # before the full care
	ok = ok and not RomCache.layer_is_current(path)
	_write(path, '{"layer": "base", "format": 1, "extractor": 9, "species": []}')  # before the cages
	ok = ok and not RomCache.layer_is_current(path)
	_write(path, '{"layer": "base", "format": 1, "extractor": 10, "species": []}')  # before the icons
	ok = ok and not RomCache.layer_is_current(path)
	_write(path, '{"layer": "base", "format": 1, "extractor": 11, "species": []}')  # before the field's items
	ok = ok and not RomCache.layer_is_current(path)
	_write(path, '{"layer": "base", "format": 1, "extractor": 12, "species": []}')
	ok = ok and RomCache.layer_is_current(path)
	return ok


## A v1 save opens as v3: the start says "migrated" and copies the v1 file to farm.v1.json byte for byte, the farm is
## the v1 one; the first save writes version 3 and rotates the v1 file to farm.bak.json, leaving farm.v1.json as it
## was; the next start loads the v3 save and does not copy again.
func test_v1_save_opens_as_v3() -> bool:
	var dir := _fresh("v1")
	_write(dir.path_join("farm.json"), V1_SAVE)
	var core := FarmCore.new()
	var start := core.start(dir)
	var s := core.snapshot()
	var d: Dictionary = s["digimon"][0]
	var ok: bool = start["outcome"] == "migrated" and _read(dir.path_join("farm.v1.json")) == V1_SAVE
	ok = ok and s["minutes"] == 700 and d["species"] == "botamon" and d["satiety"] == 4 and d["hp"] == 320
	ok = ok and d["affinity"]["holy"] == 0 and d["generation"] == 0
	var wrote := core.save()
	ok = ok and wrote
	var saved: Variant = JSON.parse_string(_read(dir.path_join("farm.json")))
	ok = ok and saved is Dictionary and int(saved["version"]) == 15
	ok = ok and _read(dir.path_join("farm.v1.json")) == V1_SAVE and _read(dir.path_join("farm.bak.json")) == V1_SAVE
	var again := FarmCore.new()
	var second := again.start(dir)
	ok = ok and second["outcome"] == "loaded" and _read(dir.path_join("farm.v1.json")) == V1_SAVE
	if not ok:
		print("v1 save: start %s, second %s, files %s" % [start, second, DirAccess.get_files_at(dir)])
	core.free()
	again.free()
	_fresh("v1")
	return ok


## A v2 save opens as v3 the same way: "migrated", farm.v2.json is the v2 file, fatigue stays, the new game's SP and
## nature; the first save writes version 15 and leaves farm.v2.json as it was.
func test_v2_save_opens_as_v3() -> bool:
	var dir := _fresh("v2")
	_write(dir.path_join("farm.json"), V2_SAVE)
	var core := FarmCore.new()
	var start := core.start(dir)
	var d: Dictionary = core.snapshot()["digimon"][0]
	var ok: bool = start["outcome"] == "migrated" and _read(dir.path_join("farm.v2.json")) == V2_SAVE
	ok = ok and d["fatigue"] == 37 and d["bond"] == 0 and d["nature"] == 3 and d["sp"] == [0, 0] and d["resting"] == false
	ok = ok and d["affinity"]["holy"] == 4 and d["satiety"] == 4
	ok = ok and core.save()
	var saved: Variant = JSON.parse_string(_read(dir.path_join("farm.json")))
	ok = ok and saved is Dictionary and int(saved["version"]) == 15
	ok = ok and saved["farm"]["titles_won"] == [] and int(saved["farm"]["digimon"][0]["fatigue"]) == 37
	ok = ok and int(saved["farm"]["classification"]) == 0  # and on to v4 (docs/desenho-remake-campeonato.md)
	ok = ok and saved["farm"]["kit"] == ["shot_a"]  # and v5 (docs/desenho-remake-loja.md)
	ok = ok and saved["farm"]["mail"]["letters"] == []  # and v6 (docs/desenho-remake-cartas.md)
	ok = ok and int(saved["farm"]["digimon"][0]["untreated"]) == 0  # and v7 (docs/desenho-remake-cuidado-completo.md)
	ok = ok and saved["farm"]["digimon"][0]["home"] == "waiting_room"  # and v8 (docs/desenho-remake-fazenda.md)
	ok = ok and _read(dir.path_join("farm.v2.json")) == V2_SAVE and _read(dir.path_join("farm.bak.json")) == V2_SAVE
	if not ok:
		print("v2 save: start %s, files %s" % [start, DirAccess.get_files_at(dir)])
	core.free()
	_fresh("v2")
	return ok
