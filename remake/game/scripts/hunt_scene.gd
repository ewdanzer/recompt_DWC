class_name HuntScene
extends Node3D
## A hunt on screen (docs/desenho-remake-caca.md, "Como fica", "Escolhas do remake" and "Revisão de 2026-12-25";
## docs/plano-remake-caca.md, tasks 12 and 18): the gate's field (FieldBuilder), the tamer (a simple figure that the
## stick or WASD walks, the camera following it as the farm's does) with the partner at its heels, the wild Digimon of
## HuntCore wandering on it, the aim (the nearest one in front, L/R or a click for another) and A: at a wild one
## standing, the fight (HuntCore.fight on the battle's scene, over the field hidden meanwhile; the hunt's clock waits for
## it); at one down, or a Baby (which does not fight), the scan: a ring of light rises over it for a second and it goes to
## the card. The HUD: the target's name, HP and why A cannot act, the partner, the hunt's clock and the card. B or Start
## open the menu ("End the hunt?"); the end (the time up, or the menu's Yes) opens HuntEnd, whose Back sends finished.
## The environment rides on the camera, as in the battle, so the scene can open over the farm.

## The end screen's result (task 13), for the farm.
signal finished(result: Dictionary)

const TAMER_SPEED := 4.0  ## metres a second (invented)
const REACH_M := 4.0  ## fight and scan reach (invented: docs/desenho-remake-caca.md, "Revisão de 2026-12-25")
const SIGHT_M := 16.0  ## no target past this (invented)
const FRONT_COS := 0.5  ## "in front": within 60 degrees of the tamer's facing (invented)
const SCARED_SECONDS := 2.0  ## a hasty or coward one near the tamer runs this long (invented)
const RAN_SECONDS := 3.0  ## the wild one runs after a fight it was not beaten in ("Revisão de 2026-12-25")
const SCAN_FRAMES := 60  ## the scan's light: 1 s at 60 Hz ("Revisão de 2026-12-25")
const PARTNER_BEHIND_M := 1.5  ## the partner's place behind the tamer (invented)
const FLEE_SPEED := 3.0
const FLEE_NATURES := [2, 7]  ## hasty and coward (docs/rom-facts.md, "Natureza": text 452 + n)
const FLEE_FROM_M := 4.0
const MESSAGE_SECONDS := 2.0
const CAMERA_OFFSET := Vector3(0, 8.03007, 11.4682)  ## the farm's camera
## HuntCore.action's refusals shown under the target; the others (busy, over, caught) show nothing.
const REFUSALS := {"too_strong": "HUNT_TOO_STRONG", "partner_down": "HUNT_PARTNER_REST", "card_full": "HUNT_CARD_FULL",
		"no_partner": "HUNT_NO_PARTNER", "no_data": "GATE_NONE"}
const AIM_COLORS := {"fight": Color(1, 1, 1), "scan": Color(0.45, 0.9, 1.0), "": Color(1, 0.3, 0.25)}

## For the tests and the acceptance: {"move": Vector2, "act": bool, "next_target": bool}, read in place of the
## controller and the keyboard; empty reads them.
var input_override := {}
## Whether the wild Digimon walk by themselves (the tests stop them to place them).
var wander := true

@onready var _camera: Camera3D = $Camera
@onready var _world: Node3D = $World
@onready var _wild_root: Node3D = $Wild
@onready var _tamer: Node3D = $Tamer
@onready var _hud: CanvasLayer = $Hud
@onready var _clock: Label = %Clock
@onready var _gate_label: Label = %Gate
@onready var _slots: HBoxContainer = %Slots
@onready var _card: Label = %Card
@onready var _target_box: VBoxContainer = %Target
@onready var _target_name: Label = %TargetName
@onready var _target_hp: ProgressBar = %TargetHp
@onready var _action_label: Label = %ActionRefusal
@onready var _partner_box: VBoxContainer = %Partner
@onready var _partner_name: Label = %PartnerName
@onready var _partner_state: Label = %PartnerState
@onready var _hint: Label = %Hint
@onready var _menu: PanelContainer = %Menu
@onready var _yes: Button = %Yes
@onready var _no: Button = %No
@onready var _end_screen: HuntEnd = $Hud/HuntEnd

var hunt: HuntCore
var _core: FarmCore
var _gate: Dictionary = {}
var _field: Node3D
var _art: ArtPacks
var _rng := RandomNumberGenerator.new()
## One per wild Digimon of the hunt's snapshot, in its order: {sprite, stage, nature, speed, goal, pause, flee, away,
## caught, down, moving}
var _wild: Array[Dictionary] = []
var _partner: DigimonSprite
var _facing := Vector2(1, 0)
var _target := -1
var _manual := false  ## the target was chosen (L/R, a click): kept while it stays in sight
var _act_was := false
var _next_was := false
var _fight: BattleScene  ## the fight on screen, while there is one
var _fight_wild := -1
var _scan_wild := -1
var _scan_frames := 0  ## left of the scan's light
var _message := ""
var _message_left := 0.0
var _ended := ""  ## "time" or "left" once the hunt is over
var _aim: MeshInstance3D
var _scan_mark: MeshInstance3D


func _ready() -> void:
	_yes.pressed.connect(answer_menu.bind(true))
	_no.pressed.connect(answer_menu.bind(false))
	_yes.focus_neighbor_right = _yes.get_path_to(_no)
	_no.focus_neighbor_left = _no.get_path_to(_yes)
	_end_screen.finished.connect(func(result: Dictionary) -> void: finished.emit(result))
	_aim = _ring_mesh(Color(1, 1, 1, 0.9))
	_scan_mark = _ring_mesh(Color(0.45, 0.9, 1.0, 0.95))


## Shows `a_hunt` (FarmCore.begin_hunt) at `gate` (a row of FarmCore.gates): the field, the tamer at its middle, the wild
## Digimon spread from the gate's seed.
func start(core: FarmCore, a_hunt: HuntCore, gate: Dictionary) -> void:
	_core = core
	hunt = a_hunt
	_gate = gate
	if hunt.get_parent() == null:
		add_child(hunt)
	hunt.set_process(false)
	var snap := hunt.snapshot()
	var id := String(snap.get("gate", gate.get("id", "")))
	var night := bool(snap.get("night", gate.get("night", false)))
	_field = FieldBuilder.build(String(gate.get("terrain", "")), hash(id), night)
	_world.add_child(_field)
	_camera.environment = FieldBuilder.environment(String(_field.get_meta("theme")), night)
	_gate_label.text = String(gate.get("name", id))
	var wild: Array = snap.get("wild", [])
	var species := PackedStringArray()
	for w: Dictionary in wild:
		species.append(String(w["species"]))
	_rng.seed = hash("%s|%s" % [id, ",".join(species)])
	for w: Dictionary in wild:
		var sprite := DigimonSprite.new()
		var art := _art_for(String(w["species"]), String(w.get("sprite_base", "")))
		if art.is_empty() or art.has("error"):
			sprite.show_silhouette()
		else:
			sprite.show_art(art)
		var place := Vector2.ZERO
		while place.length() < FieldBuilder.CLEAR_RADIUS + 2.0:
			place = _random_point()
		sprite.position = Vector3(place.x, 0, place.y)
		_wild_root.add_child(sprite)
		var stage := int(w["stage"])
		_wild.append({"sprite": sprite, "stage": stage, "nature": int(w.get("nature", 0)), "speed": 0.4 + 0.2 * stage,
			"goal": _random_point(), "pause": _rng.randf_range(0.0, 2.0), "flee": 0.0, "away": Vector2.ZERO,
			"caught": bool(w.get("caught", false)), "down": bool(w.get("down", false)), "moving": 0.0})
	var partner: Dictionary = snap.get("partner", {})
	_partner = DigimonSprite.new()
	var partner_art := _art_for(String(partner.get("species", "")), String(partner.get("sprite_base", "")))
	if partner_art.is_empty() or partner_art.has("error"):
		_partner.show_silhouette()
	else:
		_partner.show_art(partner_art)
	add_child(_partner)
	for i in int(snap.get("card_slots", 5)):
		var slot := ColorRect.new()
		slot.custom_minimum_size = Vector2(30, 30)
		_slots.add_child(slot)
	set_tamer(Vector2.ZERO, Vector2(1, 0))
	_update_hud()


## The wild Digimon's sprites, in the order of the hunt's snapshot.
func wild_sprites() -> Array[DigimonSprite]:
	var out: Array[DigimonSprite] = []
	for w in _wild:
		out.append(w["sprite"])
	return out


## Puts the tamer at `at` (metres on the field) facing `facing`, its partner PARTNER_BEHIND_M behind it.
func set_tamer(at: Vector2, facing: Vector2) -> void:
	_tamer.position = Vector3(at.x, 0, at.y)
	if facing.length() > 0.01:
		_facing = facing.normalized()
	_tamer.rotation.y = atan2(-_facing.y, _facing.x)
	_camera.position = _tamer.position + CAMERA_OFFSET
	if _partner != null:
		_partner.position = _tamer.position - Vector3(_facing.x, 0, _facing.y) * PARTNER_BEHIND_M


## The menu's answer: Yes ends the hunt, No goes back to it.
func answer_menu(yes: bool) -> void:
	if not _menu.visible:
		return
	_menu.visible = false
	if yes:
		_end("left")


## The fight on screen, while there is one (for the tests and the acceptance).
func fight_scene() -> BattleScene:
	return _fight


## What the player sees, for the tests.
func shown() -> Dictionary:
	var snap := hunt.snapshot() if hunt != null else {}
	var act := _action() if hunt != null else ["", ""]
	return {"theme": String(_field.get_meta("theme")) if _field else "", "wild_count": _wild_count(),
		"tamer": Vector2(_tamer.position.x, _tamer.position.z), "target": _target, "action": act[0],
		"action_refusal": act[1], "partner": snap.get("partner", {}),
		"partner_at": Vector2(_partner.position.x, _partner.position.z) if _partner else Vector2.ZERO,
		"fight_open": _fight != null, "scanning": _scan_frames > 0, "clock": _clock_text(),
		"card": (snap.get("card", []) as Array).size(), "menu_visible": _menu.visible, "menu_text": tr("HUNT_END_ASK"),
		"end": _ended, "end_text": _end_screen.shown()["title"] if _end_screen.visible else "", "hint": _hint.text}


func _process(delta: float) -> void:
	if hunt == null or not _ended.is_empty() or _fight != null:
		return
	if not _menu.visible:
		hunt.advance(delta)
	if hunt.is_over():
		_end("time")
		return
	if _message_left > 0.0:
		_message_left -= delta
	_update_hud()


func _physics_process(delta: float) -> void:
	if hunt == null or not _ended.is_empty() or _menu.visible or _fight != null:
		return
	var input := _read_input()
	var act_now := bool(input.get("act", false))
	var pressed := act_now and not _act_was
	_act_was = act_now
	var next_now := bool(input.get("next_target", false))
	var next_pressed := next_now and not _next_was
	_next_was = next_now
	if _scan_frames > 0:
		_scan_frames -= 1
		if _scan_frames == 0:
			_scanned()
	else:
		_walk_tamer(input.get("move", Vector2.ZERO), delta)
		_aim_at(next_pressed)
		if pressed:
			_act()
	_walk_partner(delta)
	_walk_wild(delta)
	_place_marks()


func _unhandled_input(event: InputEvent) -> void:
	if hunt == null or not _ended.is_empty() or _fight != null:
		return
	if _menu.visible:
		if event.is_action_pressed("ui_cancel") or event.is_action_pressed("hunt_menu"):
			answer_menu(false)
			get_viewport().set_input_as_handled()
		return
	if event.is_action_pressed("hunt_menu") or event.is_action_pressed("ui_cancel"):
		_open_menu()
		get_viewport().set_input_as_handled()
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT \
			and _scan_frames == 0:
		var hit := _wild_at(event.position)
		if hit >= 0:
			_target = hit
			_manual = true
			get_viewport().set_input_as_handled()


func _read_input() -> Dictionary:
	if not input_override.is_empty():
		return input_override
	return {"move": Input.get_vector("hunt_left", "hunt_right", "hunt_up", "hunt_down"),
		"act": Input.is_action_pressed("hunt_act"), "next_target": Input.is_action_pressed("hunt_target")}


func _open_menu() -> void:
	_menu.visible = true
	_no.grab_focus()


## The hunt is over: "time" (its minutes ran out) or "left" (the menu). The end of the hunt shows what was caught.
func _end(reason: String) -> void:
	if not _ended.is_empty():
		return
	_ended = reason
	if _scan_frames > 0:
		_scan_frames = 0
		_scanned()
	_menu.visible = false
	_aim.visible = false
	_scan_mark.visible = false
	for part: Control in [$Hud/Top, _target_box, _partner_box, _hint]:
		part.visible = false
	_end_screen.open(_core, hunt, reason)


func _walk_tamer(move: Vector2, delta: float) -> void:
	if move.length() > 1.0:
		move = move.normalized()
	if move.length() < 0.2:
		return
	var at := Vector2(_tamer.position.x, _tamer.position.z) + move * TAMER_SPEED * delta
	at = at.clamp(-FieldBuilder.SIZE / 2.0 + Vector2.ONE, FieldBuilder.SIZE / 2.0 - Vector2.ONE)
	set_tamer(at, move)


## The target: the one chosen (L/R, or a click on any one in sight) while it stays in sight, else the nearest in front;
## L/R pass to the next in front.
func _aim_at(next: bool) -> void:
	var near := _in_front()
	if not (_manual and _in_sight(_target)):
		_manual = false
		_target = near[0] if not near.is_empty() else -1
	if next and not near.is_empty():
		_target = near[(near.find(_target) + 1) % near.size()]
		_manual = true


## The wild Digimon in front of the tamer and in sight, the nearest first.
func _in_front() -> Array:
	var at := Vector2(_tamer.position.x, _tamer.position.z)
	var out := []
	for i in _wild.size():
		if _wild[i]["caught"]:
			continue
		var d := _place(i) - at
		if d.length() < 0.01 or d.length() > SIGHT_M or d.normalized().dot(_facing) < FRONT_COS:
			continue
		out.append(i)
	out.sort_custom(func(a: int, b: int) -> bool: return (_place(a) - at).length() < (_place(b) - at).length())
	return out


func _in_sight(i: int) -> bool:
	return i >= 0 and i < _wild.size() and not _wild[i]["caught"] \
		and (_place(i) - Vector2(_tamer.position.x, _tamer.position.z)).length() <= SIGHT_M


func _place(i: int) -> Vector2:
	var p: Vector3 = (_wild[i]["sprite"] as Node3D).position
	return Vector2(p.x, p.z)


## What A does at the target now and, when it cannot, why: ["fight" or "scan" or "", the text]. A wild one down, or one
## that cannot fight (a Baby), is scanned; one standing is fought; both within REACH_M.
func _action() -> Array:
	if _target < 0 or _target >= _wild.size() or _fight != null or _scan_frames > 0:
		return ["", ""]
	var wild: Array = hunt.snapshot().get("wild", [])
	if _target >= wild.size():
		return ["", ""]
	var w: Dictionary = wild[_target]
	var want := "scan" if bool(w.get("down", false)) or not bool(w.get("can_fight", true)) else "fight"
	var refusal := String(hunt.action(_target).get(want, ""))
	if not refusal.is_empty():
		return ["", tr(REFUSALS[refusal]) if REFUSALS.has(refusal) else ""]
	if (_place(_target) - Vector2(_tamer.position.x, _tamer.position.z)).length() > REACH_M:
		return ["", tr("HUNT_TOO_FAR")]
	return [want, ""]


## A at the target: the fight, the scan, or why not.
func _act() -> void:
	var act := _action()
	if act[0] == "fight":
		_open_fight()
	elif act[0] == "scan":
		_start_scan()
	elif not String(act[1]).is_empty():
		_say(act[1])


## The fight with the target (HuntCore.fight) on the battle's scene; the field waits, hidden, under it.
func _open_fight() -> void:
	var battle := hunt.fight(_target)
	if battle == null:
		var refusal := hunt.last_refusal()
		_say(tr(REFUSALS[refusal]) if REFUSALS.has(refusal) else refusal)
		return
	_fight_wild = _target
	_fight = preload("res://scenes/battle.tscn").instantiate()
	add_child(_fight)
	_fight.start_hunt_fight(hunt, battle, _wild_name(_target))
	_fight.finished.connect(_on_fight_finished)
	_show_field(false)


## The fight's Continue (HuntCore.finish_fight's answer): the field again. The wild one beaten stays down to be scanned;
## otherwise it runs for RAN_SECONDS, and a fallen partner rests for the rest of the hunt.
func _on_fight_finished(result: Dictionary) -> void:
	var i := _fight_wild
	if _fight != null:
		_fight.queue_free()
	_fight = null
	_fight_wild = -1
	_show_field(true)
	_act_was = true  # the A that pressed Continue
	if i < 0 or i >= _wild.size() or bool(result.get("over", false)):  # the time is up: _process ends the hunt
		return
	var name := _wild_name(i)
	if bool(result.get("down", false)):
		_wild[i]["down"] = true
		_show_down(i)
		_say(tr("HUNT_SCAN_NOW") % name)
	else:
		_scare(i, RAN_SECONDS)
		_say(tr("HUNT_PARTNER_REST") if bool(result.get("partner_down", false)) else tr("HUNT_RAN_OFF") % name)
	_update_hud()


func _show_field(on: bool) -> void:
	for node: Node3D in [_world, _wild_root, _tamer, _partner]:
		node.visible = on
	_hud.visible = on
	if not on:
		_aim.visible = false
		_scan_mark.visible = false
	else:
		_camera.make_current()
		_place_marks()


## The target to the card (HuntCore.scan); its light rises for SCAN_FRAMES, then it is gone from the field.
func _start_scan() -> void:
	var refusal := hunt.scan(_target)
	if not refusal.is_empty():
		_say(tr(REFUSALS[refusal]) if REFUSALS.has(refusal) else "")
		return
	_scan_wild = _target
	_scan_frames = SCAN_FRAMES


func _scanned() -> void:
	if _scan_wild < 0 or _scan_wild >= _wild.size():
		return
	var w: Dictionary = _wild[_scan_wild]
	w["caught"] = true
	(w["sprite"] as Node3D).visible = false
	_say(tr("HUNT_CAUGHT") % _wild_name(_scan_wild))
	_scan_wild = -1
	_target = -1
	_manual = false


## A wild one beaten: lying where it fell, darker, until it is scanned or the hunt ends.
func _show_down(i: int) -> void:
	var sprite: DigimonSprite = _wild[i]["sprite"]
	sprite.play_pose("down")
	sprite.modulate = Color(0.7, 0.7, 0.75)


func _wild_name(i: int) -> String:
	var wild: Array = hunt.snapshot().get("wild", [])
	return GrowthText.display_name(String(wild[i].get("name", ""))) if i >= 0 and i < wild.size() else ""


## The partner keeps PARTNER_BEHIND_M behind the tamer, a little faster than it walks; darker once it fell.
func _walk_partner(delta: float) -> void:
	if _partner == null:
		return
	var goal := Vector2(_tamer.position.x, _tamer.position.z) - _facing * PARTNER_BEHIND_M
	var at := Vector2(_partner.position.x, _partner.position.z)
	var step := TAMER_SPEED * 1.25 * delta
	at = goal if at.distance_to(goal) <= step else at + (goal - at).normalized() * step
	_partner.position = Vector3(at.x, 0, at.y)
	var down := bool(hunt.snapshot().get("partner", {}).get("down", false))
	_partner.modulate = Color(0.55, 0.55, 0.6) if down else Color(1, 1, 1)


## The wild Digimon's walk (invented: docs/desenho-remake-caca.md, "O andar dos selvagens"): to a point of the field,
## a pause, another point, at a speed by the stage; the hasty and the coward run from the tamer within 4 m; a scared one
## runs off for its seconds; one down, or being scanned, stays where it is.
func _walk_wild(delta: float) -> void:
	var tamer := Vector2(_tamer.position.x, _tamer.position.z)
	for i in _wild.size():
		var w: Dictionary = _wild[i]
		var sprite: Node3D = w["sprite"]
		w["moving"] = 0.0
		if w["caught"] or w["down"] or i == _scan_wild:
			continue
		var at := Vector2(sprite.position.x, sprite.position.z)
		if wander and float(w["flee"]) <= 0.0 and FLEE_NATURES.has(int(w["nature"])) and at.distance_to(tamer) < FLEE_FROM_M:
			_scare(i, SCARED_SECONDS)
		if float(w["flee"]) > 0.0:
			w["flee"] = float(w["flee"]) - delta
			w["away"] = _off_the_walls(at, w["away"], tamer)
			at += (w["away"] as Vector2) * FLEE_SPEED * delta
			w["moving"] = FLEE_SPEED
		elif wander:
			if float(w["pause"]) > 0.0:
				w["pause"] = float(w["pause"]) - delta
			else:
				var goal: Vector2 = w["goal"]
				var step := float(w["speed"]) * delta
				if at.distance_to(goal) <= step:
					at = goal
					w["goal"] = _random_point()
					w["pause"] = _rng.randf_range(1.0, 3.0)
				else:
					at += (goal - at).normalized() * step
					w["moving"] = float(w["speed"])
		at = at.clamp(-FieldBuilder.SIZE / 2.0 + Vector2.ONE, FieldBuilder.SIZE / 2.0 - Vector2.ONE)
		sprite.position = Vector3(at.x, 0, at.y)


func _scare(i: int, seconds: float) -> void:
	if i < 0 or i >= _wild.size():
		return
	var away := _place(i) - Vector2(_tamer.position.x, _tamer.position.z)
	_wild[i]["away"] = away.normalized() if away.length() > 0.01 else Vector2(1, 0)
	_wild[i]["flee"] = seconds


## A flight's direction at `at`: a wall it runs into is followed instead (the part into the wall dropped); in a corner,
## along the wall whose way ends farther from the tamer. Without this a scared one stays pinned in the corner.
func _off_the_walls(at: Vector2, away: Vector2, tamer: Vector2) -> Vector2:
	var half := FieldBuilder.SIZE / 2.0 - Vector2.ONE
	var d := away
	if (at.x >= half.x - 0.01 and d.x > 0.0) or (at.x <= -half.x + 0.01 and d.x < 0.0):
		d.x = 0.0
	if (at.y >= half.y - 0.01 and d.y > 0.0) or (at.y <= -half.y + 0.01 and d.y < 0.0):
		d.y = 0.0
	if d.length() < 0.1:
		var along_x := Vector2(-signf(at.x), 0.0)
		var along_y := Vector2(0.0, -signf(at.y))
		d = along_x if (at + along_x).distance_to(tamer) > (at + along_y).distance_to(tamer) else along_y
	return d.normalized()


func _random_point() -> Vector2:
	var half := FieldBuilder.SIZE / 2.0 - Vector2(2, 2)
	return Vector2(_rng.randf_range(-half.x, half.x), _rng.randf_range(-half.y, half.y))


func _wild_count() -> int:
	var n := 0
	for w in _wild:
		if not w["caught"]:
			n += 1
	return n


func _wild_at(pos: Vector2) -> int:
	var best := -1
	var best_depth := INF
	for i in _wild.size():
		var sprite: DigimonSprite = _wild[i]["sprite"]
		if _wild[i]["caught"] or not FarmDirector._screen_rect(sprite, _camera).has_point(pos):
			continue
		var depth := _camera.global_position.distance_to(sprite.global_position)
		if depth < best_depth:
			best = i
			best_depth = depth
	return best


## The ring round the target (white to fight, blue to scan, red when A cannot act), and the scan's light rising over
## the one scanned.
func _place_marks() -> void:
	var aiming := _target >= 0 and _target < _wild.size() and _scan_frames == 0 and _fight == null
	_aim.visible = aiming
	if aiming:
		_aim.position = (_wild[_target]["sprite"] as Node3D).position + Vector3(0, 0.03, 0)
		_aim.scale = Vector3(1.2, 1, 1.2)
		(_aim.material_override as StandardMaterial3D).albedo_color = AIM_COLORS[String(_action()[0])]
	_scan_mark.visible = _scan_frames > 0 and _scan_wild >= 0
	if _scan_mark.visible:
		var risen := 1.0 - float(_scan_frames) / SCAN_FRAMES
		_scan_mark.position = (_wild[_scan_wild]["sprite"] as Node3D).position + Vector3(0, 0.05 + 1.6 * risen, 0)
		var size := 1.1 - 0.5 * risen
		_scan_mark.scale = Vector3(size, 1, size)


func _ring_mesh(color: Color) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	var torus := TorusMesh.new()
	torus.inner_radius = 0.92
	torus.outer_radius = 1.0
	node.mesh = torus
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.albedo_color = color
	node.material_override = material
	node.visible = false
	add_child(node)
	return node


func _clock_text() -> String:
	if hunt == null:
		return ""
	var left := int(hunt.snapshot().get("minutes_left", 0))
	return tr("HUNT_CLOCK") % [left / 60, left % 60]


func _say(text: String) -> void:
	_message = text
	_message_left = MESSAGE_SECONDS


func _update_hud() -> void:
	var snap := hunt.snapshot()
	_clock.text = _clock_text()
	var card: Array = snap.get("card", [])
	for i in _slots.get_child_count():
		(_slots.get_child(i) as ColorRect).color = Color(0.95, 0.8, 0.3) if i < card.size() else Color(0.2, 0.22, 0.28, 0.8)
	_card.text = tr("HUNT_CARD") % [int(snap.get("card_used", 0)), int(snap.get("card_capacity", 0))]
	var wild: Array = snap.get("wild", [])
	var act := _action()
	_target_box.visible = _target >= 0 and _target < wild.size() and _scan_frames == 0
	if _target_box.visible:
		var w: Dictionary = wild[_target]
		var name := GrowthText.display_name(String(w.get("name", "")))
		_target_name.text = name + (" · " + tr("HUNT_DOWN") if bool(w.get("down", false)) else "")
		_target_hp.max_value = maxi(1, int(w.get("max_hp", 1)))
		_target_hp.value = int(w.get("hp", 0))
		_action_label.text = act[1]
	var partner: Dictionary = snap.get("partner", {})
	_partner_name.text = GrowthText.display_name(String(partner.get("name", "")))
	_partner_state.text = tr("HUNT_PARTNER_REST") if bool(partner.get("down", false)) \
		else tr("HUNT_PARTNER_TP") % [int(partner.get("tp", 0)), int(partner.get("max_tp", 0))]
	if _message_left > 0.0:
		_hint.text = _message
	elif _scan_frames > 0:
		_hint.text = tr("HINT_HUNT_SCANNING")
	elif act[0] == "fight":
		_hint.text = tr("HINT_HUNT_FIGHT")
	elif act[0] == "scan":
		_hint.text = tr("HINT_HUNT_SCAN")
	else:
		_hint.text = tr("HINT_HUNT_WALK")


## The species' art: a pack, else the ROM cache (the farm extracts what it lacks before the hunt opens); {} without.
func _art_for(id: String, sprite_base: String) -> Dictionary:
	if _art == null:
		_art = ArtPacks.new()
		_art.scan()
	var art := _art.from_packs(id)
	if art.is_empty() and not sprite_base.is_empty():
		art = ArtPacks.from_cache(sprite_base, RomCache.cache_dir)
	return art
