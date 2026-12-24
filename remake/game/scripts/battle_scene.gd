class_name BattleScene
extends Node3D
## A battle on screen (docs/desenho-remake-batalha.md, "A cena"; docs/plano-remake-batalha.md, task 18): the core's
## arena of 16 x 10 units (16 of the original's pixels each) as 8 x 5 m of ground, the fighters' HD sprites standing
## on it as on the farm, with the farm's kind of camera; HP and TP bars over each fighter, damage numbers that rise
## (bigger for a critical), a burst of particles in the move's element, the last five lines of the battle, the clock,
## 1x/2x/4x (R or a shoulder button) and Skip. At the end FarmCore.finish_battle changes the farm and BattleResult
## shows what it did; Continue sends finished. The environment rides on the camera (no WorldEnvironment), so the scene
## can open over the farm, hidden meanwhile, without two of them.

signal finished(result: Dictionary)

const METERS_PER_UNIT := 0.5  ## a core unit is 16 original pixels; an original texel is 1/32 m
const ARENA_UNITS := Vector2(16.0, 10.0)  ## remake/core/battle.cpp, Pace::width and height
const SPEEDS := [1, 2, 4]
const LOG_LINES := 5
const NUMBER_SECONDS := 0.9
const BURST_SECONDS := 0.7
const ELEMENT_COLORS := {"none": Color(1.0, 0.95, 0.8), "heat": Color(1.0, 0.45, 0.15), "cold": Color(0.55, 0.85, 1.0),
		"thunder": Color(1.0, 0.92, 0.3), "light": Color(1.0, 1.0, 0.85), "darkness": Color(0.6, 0.35, 0.9)}

## The battle being shown (a child of the scene once started; the scene plays it, not its own _process).
var battle: BattleCore

@onready var _camera: Camera3D = $Camera
@onready var _fighters: Node3D = $Fighters
@onready var _effects: Node3D = $Effects
@onready var _bars: Control = %Bars
@onready var _clock: Label = %Clock
@onready var _log_label: Label = %Log
@onready var _speed: Button = %Speed
@onready var _skip: Button = %Skip
@onready var _result_panel: BattleResult = %Result

var _core: FarmCore
var _offer: Dictionary = {}
var _result: Dictionary = {}
var _before := {}  ## the team's records before the battle: Digimon index -> snapshot entry
var _team_names := {}  ## Digimon index -> its name on the result screen
var _names: Array[String] = []  ## by fighter
var _sprites: Array[DigimonSprite] = []
var _bar_boxes: Array[Control] = []
var _numbers: Array = []  ## [Label3D, seconds left]
var _bursts: Array = []  ## [CPUParticles3D, seconds left]
var _log: Array[String] = []
var _art: ArtPacks


func _ready() -> void:
	_speed.pressed.connect(cycle_speed)
	_skip.pressed.connect(skip)
	_result_panel.continued.connect(func() -> void: finished.emit(_result))
	_speed.focus_neighbor_right = _speed.get_path_to(_skip)
	_skip.focus_neighbor_left = _skip.get_path_to(_speed)


## Shows `battle` (just begun by FarmCore.begin_battle for `offer`) and plays it from the next frame.
func start(core: FarmCore, a_battle: BattleCore, offer: Dictionary) -> void:
	_core = core
	battle = a_battle
	_offer = offer
	add_child(battle)
	battle.set_process(false)
	battle.battle_event.connect(_on_event)
	battle.battle_over.connect(_on_over)
	var records: Array = core.snapshot().get("digimon", [])
	var fighters: Array = battle.snapshot().get("fighters", [])
	for f: Dictionary in fighters:
		_names.append(GrowthText.display_name(String(f["name"])))
	for i in records.size():
		_before[i] = records[i]
		_team_names[i] = GrowthText.display_name(String(records[i].get("name", records[i].get("species", ""))))
	for f: Dictionary in fighters:
		var sprite := DigimonSprite.new()
		var art := _art_for(String(f["species"]), String(f["sprite_base"]))
		if art.is_empty() or art.has("error"):
			sprite.show_silhouette()
		else:
			sprite.show_art(art)
		_fighters.add_child(sprite)
		_sprites.append(sprite)
		var box := _bar_box()
		_bars.add_child(box)
		_bar_boxes.append(box)
	_speed.text = tr("SPEED_N") % battle.speed
	_skip.text = tr("SKIP")
	_skip.grab_focus()
	_refresh()


## Plays `delta` seconds of the battle at its speed and moves what is on screen.
func advance(delta: float) -> void:
	if battle == null:
		return
	battle.advance(delta)
	_age(delta)
	_refresh()


func _process(delta: float) -> void:
	advance(delta)


## 1x, 2x, 4x, 1x...
func cycle_speed() -> void:
	if battle == null:
		return
	battle.speed = SPEEDS[(SPEEDS.find(battle.speed) + 1) % SPEEDS.size()]
	_speed.text = tr("SPEED_N") % battle.speed


## To the end at once (the same end as playing it: the battle does not depend on the frames).
func skip() -> void:
	if battle != null and not battle.is_over():
		battle.skip()
		_refresh()


## FarmCore.finish_battle's answer, once the battle is over; {} before.
func result() -> Dictionary:
	return _result


## What the screen shows: counts of what is drawn, the texts, and the result screen's texts.
func shown() -> Dictionary:
	return {"fighters": _names.size(), "sprites": _sprites.size(), "bars": _bar_boxes.size(), "clock": _clock.text,
		"speed": battle.speed if battle != null else 1, "over": battle != null and battle.is_over(),
		"log": Array(_log), "numbers": _numbers.size(), "result": _result_panel.shown()}


## The log's line for a battle event.
func event_line(e: Dictionary) -> String:
	var actor := _name_of(int(e.get("actor", -1)))
	var target := _name_of(int(e.get("target", -1)))
	var move := String(e.get("move_name", ""))
	match String(e.get("kind", "")):
		"hit":
			var amount := int(e["amount"])
			var line: String
			if int(e["actor"]) < 0:
				line = tr("LOG_HURT") % [target, amount]
			elif move.is_empty():
				line = tr("LOG_HIT") % [actor, target, amount]
			else:
				line = tr("LOG_MOVE_HIT") % [actor, move, target, amount]
			return line + (tr("LOG_CRITICAL") if e.get("critical", false) else "")
		"no_damage":
			return tr("LOG_NO_DAMAGE") % [actor, target]
		"support":
			return tr("LOG_SUPPORT") % [actor, move if not move.is_empty() else "SP"]
		"status":
			return tr("LOG_STATUS") % target
		"fell":
			return tr("LOG_FELL") % target
		"time_up":
			return tr("LOG_TIME_UP")
		"end":
			return tr("RESULT_VICTORY") if int(e.get("amount", 1)) == 0 else tr("RESULT_DEFEAT")
	return ""


func _input(event: InputEvent) -> void:
	if battle == null or _result_panel.visible:
		return
	if event.is_action_pressed("battle_speed"):
		cycle_speed()
		get_viewport().set_input_as_handled()


func _name_of(fighter: int) -> String:
	return _names[fighter] if fighter >= 0 and fighter < _names.size() else ""


func _on_event(e: Dictionary) -> void:
	var line := event_line(e)
	if not line.is_empty():
		_log.append(line)
		while _log.size() > LOG_LINES:
			_log.pop_front()
		_log_label.text = "\n".join(_log)
	var target := int(e.get("target", -1))
	if target < 0 or target >= _sprites.size():
		return
	if e["kind"] == "hit" or e["kind"] == "no_damage":
		_number(target, int(e["amount"]) if e["kind"] == "hit" else 0, e.get("critical", false))
		if int(e.get("actor", -1)) >= 0:
			_burst(target, String(e.get("element", "none")))


func _on_over(_end: Dictionary) -> void:
	_result = _core.finish_battle(battle)
	_refresh()
	var names := {}
	for f: Dictionary in _result.get("fighters", []):
		names[int(f["digimon"])] = _team_names.get(int(f["digimon"]), "?")
	_result_panel.show_result(_result, _before, names, _offer)


## A number over the fighter that rises and fades (NUMBER_SECONDS); bigger for a critical.
func _number(fighter: int, amount: int, critical: bool) -> void:
	var label := Label3D.new()
	label.text = str(amount) if amount > 0 else tr("LOG_MISS")
	label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	label.no_depth_test = true
	label.font_size = 64 if critical else 44
	label.outline_size = 12
	label.modulate = Color(1.0, 0.85, 0.3) if critical else Color(1, 1, 1)
	label.pixel_size = 0.004
	label.position = _top_of(fighter) + Vector3(0, 0.1, 0)
	_effects.add_child(label)
	_numbers.append([label, NUMBER_SECONDS])


## A short burst of sparks in the move's element at the fighter.
func _burst(fighter: int, element: String) -> void:
	var burst := CPUParticles3D.new()
	var mesh := SphereMesh.new()
	mesh.radius = 0.04
	mesh.height = 0.08
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.albedo_color = ELEMENT_COLORS.get(element, ELEMENT_COLORS["none"])
	material.emission_enabled = true
	material.emission = material.albedo_color
	mesh.material = material
	burst.mesh = mesh
	burst.amount = 24
	burst.lifetime = BURST_SECONDS
	burst.one_shot = true
	burst.explosiveness = 1.0
	burst.direction = Vector3(0, 1, 0)
	burst.spread = 70.0
	burst.initial_velocity_min = 1.5
	burst.initial_velocity_max = 3.0
	burst.gravity = Vector3(0, -6, 0)
	burst.position = _sprites[fighter].position + Vector3(0, 0.5, 0)
	_effects.add_child(burst)
	burst.emitting = true
	_bursts.append([burst, BURST_SECONDS])


## Numbers rise and fade; spent bursts go.
func _age(delta: float) -> void:
	for n in _numbers:
		n[1] -= delta
		var label: Label3D = n[0]
		label.position.y += delta * 0.8
		label.modulate.a = clampf(n[1] / NUMBER_SECONDS, 0.0, 1.0)
	for b in _bursts:
		b[1] -= delta
	for list in [_numbers, _bursts]:
		for k in range(list.size() - 1, -1, -1):
			if list[k][1] <= 0.0:
				list[k][0].queue_free()
				list.remove_at(k)


func _refresh() -> void:
	if battle == null:
		return
	var s := battle.snapshot()
	var seconds := int(s.get("seconds_left", 0))
	_clock.text = "%d:%02d" % [seconds / 60, seconds % 60]
	var fighters: Array = s.get("fighters", [])
	for i in mini(fighters.size(), _sprites.size()):
		var f: Dictionary = fighters[i]
		var sprite := _sprites[i]
		sprite.position = _arena_point(float(f["x"]), float(f["y"]))
		sprite.play_pose(String(f["anim"]))
		sprite.flip_h = _foe_x(fighters, i) < float(f["x"])  # the sheets face right
		sprite.modulate = Color(1, 1, 1, 0.55) if f.get("down", false) else Color(1, 1, 1, 1)
		var box := _bar_boxes[i]
		var hp: ProgressBar = box.get_child(0)
		var tp: ProgressBar = box.get_child(1)
		hp.max_value = maxi(1, int(f["max_hp"]))
		hp.value = int(f["hp"])
		tp.max_value = maxi(1, int(f["max_tp"]))
		tp.value = int(f["tp"])
		var at := _camera.unproject_position(_top_of(i))
		box.position = at - Vector2(box.size.x / 2.0, box.size.y + 6.0)
		# a tall model's top may be off the screen: the bars stay in it, under the clock
		box.position = box.position.clamp(Vector2(8, 96), _bars.size - box.size - Vector2(8, 8))
		box.visible = not _camera.is_position_behind(_top_of(i))


## The mean x of the fighter's living foes (its own x when none is left).
func _foe_x(fighters: Array, i: int) -> float:
	var side := int(fighters[i]["side"])
	var sum := 0.0
	var count := 0
	for f: Dictionary in fighters:
		if int(f["side"]) != side and not f.get("down", false):
			sum += float(f["x"])
			count += 1
	return sum / count if count > 0 else float(fighters[i]["x"])


func _arena_point(x: float, y: float) -> Vector3:
	return Vector3((x - ARENA_UNITS.x / 2.0) * METERS_PER_UNIT, 0.0, (y - ARENA_UNITS.y / 2.0) * METERS_PER_UNIT)


## The top of the fighter's sprite, in the world.
func _top_of(fighter: int) -> Vector3:
	var sprite := _sprites[fighter]
	var top := 1.0
	if sprite.sprite_frames != null:
		top = maxf(0.3, sprite.get_aabb().end.y)
	return sprite.position + Vector3(0, top, 0)


func _bar_box() -> Control:
	var box := VBoxContainer.new()
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.add_theme_constant_override("separation", 2)
	for color in [Color(0.35, 0.85, 0.4), Color(0.35, 0.6, 1.0)]:
		var bar := ProgressBar.new()
		bar.show_percentage = false
		bar.custom_minimum_size = Vector2(120, 10)
		bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var fill := StyleBoxFlat.new()
		fill.bg_color = color
		var back := StyleBoxFlat.new()
		back.bg_color = Color(0.05, 0.06, 0.1, 0.8)
		bar.add_theme_stylebox_override("fill", fill)
		bar.add_theme_stylebox_override("background", back)
		box.add_child(bar)
	box.size = box.get_combined_minimum_size()
	return box


## The species' art: a pack, else the ROM cache (extracted before the scene opens, by the farm); {} without either.
func _art_for(id: String, sprite_base: String) -> Dictionary:
	if _art == null:
		_art = ArtPacks.new()
		_art.scan()
	var art := _art.from_packs(id)
	if art.is_empty() and not sprite_base.is_empty():
		art = ArtPacks.from_cache(sprite_base, RomCache.cache_dir)
	return art
