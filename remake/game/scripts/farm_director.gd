class_name FarmDirector
extends Node
## Turns the farm's snapshots (FarmCore, or the recompiled game's through OracleBridge) into the scene: which Digimon
## stands on the farm, drawn from an art pack, the local upscale or the original sheet (ArtPacks), and the time of day
## for the light. The Digimon wanders inside the fence; the walk is seeded by its species ID, so the same species
## always takes the same path.

signal time_changed(minute_of_day: int)

const SPEED := 0.6  ## metres a second
const WALK_AREA := Rect2(-10.0, -6.0, 20.0, 12.0)  ## inside the 24 x 16 m fence, 2 m from it
## The farm of the slice save, for pictures without the game (--offline).
const DEMO_SNAPSHOT := {"minute_of_day": 530, "minutes": 530, "scene": 3, "year": 0, "money": 10000, "days": 0,
		"digimon": [{"species": "botamon", "name": "BOTAMON", "sprite_base": "m007_botamon", "stage": 1, "satiety": 4,
			"hp": 320, "tp": 11, "max_hp": 320, "max_tp": 11, "attack": 10, "defense": 11, "wisdom": 11,
			"speed": 11, "injured": false, "sick": false, "near_death": false}]}

@export var digimon: DigimonSprite
@export var status_label: Label
@export var sheet: StatusMenu  ## kept in step with every snapshot while it is open
@export var day_label: Label  ## "Day N" for 2 seconds when a day starts on the core's farm

## What the Digimon shows: its sprite set in the ROM cache ("m007_botamon"), "pack:<folder>:<species ID>" or
## "silhouette:<species ID>"; "" with no Digimon.
var current_species := ""
var last_snapshot := {}  ## the latest snapshot applied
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
var _rng := RandomNumberGenerator.new()
var _target := Vector3.ZERO
var _pause := 0.0
var _error_check := 0.0
var _log: FileAccess
var _shown := ""  ## the species, sprite set and unknown flag of the Digimon drawn
var _art_packs: ArtPacks
var _told := 0  ## lines of art_packs().problems already shown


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
## farm without saving when save_dir is empty. Names and sprites come from the ROM cache's base layer (made with the
## slice Digimon's sprite set when it is missing). Returns FarmCore.start's summary ({} without a save_dir).
func connect_core(core: FarmCore, save_dir := "") -> Dictionary:
	_core = core
	var slice_base := String(DEMO_SNAPSHOT["digimon"][0]["sprite_base"])
	if RomCache.ensure(PackedStringArray([slice_base])):
		core.species_json = ProjectSettings.globalize_path(RomCache.CACHE.path_join("data/species.json"))
	if not core.snapshot_updated.is_connected(apply_snapshot):
		core.snapshot_updated.connect(apply_snapshot)
	if not core.event.is_connected(_on_core_event):
		core.event.connect(_on_core_event)
	if not core.save_failed.is_connected(_on_save_failed):
		core.save_failed.connect(_on_save_failed)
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


func _on_core_event(kind: String, _digimon: int) -> void:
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
	var list: Array = s.get("digimon", [])
	if sheet and not list.is_empty():
		sheet.refresh(list[0], minute_of_day, day_index(s))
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
	_emit_time(force_minute if force_minute >= 0 else int(s.get("minute_of_day", 0)))
	var list: Array = s.get("digimon", [])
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
		return
	_shown = shown
	_show_art(id, base)
	digimon.play(&"anim_0")
	digimon.visible = not hidden
	_rng.seed = str(d.get("species", "")).hash()
	_target = digimon.position
	_pause = _rng.randf_range(1.0, 3.0)


## The art packs, read from ArtPacks.packs_dir the first time a Digimon is drawn.
func art_packs() -> ArtPacks:
	if _art_packs == null:
		_art_packs = ArtPacks.new()
		_art_packs.scan()
	return _art_packs


## Draws species `id` in ArtPacks' order: a pack, then the ROM cache's sprite set `base` (extracted when missing), else
## the silhouette. A pack that was skipped is told on the HUD.
func _show_art(id: String, base: String) -> void:
	var art := art_packs().from_packs(id)
	if art.is_empty() and not base.is_empty():
		# The cache may still hold the original sheet when the upscale is gone and the ROM cannot be extracted again.
		var extracted := RomCache.ensure(PackedStringArray([base]))
		art = ArtPacks.from_cache(base, RomCache.CACHE)
		if art.has("error"):
			_show_status(tr("NO_SPRITE") % [base, art["error"] if extracted else RomCache.last_error])
	_tell_pack_problems()
	if art.is_empty() or art.has("error"):
		digimon.show_silhouette()
		current_species = "silhouette:" + id
	else:
		digimon.show_art(art)
		current_species = "pack:%s:%s" % [art["folder"], id] if art["source"] == "pack" else base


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
	if not wander or digimon == null or current_species.is_empty():
		return
	if _pause > 0.0:
		_pause -= delta
		return
	var to := _target - digimon.position
	var step := SPEED * delta
	if to.length() <= step:
		digimon.position = _target
		_pause = _rng.randf_range(1.0, 3.0)
		_target = Vector3(_rng.randf_range(WALK_AREA.position.x, WALK_AREA.end.x), 0.0,
				_rng.randf_range(WALK_AREA.position.y, WALK_AREA.end.y))
		return
	digimon.position += to.normalized() * step
	if absf(to.x) > 0.01:
		digimon.flip_h = to.x < 0.0  # the sheets face right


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
