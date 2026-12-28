class_name FarmDirector
extends Node
## Turns the farm's snapshots (FarmCore, or the recompiled game's through OracleBridge) into the scene: which Digimon
## stands on the farm, drawn from an art pack, the local upscale or the original sheet (ArtPacks), and the time of day
## for the light. The Digimon wanders inside its cage (FarmPlots; inside the fence on a farm without cages); the walk is
## seeded by its species ID, so the same species always takes the same path. The farm's other Digimon (the hunt brings
## them: docs/desenho-remake-caca.md) each walk with their own sprite, seeded by "<species>|<index>".

signal time_changed(minute_of_day: int)
signal weather_changed(weather: Dictionary)  ## Weather.now, when a day brings another

const SPEED := 0.6  ## metres a second
const TO_FOOD := 2.0  ## and to its food: a hungry one bites 5 seconds after it is served at 1x, and that is a cage's length
const SKIP_PACE := 50.0  ## how many times faster it goes to its food while the time is skipped (FarmCore's own is 50)
const BESIDE := Vector3(0.4, 0.0, -0.1)  ## from the food to who eats it, on either side: the food is in front
const WALK_AREA := Rect2(-10.0, -6.0, 20.0, 12.0)  ## inside the 24 x 16 m fence, 2 m from it
## The farm of the slice save, for pictures without the game (--offline).
const DEMO_SNAPSHOT := {"minute_of_day": 530, "minutes": 530, "scene": 3, "year": 0, "money": 10000, "days": 0,
		"digimon": [{"species": "botamon", "name": "BOTAMON", "sprite_base": "m007_botamon", "stage": 1, "satiety": 4,
			"hp": 320, "tp": 11, "max_hp": 320, "max_tp": 11, "attack": 10, "defense": 11, "wisdom": 11,
			"speed": 11, "injured": false, "sick": false, "near_death": false}]}

@export var digimon: DigimonSprite
@export var plots: FarmPlots  ## the cages in the field
@export var glow: FarmGlow  ## the light over who changes form
@export var machines: FarmMachines  ## the routine's, by the barn
@export var mess: FarmMess  ## the food and the waste on the ground
@export var status_label: Label
@export var sheet: StatusMenu  ## kept in step with every snapshot while it is open
@export var day_label: Label  ## "Day N" for 2 seconds when a day starts on the core's farm

## What the Digimon shows: its sprite set in the ROM cache ("m007_botamon"), "pack:<folder>:<species ID>" or
## "silhouette:<species ID>"; "" with no Digimon.
var current_species := ""
var last_snapshot := {}  ## the latest snapshot applied
## What the health tells on the HUD (docs/desenho-remake-cuidado-completo.md, "Tela").
const HEALTH_NOTICES := {"sick": "NOTICE_SICK", "near_death": "NOTICE_NEAR_DEATH", "recovered": "NOTICE_RECOVERED"}

var _letter_line := ""  ## the last letter's line on the status label
var minute_of_day := 0  ## the minute the light shows (force_minute or the game's)
var force_minute := -1:  ## >= 0: the light shows this minute instead of the game's
	set(value):
		force_minute = value
		if value >= 0:
			_emit_time(value)
var wander := true
var hidden := false  ## keeps the Digimon out of the picture whatever the snapshots say

var _bridge: OracleBridge
var _core: FarmCore
var _day_left := 0.0
var _last_minute := -1
var _weather := {}  ## the last one told
var _rng := RandomNumberGenerator.new()
var _target := Vector3.ZERO
var _pause := 0.0
var _error_check := 0.0
var _log: FileAccess
var _shown := ""  ## the species, sprite set and unknown flag of the Digimon drawn
var _art_packs: ArtPacks
var _told := 0  ## lines of art_packs().problems already shown
var _art_id := ""  ## the species _show_art draws
var _art_base := ""  ## and its sprite set
var _drawn := false  ## a Digimon was drawn: from then on a missing sprite set is extracted in the background
var _extractor: Thread  ## remake-extract for a sprite set met in play, off the main thread; one at a time
var _queued := PackedStringArray()  ## the sprite sets to extract when the running extraction ends, in order
## The farm's other Digimon, farm.digimon[1..]: {"sprite", "shown", "id", "base", "egg", "rng", "target", "pause"}.
var _pen: Array[Dictionary] = []
var _changed := {}  ## index -> true, of those whose form an event changed since the last snapshot
var _trained_at := -1  ## the frame of the last training's sound

## The sounds of what happens on the farm: the original's files (ov018); which moment each one is for is invented
## (docs/desenho-remake-som.md, "Que som onde").
const EVENT_SOUNDS := {"ate": "TRAINING_SE_026_1", "cleaned": "TRAINING_SE_092_2", "cured": "TRAINING_SE_036_2",
		"evolved": "STRM_TRAINING_029_1", "hatched": "DIGI_SE_102", "lost": "TRAINING_SE_072_1",
		"sick": "DIGI_SE_032_4", "near_death": "DIGI_SE_032_4", "feeder_empty": "DIGI_SE_032_4", "letter": "MENU_SE_010_2"}


## Starts the game behind the bridge; on failure the HUD shows why and the farm stays empty.
func connect_bridge(bridge: OracleBridge) -> bool:
	_bridge = bridge
	if not bridge.snapshot_updated.is_connected(apply_snapshot):
		bridge.snapshot_updated.connect(apply_snapshot)
	if bridge.start():
		_show_status("")
		return true
	_show_status(tr("NO_GAME") % bridge.last_error())
	return false


## Runs the farm on the remake's core, on the game's clock: the save in save_dir (and saving there), or the new game's
## farm without saving when save_dir is empty. Names, sprites, the growth tables and the battle's come from the ROM
## cache's base layer (made with the slice Digimon's sprite set when it is missing), unless the core already has its species layer
## (the tests' fixtures). Evolution, a full farm, an egg and hatching are told on the status line. Returns
## FarmCore.start's summary ({} without a save_dir).
func connect_core(core: FarmCore, save_dir := "") -> Dictionary:
	_core = core
	var slice_base := String(DEMO_SNAPSHOT["digimon"][0]["sprite_base"])
	if core.species_json.is_empty() and RomCache.ensure(PackedStringArray([slice_base])):
		core.species_json = RomCache.layer_path("species.json")
		core.set_growth_json(RomCache.layer_path("evolutions.json"), RomCache.layer_path("facilities.json"),
				RomCache.layer_path("rules.json"))
		core.set_battle_json(RomCache.layer_path("battle.json"), RomCache.layer_path("titles.json"))
		core.set_hunt_json(RomCache.layer_path("hunt.json"))
		core.set_shop_json(RomCache.layer_path("shop.json"))
		core.set_letters_json(RomCache.layer_path("letters.json"))
	for line: String in core.set_pack_fusions(art_packs().packs)["problems"]:
		if not art_packs().problems.has(line):
			art_packs().problems.append(line)
	var wiring := {core.snapshot_updated: apply_snapshot, core.event: _on_core_event,
		core.save_failed: _on_save_failed, core.evolved: _on_evolved, core.blocked: _on_blocked,
		core.lost: _on_lost, core.hatched: _on_hatched, core.extended: _on_extended,
		core.letter: _on_letter, core.trained: _on_trained, core.left: _on_left}
	for sig: Signal in wiring:
		if not sig.is_connected(wiring[sig]):
			sig.connect(wiring[sig])
	var loaded := {}
	if save_dir.is_empty():
		core.start_new()
	else:
		loaded = core.start(save_dir)
	_show_status("")
	apply_snapshot(core.snapshot())
	return loaded


func _on_save_failed(error: String) -> void:
	_show_status(tr("SAVE_FAILED") % error)


## A species' name as the player reads it ("koromon" -> "Koromon"), from the core's tables.
func species_name(id: String) -> String:
	var raw := String(_core.guide(-1, id).get("name", id)) if _core else id
	return GrowthText.display_name(raw)


## The name of farm.digimon[digimon] before the step that told an event (the snapshot comes after the events).
func _name_before(digimon: int) -> String:
	var list: Array = last_snapshot.get("digimon", [])
	if digimon < 0 or digimon >= list.size():
		return ""
	var d: Dictionary = list[digimon]
	return GrowthText.display_name(String(d.get("name", d.get("species", ""))))


func _on_evolved(digimon: int, from: String, to: String) -> void:
	_change_form(digimon, "evolved")
	show_notice(tr("NOTICE_EVOLVED") % [species_name(from), species_name(to)])


## farm.digimon[index] is gone: its sprite goes with it, and each of the others keeps its own and its place.
func _on_left(index: int) -> void:
	if glow:
		glow.left(index)
	if index < 0 or index > _pen.size() or _pen.is_empty():
		return
	var gone: Dictionary = _pen[maxi(index - 1, 0)]
	if index == 0:  # `digimon` is the scene's, always the first: it takes the place of the next one
		digimon.position = (gone["sprite"] as Node3D).position
		_target = gone["target"]
		_pause = gone["pause"]
		_shown = ""
	_pen.erase(gone)
	(gone["sprite"] as Node).queue_free()


func _change_form(index: int, kind: String) -> void:
	_changed[index] = true
	if glow:
		glow.start(index, kind)


func _on_blocked(digimon: int, to: String) -> void:
	show_notice(tr("NOTICE_BLOCKED") % [_name_before(digimon), species_name(to)])


func _on_lost(digimon: int, _egg: String, neglected: bool) -> void:
	_changed[digimon] = true
	show_notice(tr("NOTICE_NEGLECTED" if neglected else "NOTICE_LOST") % _name_before(digimon))


func _on_hatched(digimon: int, species: String) -> void:
	_change_form(digimon, "hatched")
	show_notice(tr("NOTICE_HATCHED") % species_name(species))


func _on_extended(digimon: int) -> void:
	show_notice(tr("NOTICE_EXTENDED") % _name_before(digimon))


## A letter often comes in the step of a hatching or an evolution: its line goes under theirs, over another letter's.
func _on_letter(sender: String) -> void:
	var line := tr("NOTICE_LETTER") if sender.is_empty() else tr("NOTICE_LETTER_FROM") % sender
	var others := status_label.text.trim_suffix(_letter_line).strip_edges() if status_label else ""
	_letter_line = line
	show_notice(line if others.is_empty() else others + "\n" + line)


## A line on the HUD for `seconds` (the load's warning); a later status line is left alone.
func show_notice(text: String, seconds := 8.0) -> void:
	_show_status(text)
	if is_inside_tree():
		get_tree().create_timer(seconds).timeout.connect(func() -> void:
			if status_label and status_label.text == text:
				_show_status(""))


## Days since the year's first, from the clock (1 440 minutes a day). The snapshot's "days" is the original's counter,
## which does not go up at the end of a season's last day: the banner and the sheet count every day.
static func day_index(s: Dictionary) -> int:
	return int(s.get("minutes", 0)) / 1440


## `outcome`: the facility's, or -1 when the session failed (ov018:0x021201CC and 0x021201EC, by the session's end).
func _on_trained(_digimon: int, outcome: int, _gains: Array) -> void:
	if _trained_at == Engine.get_process_frames():
		return  # the trainer's round: one sound for all
	_trained_at = Engine.get_process_frames()
	Sound.effect("TRAINING_SE_027_3" if outcome >= 0 else "TRAINING_SE_027_4")


func _on_core_event(kind: String, digimon: int) -> void:
	Sound.effect(EVENT_SOUNDS.get(kind, ""))
	if HEALTH_NOTICES.has(kind):
		var list: Array = _core.snapshot().get("digimon", []) if _core else []
		var weak: bool = digimon >= 0 and digimon < list.size() and list[digimon].get("weak_only", false)
		show_notice(tr("NOTICE_WEAK" if kind == "near_death" and weak else HEALTH_NOTICES[kind]) % _name_before(digimon))
	if kind == "feeder_empty":
		show_notice(tr("NOTICE_FEEDER_EMPTY"))
	if kind == "routine_trained" and status_label and status_label.text.is_empty():  # the least of the news
		show_notice(tr("NOTICE_ROUTINE_TRAINED"))
	if kind == "day_started" and day_label and _core:
		day_label.text = tr("DAY_STARTED") % (day_index(_core.snapshot()) + 1)
		day_label.visible = true
		_day_left = 2.0


## Writes one JSON line per applied snapshot: the game's frame and clock, the Digimon, and the sheet as shown.
func start_log(path: String) -> bool:
	DirAccess.make_dir_recursive_absolute(path.get_base_dir())
	_log = FileAccess.open(path, FileAccess.WRITE)
	return _log != null


func apply_snapshot(s: Dictionary) -> void:
	_apply(s)
	_changed.clear()
	if glow:
		glow.director = self
		glow.advance(0.0)
	var list: Array = s.get("digimon", [])
	if sheet and not list.is_empty():
		var at := mini(sheet.digimon_index, list.size() - 1)
		if sheet.visible:  # closed, it remembers its Digimon, and farm.gd moves that after a sale
			sheet.digimon_index = at
		sheet.digimon_count = list.size()
		sheet.refresh(list[at], minute_of_day, day_index(s))
	elif sheet and list.is_empty():
		sheet.close()  # its Digimon is no longer on the farm
	if _log:
		_log.store_line(JSON.stringify({"frame": s.get("frame", -1), "scene": s.get("scene", -1),
				"minutes": s.get("minutes", 0),
				"minute_of_day": minute_of_day, "days": s.get("days", 0),
				"digimon": list[0] if not list.is_empty() else null,
				"sheet": sheet.shown() if sheet and sheet.visible else null,
				"godot_frame": Engine.get_process_frames(), "ticks_msec": Time.get_ticks_msec()}))


func _apply(s: Dictionary) -> void:
	last_snapshot = s
	var weather := Weather.now(s)
	if weather != _weather:
		_weather = weather
		weather_changed.emit(weather)
	_emit_time(force_minute if force_minute >= 0 else int(s.get("minute_of_day", 0)))
	var list: Array = s.get("digimon", [])
	if plots:
		plots.apply(s.get("cages", []))
	if machines and _core:
		machines.apply(_core.routine(), int(s.get("minutes", 0)))
	if mess and plots:
		mess.apply(s.get("cages", []), list, plots)
	_apply_pen(list)
	if list.is_empty():
		current_species = ""
		_shown = ""
		if digimon:
			digimon.visible = false
		return
	var d: Dictionary = list[0]
	var id := str(d.get("species", ""))
	var unknown: bool = d.get("unknown", false)
	# A species the table does not know has no sprite set of its own: only a pack can draw it.
	var base := "" if unknown else String(d.get("sprite_base", ""))
	var shown := "%s|%s|%s" % [id, base, unknown]
	if shown == _shown or digimon == null:
		_go_home()
		return
	_shown = shown
	_show_art(id, base)
	digimon.play(&"anim_0")
	digimon.visible = not hidden
	_rng.seed = str(d.get("species", "")).hash()
	_target = digimon.position
	_pause = _rng.randf_range(1.0, 3.0)
	_go_home()


## The cage farm.digimon[index] is in: the infirmary while it rests.
func _cage_of(index: int) -> String:
	var list: Array = last_snapshot.get("digimon", [])
	return String(list[index].get("cage", {}).get("id", "")) if index < list.size() else ""


## Puts a Digimon that is, or walks, outside its cage somewhere in it: it moved house, or the plot changed.
func _go_home() -> void:
	if plots == null or not wander:
		return
	if digimon and plots.outside(_cage_of(0), [digimon.position, _target]):
		digimon.position = plots.anywhere(_cage_of(0), _rng)
		_target = digimon.position
	for k in _pen.size():
		var p: Dictionary = _pen[k]
		var sprite: DigimonSprite = p["sprite"]
		if plots.outside(_cage_of(k + 1), [sprite.position, p["target"]]):
			sprite.position = plots.anywhere(_cage_of(k + 1), p["rng"])
			p["target"] = sprite.position


## Where a walk goes next: a point of its cage it can reach in a straight line, or of the whole field.
func _next_point(index: int, rng: RandomNumberGenerator, from: Vector3) -> Vector3:
	if plots and not plots.area(_cage_of(index)).is_empty():
		return plots.point(_cage_of(index), rng, from)
	return Vector3(rng.randf_range(WALK_AREA.position.x, WALK_AREA.end.x), 0.0,
			rng.randf_range(WALK_AREA.position.y, WALK_AREA.end.y))


## Every Digimon's sprite on the farm, in the farm's order: `digimon` first, then the others.
func pen_sprites() -> Array[DigimonSprite]:
	var out: Array[DigimonSprite] = []
	if digimon:
		out.append(digimon)
	for p in _pen:
		out.append(p["sprite"])
	return out


## The index of the Digimon whose sprite is under `pos` (viewport pixels), the one nearest the camera when they
## overlap; -1 when none is.
func sprite_at(pos: Vector2) -> int:
	var camera := get_viewport().get_camera_3d() if is_inside_tree() else null
	if camera == null:
		return -1
	var hit := -1
	var nearest := INF
	var sprites := pen_sprites()
	for i in sprites.size():
		if not _screen_rect(sprites[i], camera).has_point(pos):
			continue
		var distance := camera.global_position.distance_to(sprites[i].global_position)
		if distance < nearest:
			nearest = distance
			hit = i
	return hit


## What a click at `pos` (viewport pixels) is on, the one nearest the camera: [the Digimon's index, ""], [-1, the cage whose
## waste or food gone bad it is], or [-1, ""] for neither.
func under(pos: Vector2) -> Array:
	var hit := sprite_at(pos)
	var camera := get_viewport().get_camera_3d() if is_inside_tree() else null
	var dirt := mess.dirt_at(pos, camera) if mess and camera and not hidden else []
	if dirt.is_empty():
		return [hit, ""]
	if hit >= 0 and camera.global_position.distance_to(pen_sprites()[hit].global_position) < camera.global_position.distance_to(dirt[1]):
		return [hit, ""]
	return [-1, dirt[0]]


## A sprite's box on screen: a click inside it hits the sprite. It comes from the current frame's width and the standing height (the billboard faces
## the camera, which does not turn sideways, so the quad stays in the node's XY plane).
static func _screen_rect(sprite: DigimonSprite, camera: Camera3D) -> Rect2:
	if not sprite.visible or sprite.sprite_frames == null:
		return Rect2()
	var texture := sprite.sprite_frames.get_frame_texture(sprite.animation, sprite.frame)
	if texture == null:
		return Rect2()
	var low := sprite.offset * sprite.pixel_size
	var high := low + texture.get_size() * sprite.pixel_size
	low.y = 0.0  # what an effect needs, above and below, is empty when it stands
	high.y = sprite.tall
	var rect := Rect2(camera.unproject_position(sprite.to_global(Vector3(low.x, low.y, 0))), Vector2.ZERO)
	rect = rect.expand(camera.unproject_position(sprite.to_global(Vector3(high.x, high.y, 0))))
	rect = rect.expand(camera.unproject_position(sprite.to_global(Vector3(low.x, high.y, 0))))
	rect = rect.expand(camera.unproject_position(sprite.to_global(Vector3(high.x, low.y, 0))))
	return rect.grow(6.0)


## The other Digimon's sprites, one per farm.digimon[1..]: made or freed to match, each drawn when its species or
## sprite set changes, its walk seeded by "<species>|<index>" from a point of the walk area.
func _apply_pen(list: Array) -> void:
	var wanted := maxi(list.size() - 1, 0) if digimon else 0
	while _pen.size() > wanted:
		var gone: Dictionary = _pen.pop_back()
		(gone["sprite"] as Node).queue_free()
	while _pen.size() < wanted:
		var sprite := DigimonSprite.new()
		(digimon.get_parent() if digimon.get_parent() else self).add_child(sprite)
		_pen.append({"sprite": sprite, "shown": "", "id": "", "base": "", "egg": false,
			"rng": RandomNumberGenerator.new(), "target": Vector3.ZERO, "pause": 0.0})
	for k in _pen.size():
		var p: Dictionary = _pen[k]
		var d: Dictionary = list[k + 1]
		var id := str(d.get("species", ""))
		var unknown: bool = d.get("unknown", false)
		var base := "" if unknown else String(d.get("sprite_base", ""))
		var sprite: DigimonSprite = p["sprite"]
		p["egg"] = d.get("is_egg", false)
		sprite.visible = not hidden
		var shown := "%s|%s|%s" % [id, base, unknown]
		if shown == p["shown"]:
			continue
		var new: bool = p["shown"] == ""
		p["shown"] = shown
		p["id"] = id
		p["base"] = base
		_draw_pen(p)
		sprite.play(&"anim_0")
		var rng: RandomNumberGenerator = p["rng"]
		rng.seed = ("%s|%d" % [id, k + 1]).hash()
		if new or not _changed.has(k + 1):  # one that changed form stays where it was
			sprite.position = Vector3(rng.randf_range(WALK_AREA.position.x, WALK_AREA.end.x), 0.0,
					rng.randf_range(WALK_AREA.position.y, WALK_AREA.end.y))
		p["target"] = sprite.position
		p["pause"] = rng.randf_range(1.0, 3.0)


## Draws one of the other Digimon as _show_art does (a pack, then the cache's sprite set, else the silhouette), but a
## sprite set the cache lacks is always extracted in the background, the silhouette shown meanwhile.
func _draw_pen(p: Dictionary) -> void:
	var id: String = p["id"]
	var base: String = p["base"]
	var sprite: DigimonSprite = p["sprite"]
	var art := art_packs().from_packs(id)
	if art.is_empty() and not base.is_empty():
		if not RomCache.has_all(PackedStringArray([base])) and RomCache.can_extract():
			_extract_later(base)
		else:
			art = ArtPacks.from_cache(base, RomCache.cache_dir)
	if art.is_empty() or art.has("error"):
		sprite.show_silhouette()
	else:
		sprite.show_art(art)


## The art packs, read from ArtPacks.packs_dir the first time they are needed.
func art_packs() -> ArtPacks:
	if _art_packs == null:
		_art_packs = ArtPacks.new()
		_art_packs.scan()
	return _art_packs


## Draws species `id` in ArtPacks' order: a pack, then the ROM cache's sprite set `base` (extracted when missing), else
## the silhouette. A pack that was skipped is told on the HUD. Extracting takes a quarter of a second or more: the
## first drawing waits for it (the farm is loading), but a sprite set met in play (an evolution, an egg, a hatching)
## is extracted in the background, the silhouette shown until _check_extractor draws the sprite.
func _show_art(id: String, base: String) -> void:
	_art_id = id
	_art_base = base
	var art := art_packs().from_packs(id)
	if art.is_empty() and not base.is_empty():
		var bases := PackedStringArray([base])
		if _drawn and not RomCache.has_all(bases) and RomCache.can_extract():
			_extract_later(base)
		else:
			# The cache may still hold the original sheet when the upscale is gone and the ROM cannot be extracted again.
			var extracted := RomCache.ensure(bases)
			art = _from_cache(base, extracted, RomCache.last_error)
	_drawn = true
	_draw(id, art)


## True while remake-extract runs in the background for a sprite set met in play.
func extracting() -> bool:
	return _extractor != null


## The cache's art for sprite set `base`, its problem told on the status line (with the extractor's error when the
## extraction failed).
func _from_cache(base: String, extracted: bool, error: String) -> Dictionary:
	var art := ArtPacks.from_cache(base, RomCache.cache_dir)
	if art.has("error"):
		_show_status(tr("NO_SPRITE") % [base, art["error"] if extracted else error])
	return art


func _extract_later(base: String) -> void:
	if _extractor != null:
		if not _queued.has(base):
			_queued.append(base)  # the extractors would write the same cache: this one waits
		return
	_extractor = Thread.new()
	_extractor.start(_extract.bind(base))


## On the extractor's thread: [base, ensure's result, its error].
func _extract(base: String) -> Array:
	var ok := RomCache.ensure(PackedStringArray([base]))
	return [base, ok, RomCache.last_error]


## Each frame: when the extraction is done, draws its sprite set if the Digimon still wants it, then starts the queued
## one.
func _check_extractor() -> void:
	if _extractor == null or _extractor.is_alive():
		return
	var result: Array = _extractor.wait_to_finish()
	_extractor = null
	var base: String = result[0]
	if base == _art_base and digimon != null:
		_draw(_art_id, _from_cache(base, result[1], result[2]))
	for p in _pen:
		if p["base"] == base:
			var art := ArtPacks.from_cache(base, RomCache.cache_dir)
			if art.has("error"):
				(p["sprite"] as DigimonSprite).show_silhouette()
			else:
				(p["sprite"] as DigimonSprite).show_art(art)
	if not _queued.is_empty():
		var next := _queued[0]
		_queued.remove_at(0)
		_extract_later(next)


func _notification(what: int) -> void:
	if what == NOTIFICATION_PREDELETE and _extractor != null:
		_extractor.wait_to_finish()  # remake-extract may be writing the cache


## Draws `art` (from_packs or from_cache), else the silhouette of species `id`.
func _draw(id: String, art: Dictionary) -> void:
	_tell_pack_problems()
	if art.is_empty() or art.has("error"):
		digimon.show_silhouette()
		current_species = "silhouette:" + id
	else:
		digimon.show_art(art)
		current_species = "pack:%s:%s" % [art["folder"], id] if art["source"] == "pack" else _art_base


## The problems of the art packs not shown yet: the first on the HUD (with how many more), all in the log.
func _tell_pack_problems() -> void:
	var problems := art_packs().problems
	if _told >= problems.size():
		return
	var fresh := problems.slice(_told)
	_told = problems.size()
	for line in fresh.slice(1):
		push_warning("farm: art pack: " + line)
	var text: String = tr("PACK_PROBLEM") % fresh[0]
	show_notice(text if fresh.size() == 1 else text + " " + tr("PACK_MORE") % (fresh.size() - 1))


func _process(delta: float) -> void:
	_check_extractor()
	if _day_left > 0.0:
		_day_left -= delta
		if _day_left <= 0.0 and day_label:
			day_label.visible = false
	if _bridge != null:
		_error_check -= delta
		if _error_check <= 0.0:
			_error_check = 0.5
			var error := _bridge.last_error()
			if not error.is_empty():
				_show_status(tr("NO_GAME") % error)
	if not wander or digimon == null:
		return
	_walk_pen(delta)
	if current_species.is_empty() or _egg_on_farm():
		return
	if _walk_to_food(0, digimon, delta):
		_target = digimon.position
		return
	if _pause > 0.0:
		_pause -= delta
		return
	var to := _target - digimon.position
	var step := SPEED * delta
	if to.length() <= step:
		digimon.position = _target
		_pause = _rng.randf_range(1.0, 3.0)
		_target = _next_point(0, _rng, digimon.position)
		return
	digimon.position += to.normalized() * step
	digimon.look(to.x)


## The other Digimon's walks, as the first one's: to a drawn point, a pause, the next point. An egg does not walk.
func _walk_pen(delta: float) -> void:
	for k in _pen.size():
		var p: Dictionary = _pen[k]
		if p["egg"]:
			continue
		var sprite: DigimonSprite = p["sprite"]
		if _walk_to_food(k + 1, sprite, delta):
			p["target"] = sprite.position
			continue
		if p["pause"] > 0.0:
			p["pause"] -= delta
			continue
		var rng: RandomNumberGenerator = p["rng"]
		var to: Vector3 = p["target"] - sprite.position
		var step := SPEED * delta
		if to.length() <= step:
			sprite.position = p["target"]
			p["pause"] = rng.randf_range(1.0, 3.0)
			p["target"] = _next_point(k + 1, rng, sprite.position)
			continue
		sprite.position += to.normalized() * step
		sprite.look(to.x)


## How many times faster than at 1x the farm's clock runs: who is called to eat keeps up with it. Never slower: at a
## slower clock it only arrives earlier.
func _pace() -> float:
	if _core == null:
		return 1.0
	return SKIP_PACE if _core.skipping() else maxf(_core.time_scale, 1.0)


## Takes farm.digimon[index] to the food it eats, on the side it comes from, and keeps it there, looking at it. False when it
## is not eating, or its food is not where it is.
func _walk_to_food(index: int, sprite: DigimonSprite, delta: float) -> bool:
	var list: Array = last_snapshot.get("digimon", [])
	if mess == null or plots == null or index >= list.size() or not list[index].get("eating", false):
		return false
	var food := mess.food_of(index)
	var cage := _cage_of(index)
	if food == Vector3.INF or plots.outside(cage, [food]):
		return false
	var side := 1.0 if sprite.position.x > food.x else -1.0
	var to := food + BESIDE * Vector3(side, 1.0, 1.0)
	var step := TO_FOOD * _pace() * delta
	while step > 0.0 and sprite.position != to:
		var next := plots.way(cage, sprite.position, to)
		var far := sprite.position.distance_to(next)
		sprite.look(next.x - sprite.position.x)
		sprite.position = next if far <= step else sprite.position.move_toward(next, step)
		step -= far
	if sprite.position == to:
		sprite.look(-side)
	return true


## An egg does not walk.
func _egg_on_farm() -> bool:
	var list: Array = last_snapshot.get("digimon", [])
	return not list.is_empty() and list[0].get("is_egg", false)


func _emit_time(minute: int) -> void:
	minute_of_day = minute
	if minute != _last_minute:
		_last_minute = minute
		time_changed.emit(minute)


func _show_status(text: String) -> void:
	if status_label:
		status_label.text = text
		status_label.visible = not text.is_empty()
	if not text.is_empty():
		push_warning("farm: " + text)
