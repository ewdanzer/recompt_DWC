class_name HuntScene
extends Node3D
## A hunt on screen (docs/desenho-remake-caca.md, "Como fica", "Escolhas do remake" and "Revisão de 2026-12-25";
## docs/plano-remake-caca.md, tasks 12 and 18): the gate's field (FieldBuilder), the tamer (a simple figure that the
## stick or WASD walks, the camera following it as the farm's does) with the partner at its heels, the wild Digimon of
## HuntCore wandering on it, the aim (the nearest one in front, L/R or a click for another) and A: at a wild one
## standing, the fight (HuntCore.fight on the battle's scene, over the field hidden meanwhile; the hunt's clock waits for
## it); at one down, or a Baby (which does not fight), the scan: a ring of light rises over it for a second and it goes to
## the card. The HUD: the target's name, HP, what the farm's analyzers show and why A cannot act, the partner, the hunt's clock and the card. B or Start
## open the menu ("End the hunt?"); the end (the time up, or the menu's Yes) opens HuntEnd, whose Back sends finished.
## The kit's items (docs/desenho-remake-loja.md, "Tiros e bombas"): X uses the chosen one on the target, Y passes to the
## next with any left. The core takes the HP and keeps the state; the scene keeps the reach, the second between uses, the
## bomb's fuse and how long a state lasts. The ground items ("Os itens de chão (c3b)") need no target: X puts one down
## in front of the tamer, HuntGround keeps where it lies, and the wild ones go to it, round it or step on it here.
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
const FLEE_AHEAD_M := 3.0  ## where one that runs is heading: past a wire in its way
const MESSAGE_SECONDS := 2.0
## The items' numbers (invented: docs/desenho-remake-loja.md, "Tiros e bombas"; the paralysis lasts as the battle's
## states, 600 frames: ov019:0x02137A0C).
const ITEM_REACH_M := 10.0
const ITEM_WAIT := 1.0  ## seconds between uses
const HOLD_SECONDS := 2.0  ## a hit holds a wild one this long
const FUSE_SECONDS := 1.0
const BLAST_M := 3.0
const BOOM := 0.6  ## an explosion's drawing, of its reach: whole, it hides the field
const STATUS_SECONDS := {"sleep": 60.0, "stun": 10.0, "blind": 10.0, "poison": 10.0}
const BITE_SECONDS := 3.0  ## between the poison's bites, as the battle's (180 frames)
const CALLED_FROM_M := 8.0  ## a light's wild ones come from the field's edge, at least this far from the tamer
const SHOT_SECONDS := 0.2  ## a shot's flight; those of one use leave within SHOTS_WITHIN
const SHOTS_WITHIN := 0.7
const FLASH_SECONDS := 0.12
const BLAST_SECONDS := 0.35  ## the explosion's light
const SEEN_M := 12.0  ## metres from the tamer: farther, a wild one is off the screen
const CAMERA_OFFSET := Vector3(0, 8.03007, 11.4682)  ## the farm's camera
## HuntCore.action's refusals shown under the target; the others (busy, over, caught) show nothing.
const REFUSALS := {"too_strong": "HUNT_TOO_STRONG", "partner_down": "HUNT_PARTNER_REST", "card_full": "HUNT_CARD_FULL",
		"no_partner": "HUNT_NO_PARTNER", "no_data": "GATE_NONE", "fuse_lit": "HUNT_FUSE"}
## FarmCore.can_use_item's; "over" and "busy" show nothing.
const ITEM_REFUSALS := {"no_item": "HUNT_ITEM_OUT", "no_such_wild": "HUNT_ITEM_NO_TARGET", "fuse_lit": "HUNT_FUSE",
		"too_strong": "HUNT_TOO_STRONG", "down": "HUNT_DOWN", "caught": "HUNT_ITEM_NO_TARGET",
		"not_night": "HUNT_ITEM_NOT_NIGHT", "no_one": "HUNT_ITEM_NO_ONE", "crowded": "HUNT_ITEM_CROWDED"}
const STATUS_TINTS := {"sleep": Color(0.55, 0.65, 1.0), "stun": Color(1.0, 0.95, 0.4), "blind": Color(0.75, 0.75, 0.75),
		"poison": Color(0.8, 0.55, 0.95)}
const AIM_COLORS := {"fight": Color(1, 1, 1), "scan": Color(0.45, 0.9, 1.0), "": Color(1, 0.3, 0.25)}

## For the tests and the acceptance: {"move": Vector2, "act": bool, "next_target": bool, "use": bool, "next_item": bool}, read in place of the
## controller and the keyboard; empty reads them.
var input_override := {}
## Whether the wild Digimon walk by themselves (the tests stop them to place them).
var wander := true

@onready var _camera: Camera3D = $Camera
@onready var _world: Node3D = $World
@onready var _wild_root: Node3D = $Wild
@onready var _tamer: Node3D = $Tamer
@onready var _tamer_body: TamerSprite = $Tamer/Body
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
@onready var _info: Label = %Info
@onready var _kit_box: VBoxContainer = %Kit
@onready var _kit_slots: HBoxContainer = %KitSlots
@onready var _radar: HuntRadar = %Radar
@onready var _menu: PanelContainer = %Menu
@onready var _yes: Button = %Yes
@onready var _no: Button = %No
@onready var _end_screen: HuntEnd = $Hud/HuntEnd

var hunt: HuntCore
var _core: FarmCore
var _gate: Dictionary = {}
var _field: Node3D
var _veil: FieldVeil
var _falling: CPUParticles3D  ## the rain or the snow, which goes with the tamer; null on a clear day
var _art: ArtPacks
var _rng := RandomNumberGenerator.new()
## One per wild Digimon of the hunt's snapshot, in its order: {sprite, stage, nature, speed, goal, pause, flee, away,
## caught, down, moving, hold (seconds it stays put after a hit), status and status_left (seconds), bite (seconds to the
## poison's next), flash, strong (too strong for the rank), called (the index of the light that brought it, -1 none),
## round (the points of its way round a wire)}
var _wild: Array[Dictionary] = []
var _partner: DigimonSprite
var _facing := Vector2(1, 0)
var _target := -1
var _manual := false  ## the target was chosen (L/R, a click): kept while it stays in sight
var _act_was := false
var _next_was := false
var _use_was := false
var _item_was := false
var _kit: Array = []  ## FarmCore.kit(), read again after each use
var _kit_slot := 0
var _item_wait := 0.0  ## seconds until the next use
var _fuse := 0.0  ## of the lit bomb; 0 without one
var _bomb_at := Vector2.ZERO
var _bomb_status := ""
var _bomb_from := Vector3.ZERO
var _bomb_id := ""
var _shots: Array[Dictionary] = []  ## in flight: {node, wild, from, wait, t}
var _blast_left := 0.0
var _blast_size := BLAST_M
var _ground: HuntGround
var _fight: BattleScene  ## the fight on screen, while there is one
var _fight_wild := -1
var _scan_wild := -1
var _scan_frames := 0  ## left of the scan's light
var _message := ""
var _message_left := 0.0
var _ended := ""  ## "time" or "left" once the hunt is over
var _aim: MeshInstance3D
var _scan_mark: MeshInstance3D
var _bomb: MeshInstance3D
var _bomb_ball: Mesh
var _blast: MeshInstance3D


func _ready() -> void:
	_yes.pressed.connect(answer_menu.bind(true))
	_no.pressed.connect(answer_menu.bind(false))
	_yes.focus_neighbor_right = _yes.get_path_to(_no)
	_no.focus_neighbor_left = _no.get_path_to(_yes)
	_end_screen.finished.connect(func(result: Dictionary) -> void: finished.emit(result))
	_ground = HuntGround.new()
	add_child(_ground)
	_aim = _ring_mesh(Color(1, 1, 1, 0.9))
	_scan_mark = _ring_mesh(Color(0.45, 0.9, 1.0, 0.95))
	_bomb = _ball_mesh(0.22, Color(0.2, 0.2, 0.24))
	_bomb_ball = _bomb.mesh
	_blast = _ball_mesh(1.0, Color(1.0, 0.75, 0.35, 0.5))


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
	_field = FieldBuilder.build(String(gate.get("terrain", "")), hash(id), night, Weather.now(core.snapshot()))
	_world.add_child(_field)
	_veil = FieldVeil.new(_field)
	var falls := String(_field.get_meta("weather")["kind"])
	_falling = Weather.falling(falls)
	if _falling:
		_world.add_child(_falling)
	_camera.environment = FieldBuilder.environment(String(_field.get_meta("theme")), night, falls)
	_gate_label.text = String(gate.get("name", id))
	var wild: Array = snap.get("wild", [])
	var species := PackedStringArray()
	for w: Dictionary in wild:
		species.append(String(w["species"]))
	_rng.seed = hash("%s|%s" % [id, ",".join(species)])
	for w: Dictionary in wild:
		var place := Vector2.ZERO
		while place.length() < FieldBuilder.CLEAR_RADIUS + 2.0:
			place = _random_point()
		_add_wild(w, place)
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
	_kit = _core.kit()
	_kit_slot = maxi(0, _next_slot(-1))
	for i in _kit.size():
		HuntArt.of(String(_kit[i]["id"]))  # read now, not in the middle of a throw
		var item := Label.new()
		item.theme_type_variation = &"Chip"
		item.add_theme_stylebox_override("normal", _hint.get_theme_stylebox("normal"))
		item.add_theme_color_override("font_outline_color", Color.BLACK)
		item.add_theme_constant_override("outline_size", 6)
		var slot := HBoxContainer.new()
		var picture := TextureRect.new()
		picture.texture = RomCache.icon(core.item_record(String(_kit[i]["id"])))
		picture.visible = picture.texture != null
		picture.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
		picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		picture.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		picture.custom_minimum_size = Vector2(44, 44)
		slot.add_child(picture)
		slot.add_child(item)
		_kit_slots.add_child(slot)
	_kit_box.visible = not _kit.is_empty()
	set_tamer(Vector2.ZERO, Vector2(1, 0))
	_update_hud()
	Sound.gate_music(id)


## A wild one of the hunt's snapshot, the next in its order, on the field at `place`.
func _add_wild(w: Dictionary, place: Vector2) -> void:
	var sprite := DigimonSprite.new()
	var art := _art_for(String(w["species"]), String(w.get("sprite_base", "")))
	if art.is_empty() or art.has("error"):
		sprite.show_silhouette()
	else:
		sprite.show_art(art)
	sprite.position = Vector3(place.x, 0, place.y)
	_wild_root.add_child(sprite)
	var stage := int(w["stage"])
	_wild.append({"sprite": sprite, "stage": stage, "nature": int(w.get("nature", 0)), "speed": 0.4 + 0.2 * stage,
		"goal": _random_point(), "pause": _rng.randf_range(0.0, 2.0), "flee": 0.0, "away": Vector2.ZERO,
		"caught": bool(w.get("caught", false)), "down": bool(w.get("down", false)), "moving": 0.0,
		"hold": 0.0, "status": String(w.get("status", "")), "status_left": 0.0, "bite": 0.0, "flash": 0.0,
		"strong": bool(w.get("too_strong", false)), "called": -1, "round": []})


## The wild Digimon's sprites, in the order of the hunt's snapshot.
func wild_sprites() -> Array[DigimonSprite]:
	var out: Array[DigimonSprite] = []
	for w in _wild:
		out.append(w["sprite"])
	return out


## Nothing of the field hides the tamer, its partner or the wild ones round it.
func _look_past(delta: float) -> void:
	var subjects := [_tamer.position + Vector3(0, 0.9, 0), _partner.position + Vector3(0, 0.3, 0)]
	for sprite in wild_sprites():
		if sprite.visible and sprite.position.distance_to(_tamer.position) < SEEN_M:
			subjects.append(sprite.position + Vector3(0, 0.3, 0))
	_veil.look(_camera.position, subjects, delta)


## Puts the tamer at `at` (metres on the field) facing `facing`, its partner PARTNER_BEHIND_M behind it.
func set_tamer(at: Vector2, facing: Vector2) -> void:
	_tamer.position = Vector3(at.x, 0, at.y)
	if facing.length() > 0.01:
		_facing = facing.normalized()
	_tamer_body.look(_facing)
	_camera.position = _tamer.position + CAMERA_OFFSET
	if _falling:
		_falling.position = Vector3(at.x, Weather.HIGH, at.y)
	if _partner != null:
		_partner.position = _tamer.position - Vector3(_facing.x, 0, _facing.y) * PARTNER_BEHIND_M
		_partner.look(_facing.x)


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
		"end": _ended, "end_text": _end_screen.shown()["title"] if _end_screen.visible else "", "hint": _hint.text,
		"kit": _kit.map(func(k: Dictionary) -> Dictionary: return {"id": k["id"], "held": k["held"]}),
		"kit_slot": _kit_slot, "fuse": _fuse > 0.0,
		"statuses": _wild.map(func(w: Dictionary) -> String: return w["status"]), "info": _info_lines(),
		"radar": _radar_points(),
		"ground": _ground.items.map(func(i: Dictionary) -> Dictionary: return {"ground": i["ground"], "at": i["at"]})}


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
	var use_now := bool(input.get("use", false))
	var use_pressed := use_now and not _use_was
	_use_was = use_now
	var item_now := bool(input.get("next_item", false))
	var item_pressed := item_now and not _item_was
	_item_was = item_now
	_item_wait = maxf(0.0, _item_wait - delta)
	if _scan_frames > 0:
		_scan_frames -= 1
		_tamer_body.stand()
		if _scan_frames == 0:
			_scanned()
	else:
		_walk_tamer(input.get("move", Vector2.ZERO), delta)
		_aim_at(next_pressed)
		if pressed:
			_act()
		if item_pressed:
			next_item()
		if use_pressed and _fight == null and _scan_frames == 0:
			use_item()
	if _fight != null:  # A opened it: the field waits
		return
	_burn_fuse(delta)
	_walk_partner(delta)
	_ground.tick(delta)
	_walk_wild(delta)
	_show_items(delta)
	_place_marks()
	_look_past(delta)


func _unhandled_input(event: InputEvent) -> void:
	if hunt == null or not _ended.is_empty() or _fight != null:
		return
	if _menu.visible:
		if event.is_action_pressed("ui_cancel") \
				or (event.is_action_pressed("hunt_menu") and not event.is_action_pressed("ui_accept")):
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
		"act": Input.is_action_pressed("hunt_act"), "next_target": Input.is_action_pressed("hunt_target"),
		"use": Input.is_action_pressed("hunt_use"), "next_item": Input.is_action_pressed("hunt_kit")}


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
	_put_out()
	_ground.clear()
	_aim.visible = false
	_scan_mark.visible = false
	for part: Control in [$Hud/Top, _target_box, _partner_box, _hint, _kit_box, _radar]:
		part.visible = false
	_end_screen.open(_core, hunt, reason)
	Sound.music("SEQ_N_05")  # the Digimon after the hunt (arm9:0x020BE7F4)


func _walk_tamer(move: Vector2, delta: float) -> void:
	if move.length() > 1.0:
		move = move.normalized()
	if move.length() < 0.2:
		_tamer_body.stand()
		return
	_tamer_body.walk(move.length() * TAMER_SPEED * delta)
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
		_refuse(act[1])


## The fight with the target (HuntCore.fight) on the battle's scene; the field waits, hidden, under it.
func _open_fight() -> void:
	var battle := hunt.fight(_target)
	if battle == null:
		var refusal := hunt.last_refusal()
		_refuse(tr(REFUSALS[refusal]) if REFUSALS.has(refusal) else refusal)
		return
	_fight_wild = _target
	_wild[_target]["hold"] = 0.0
	_set_status(_target, "")  # it went into the fight with it (HuntSession::fight)
	_clear_shots()
	_fight = preload("res://scenes/battle.tscn").instantiate()
	add_child(_fight)
	_fight.show_field(String(_gate.get("terrain", "")), hash(String(_gate.get("id", ""))), bool(_field.get_meta("night")),
			_field.get_meta("weather"))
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
	if not bool(result.get("over", false)):
		Sound.gate_music(String(hunt.snapshot().get("gate", _gate.get("id", ""))))
	_act_was = true  # the A that pressed Continue
	_use_was = true
	_item_was = true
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
	for node: Node3D in [_world, _wild_root, _tamer, _partner, _ground]:
		node.visible = on
	_blast.visible = false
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
		_refuse(tr(REFUSALS[refusal]) if REFUSALS.has(refusal) else "")
		return
	_scan_wild = _target
	_scan_frames = SCAN_FRAMES
	Sound.effect("HUNT_SE_039_8")


func _scanned() -> void:
	if _scan_wild < 0 or _scan_wild >= _wild.size():
		return
	var w: Dictionary = _wild[_scan_wild]
	w["caught"] = true
	(w["sprite"] as Node3D).visible = false
	Sound.effect("STRM_JINGLE_ME_S_002_3")
	_say(tr("HUNT_CAUGHT") % _wild_name(_scan_wild))
	_scan_wild = -1
	_target = -1
	_manual = false


## A wild one beaten: lying where it fell, darker, until it is scanned or the hunt ends.
func _show_down(i: int) -> void:
	var sprite: DigimonSprite = _wild[i]["sprite"]
	sprite.play_pose("down")
	_tint(i)


## A wild one's colour: a hit's flash, else darker when down, else its state's.
func _tint(i: int) -> void:
	var w: Dictionary = _wild[i]
	var color := Color(1, 1, 1)
	if float(w["flash"]) > 0.0:
		color = Color(1.0, 0.35, 0.3)  # a sprite's modulate only darkens
	elif w["down"]:
		color = Color(0.7, 0.7, 0.75)
	elif STATUS_TINTS.has(w["status"]):
		color = STATUS_TINTS[w["status"]]
	(w["sprite"] as DigimonSprite).modulate = color


## Y: the kit's next item with any left.
func next_item() -> void:
	var slot := _next_slot(_kit_slot)
	if slot >= 0:
		_kit_slot = slot
	elif not _kit.is_empty():
		_say(tr("HUNT_ITEM_OUT"))


## The first slot after `from`, going round (`from` itself last), whose item is not used up; -1 when all are.
func _next_slot(from: int) -> int:
	for k in _kit.size():
		var slot := posmod(from + 1 + k, _kit.size())
		if int(_kit[slot]["held"]) > 0:
			return slot
	return -1


## X: the chosen item on the target (FarmCore.use_item, which spends it), within ITEM_REACH_M and ITEM_WAIT after the
## last; else why not. A ground item is put down instead.
func use_item() -> void:
	if _kit.is_empty() or _item_wait > 0.0:
		return
	var id := String(_kit[_kit_slot]["id"])
	if not String(_kit[_kit_slot]["ground"]).is_empty():
		_put_down(id)
		return
	var refusal := _core.can_use_item(hunt, id, _target)
	if not refusal.is_empty():
		_refuse(tr(ITEM_REFUSALS[refusal]) if ITEM_REFUSALS.has(refusal) else "")
		return
	if _place(_target).distance_to(Vector2(_tamer.position.x, _tamer.position.z)) > ITEM_REACH_M:
		_refuse(tr("HUNT_ITEM_FAR"))
		return
	var used := _core.use_item(hunt, id, _target)
	_kit = _core.kit()
	_item_wait = ITEM_WAIT
	var hand := _tamer.position + Vector3(0, 1.1, 0)
	if not String(used["bomb"]).is_empty():
		_fuse = FUSE_SECONDS
		_bomb_status = String(used["status"])
		_bomb_at = _place(_target)
		_bomb_from = hand
		_bomb_id = id
		_dress_bomb()
		return
	Sound.effect("HUNT_SE_020_3")
	var times := maxi(1, int(used["times"]))
	for k in times:
		_shots.append({"node": _ball_mesh(0.1, Color(1, 0.95, 0.6)), "id": id, "wild": _target, "from": hand,
			"wait": SHOTS_WITHIN * k / times, "t": 0.0})
	_take_hits(used["hits"], String(used["status"]))


## A ground item in front of the tamer (FarmCore.place_item, which spends it), where there is room; else why not.
func _put_down(id: String) -> void:
	var refusal := _core.can_place_item(hunt, id)
	if not refusal.is_empty():
		_refuse(tr(ITEM_REFUSALS[refusal]) if ITEM_REFUSALS.has(refusal) else "")
		return
	var at := Vector2(_tamer.position.x, _tamer.position.z) + _facing * HuntGround.AHEAD_M
	var places := []
	for i in _wild.size():
		if not _wild[i]["caught"]:
			places.append(_place(i))
	if not _ground.has_room(at, _facing, float(_kit[_kit_slot]["length"]), places):
		_refuse(tr("HUNT_ITEM_NO_ROOM"))
		return
	var info := _core.place_item(hunt, id)
	_kit = _core.kit()
	_item_wait = ITEM_WAIT
	Sound.effect("HUNT_SE_019_3")
	var item := _ground.add(id, info, at, _facing, Vector2.from_angle(_rng.randf_range(0.0, TAU)))
	var wild: Array = hunt.snapshot().get("wild", [])
	for i: int in info["added"]:
		_add_wild(wild[i], _edge_point())
		_wild[i]["called"] = item["index"]
	if not (info["added"] as Array).is_empty():
		_say(tr("HUNT_LIGHT_CALLED") % (info["added"] as Array).size())


## A point of the field's edge away from the tamer, where a light's wild ones come in.
func _edge_point() -> Vector2:
	var half := FieldBuilder.SIZE / 2.0 - Vector2.ONE
	var at := Vector2.ZERO
	for attempt in 20:
		at = _random_point()
		if _rng.randf() < 0.5:
			at.x = half.x if at.x > 0.0 else -half.x
		else:
			at.y = half.y if at.y > 0.0 else -half.y
		if at.distance_to(Vector2(_tamer.position.x, _tamer.position.z)) >= CALLED_FROM_M:
			break
	return at


## Wild `i` runs into a ground item (HuntCore.touch): a wire's shock or hold, a mine, a trap or a bite of the meat. A
## trap says once to each one why it does not take it.
func _touch(i: int, item: Dictionary) -> void:
	var done := hunt.touch(int(item["index"]), i)
	var kind := String(item["ground"])
	var refusal := String(done["refusal"])
	if not refusal.is_empty():
		if kind == "catch" and not (item["told"] as Dictionary).has(i):
			item["told"][i] = true
			var why: String = {"card_full": "HUNT_CARD_FULL", "too_big": "HUNT_TRAP_TOO_BIG",
				"too_strong": "HUNT_TOO_STRONG"}.get(refusal, "")
			if not why.is_empty():
				_say(tr(why))
		return
	if bool(done["caught"]):
		var done_at: Vector2 = item["at"]
		_wild[i]["caught"] = true
		(_wild[i]["sprite"] as Node3D).visible = false
		for part: String in ["shut", "bars"]:
			HuntArt.burst(_ground, item["id"], part, Vector3(done_at.x, 0.0, done_at.y))
		_flash_at(done_at, 1.0)
		_ground.remove(item)
		Sound.effect("STRM_JINGLE_ME_S_002_3")
		if _target == i:
			_target = -1
			_manual = false
		_say(tr("HUNT_CAUGHT") % _wild_name(i))
		return
	var hit: Dictionary = done["hit"]
	if kind == "wire" and float(item["hold"]) <= 0.0:
		return  # a plain wire only stands in the way
	_take_hits([hit], String(item["status"]), float(item["hold"]))
	if kind == "meat":
		item["eaten"] = true  # it lies there while it is eaten
		item["left"] = float(item["hold"])
	elif kind == "mine":
		_wild[i]["flash"] = FLASH_SECONDS
		_go_off(item["id"], item["at"], 1.5)
		Sound.effect("HUNT_SE_023_3")
		_ground.remove(item)
	else:
		_wild[i]["flash"] = FLASH_SECONDS


## The explosion of `id`, reaching `size` metres: the ROM's drawing, else a light.
func _go_off(id: String, at: Vector2, size: float) -> void:
	if not HuntArt.burst(_ground, id, "boom", Vector3(at.x, 0.0, at.y + 0.1), size * BOOM):
		_flash_at(at, size)


## The bomb in the air looks like `_bomb_id`'s drawing, when the cache has it; else a ball.
func _dress_bomb() -> void:
	var before := _bomb.get_node_or_null("Art")
	if before != null:
		before.free()
	var art := HuntArt.stand(_bomb_id)
	if art != null:
		art.name = "Art"
		art.position.y = -0.22  # the ball's middle is that high
		_bomb.add_child(art)
	_bomb.mesh = null if art != null else _bomb_ball


## The explosion's light, `size` metres wide.
func _flash_at(at: Vector2, size: float) -> void:
	_blast_left = BLAST_SECONDS
	_blast_size = size
	_blast.position = Vector3(at.x, 0.2, at.y)


## What the core's hits changed: each one hit stands still for `hold` seconds at least and stops running, with its state
## from now; one down lies there to be scanned.
func _take_hits(hits: Array, dealt: String, hold := HOLD_SECONDS) -> void:
	for hit: Dictionary in hits:
		var i := int(hit["wild"])
		var w: Dictionary = _wild[i]
		w["hold"] = maxf(float(w["hold"]), hold)
		w["flee"] = 0.0
		# a hit with a state starts it again; one without keeps what the core says is left of it
		if not dealt.is_empty() or String(hit["status"]) != w["status"]:
			_set_status(i, String(hit["status"]))
		if bool(hit["down"]):
			w["down"] = true
			_show_down(i)
			_say(tr("HUNT_SCAN_NOW") % _wild_name(i))


func _set_status(i: int, status: String) -> void:
	if i < 0 or i >= _wild.size():
		return
	_wild[i]["status"] = status
	_wild[i]["status_left"] = float(STATUS_SECONDS.get(status, 0.0))
	_wild[i]["bite"] = BITE_SECONDS
	_tint(i)


## The lit bomb: thrown to its place, it goes off when the fuse ends, on those within BLAST_M.
func _burn_fuse(delta: float) -> void:
	if _fuse <= 0.0:
		return
	_fuse -= delta
	var done := clampf(1.0 - _fuse / FUSE_SECONDS, 0.0, 1.0)
	var flown := minf(1.0, done / 0.5)  # in the air for the first half
	_bomb.visible = true
	_bomb.position = _bomb_from.lerp(Vector3(_bomb_at.x, 0.22, _bomb_at.y), flown) \
		+ Vector3(0, 1.6 * sin(PI * flown), 0)
	var lit := int(done * 16.0) % 2 == 1
	(_bomb.material_override as StandardMaterial3D).albedo_color = Color(1, 0.35, 0.2) if lit else Color(0.2, 0.2, 0.24)
	var art := _bomb.get_node_or_null("Art") as DigimonSprite
	if art != null:
		art.play(&"anim_1" if lit else &"anim_0")
	if _fuse > 0.0:
		return
	_fuse = 0.0
	_bomb.visible = false
	_go_off(_bomb_id, _bomb_at, BLAST_M)
	Sound.effect("HUNT_SE_023_3")
	var near := PackedInt32Array()
	for i in _wild.size():
		if not _wild[i]["caught"] and _place(i).distance_to(_bomb_at) <= BLAST_M:
			near.append(i)
	var hits := hunt.explode(near)
	_take_hits(hits, _bomb_status)
	for hit: Dictionary in hits:
		_wild[int(hit["wild"])]["flash"] = FLASH_SECONDS


## The hunt's end puts the bomb out (the item stays spent).
func _put_out() -> void:
	_fuse = 0.0
	_bomb.visible = false
	_blast_left = 0.0
	_blast.visible = false
	_clear_shots()


func _clear_shots() -> void:
	for shot in _shots:
		(shot["node"] as Node).queue_free()
	_shots.clear()


## The shots in flight, the flash where each lands, and the explosion's light.
func _show_items(delta: float) -> void:
	for shot: Dictionary in _shots.duplicate():
		var node: MeshInstance3D = shot["node"]
		if float(shot["wait"]) > 0.0:
			shot["wait"] = float(shot["wait"]) - delta
			continue
		shot["t"] = float(shot["t"]) + delta / SHOT_SECONDS
		var i := int(shot["wild"])
		node.visible = true
		node.position = (shot["from"] as Vector3).lerp((_wild[i]["sprite"] as Node3D).position + Vector3(0, 0.6, 0),
			minf(1.0, shot["t"]))
		if float(shot["t"]) >= 1.0:
			_wild[i]["flash"] = FLASH_SECONDS
			for part: String in ["hit", "smoke"]:
				HuntArt.burst(_ground, shot["id"], part, node.position + Vector3(0, -0.4, 0.1))
			node.queue_free()
			_shots.erase(shot)
	for i in _wild.size():
		if float(_wild[i]["flash"]) > 0.0:
			_tint(i)
			_wild[i]["flash"] = float(_wild[i]["flash"]) - delta
			if float(_wild[i]["flash"]) <= 0.0:
				_tint(i)
	_blast.visible = _blast_left > 0.0
	if _blast.visible:
		_blast.scale = Vector3.ONE * _blast_size * (1.0 - 0.7 * _blast_left / BLAST_SECONDS)
		_blast_left -= delta


## The target's lines the farm's analyzers reveal (HuntCore.wild_info), "—" for what is not known of the species.
func _info_lines() -> Array[String]:
	var out: Array[String] = []
	var info := hunt.wild_info(_target) if hunt != null and _target >= 0 else {}
	if info.has("stage"):
		out.append(tr("INFO_STAGE") % tr("STAGE_%d" % int(info["stage"])))
	if info.has("families"):
		var names: Array = info["families"].map(func(f: String) -> String: return GrowthText.category(f))
		out.append(tr("INFO_FAMILY") % ("—" if names.is_empty() else ", ".join(names)))
	if info.has("attribute"):
		var id := String(info["attribute"])
		var name := tr("ATTRIBUTE_FREE") if id == "free" else GrowthText.category(id)
		out.append(tr("INFO_ATTRIBUTE") % ("—" if id.is_empty() else name))
	if info.has("hp"):
		out.append(tr("INFO_HP") % [int(info["hp"]), int(info["max_hp"])])
	if info.has("nature"):
		out.append(tr("INFO_NATURE") % tr("NATURE_%d" % int(info["nature"])))
	if info.has("size"):
		out.append(tr("INFO_SIZE") % int(info["size"]))
	if info.has("attack"):
		out.append(tr("INFO_STATS") % [int(info["attack"]), int(info["defense"]), int(info["wisdom"]), int(info["speed"])])
	return out


## The radar's dots (HuntCore.radar), or null without a radar.
func _radar_points() -> Variant:
	var radar := hunt.radar() if hunt != null else {}
	if not bool(radar.get("on", false)):
		return null
	var out := []
	for i: int in radar["wild"]:
		out.append({"wild": i, "at": _place(i), "stage": _wild[i]["stage"], "down": _wild[i]["down"],
			"target": i == _target})
	return out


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
	_partner.look(_facing.x)
	var down := bool(hunt.snapshot().get("partner", {}).get("down", false))
	_partner.modulate = Color(0.55, 0.55, 0.6) if down else Color(1, 1, 1)


## The wild Digimon's walk (invented: docs/desenho-remake-caca.md, "O andar dos selvagens"): to a point of the field,
## a pause, another point, at a speed by the stage; the hasty and the coward run from the tamer within 4 m; a scared one
## runs off for its seconds; one down, or being scanned, stays where it is. Before a point of its own it goes to a bait
## (HuntGround.lure), at TOY_SPEED at least; a wire in the way is walked round; what it steps on acts on it.
func _walk_wild(delta: float) -> void:
	var tamer := Vector2(_tamer.position.x, _tamer.position.z)
	for i in _wild.size():
		var w: Dictionary = _wild[i]
		var sprite: DigimonSprite = w["sprite"]
		w["moving"] = 0.0
		if w["caught"] or w["down"] or i == _scan_wild:
			continue
		if not String(w["status"]).is_empty():
			w["status_left"] = float(w["status_left"]) - delta
			if w["status"] == "poison":
				_bite(i, delta)
				if w["down"]:
					continue
			if float(w["status_left"]) <= 0.0:
				hunt.clear_status(i)
				_set_status(i, "")
		if float(w["hold"]) > 0.0 or w["status"] == "sleep" or w["status"] == "stun":
			w["hold"] = float(w["hold"]) - delta
			continue
		var at := Vector2(sprite.position.x, sprite.position.z)
		if wander and w["status"] != "blind" and float(w["flee"]) <= 0.0 and FLEE_NATURES.has(int(w["nature"])) and at.distance_to(tamer) < FLEE_FROM_M:
			_scare(i, SCARED_SECONDS)
		var fleeing := float(w["flee"]) > 0.0
		var lure := {} if fleeing or w["status"] == "blind" \
			else _ground.lure(at, int(w["called"]), w["strong"])
		if fleeing:
			w["flee"] = float(w["flee"]) - delta
			w["away"] = _off_the_walls(at, w["away"], tamer)
			at = _step(i, at, at + (w["away"] as Vector2) * FLEE_AHEAD_M, FLEE_SPEED, delta)
		elif not lure.is_empty():
			if at.distance_to(lure["at"]) > float(HuntGround.STOP_M[lure["ground"]]):
				at = _step(i, at, lure["at"], maxf(float(w["speed"]), HuntGround.TOY_SPEED), delta)
			elif lure["ground"] == "light":
				w["called"] = -1  # it came: from here it wanders
		elif wander:
			if float(w["pause"]) > 0.0:
				w["pause"] = float(w["pause"]) - delta
			else:
				var goal: Vector2 = w["goal"]
				if at.distance_to(goal) <= float(w["speed"]) * delta or _ground.in_a_wire(goal):
					w["goal"] = _random_point()
					w["pause"] = _rng.randf_range(1.0, 3.0)
				else:
					at = _step(i, at, goal, float(w["speed"]), delta)
		at = at.clamp(-FieldBuilder.SIZE / 2.0 + Vector2.ONE, FieldBuilder.SIZE / 2.0 - Vector2.ONE)
		sprite.look((at.x - sprite.position.x) / maxf(delta, 0.0001))
		sprite.position = Vector3(at.x, 0, at.y)
		if w["caught"]:
			continue
		var item := _ground.under(at)
		if not item.is_empty() and (item["ground"] != "meat" or item == lure):
			_touch(i, item)


## Wild `i`'s step from `at` towards `goal`: where it gets. A wire in the way stops it, acts on it, and from then on it
## follows the way round; with none, it gives up that point or that direction.
func _step(i: int, at: Vector2, goal: Vector2, speed: float, delta: float) -> Vector2:
	var w: Dictionary = _wild[i]
	var way: Array = w["round"]
	while not way.is_empty() and at.distance_to(way[0]) <= speed * delta:
		way.pop_front()
	var next := at.move_toward(goal if way.is_empty() else way[0], speed * delta)
	var wire := _ground.wire_between(at, next)
	if not wire.is_empty():
		var half := FieldBuilder.SIZE / 2.0 - Vector2.ONE
		w["round"] = _ground.way_round(at, goal.clamp(-half, half))
		if (w["round"] as Array).is_empty():
			w["goal"] = _random_point()
			w["away"] = (w["away"] as Vector2).orthogonal()
		_touch(i, wire)
		return at
	w["moving"] = speed
	return next


## The poison on wild `i`: its bites, BITE_SECONDS apart (HuntCore.poison takes the HP). They do not stop it.
func _bite(i: int, delta: float) -> void:
	var w: Dictionary = _wild[i]
	w["bite"] = float(w["bite"]) - delta
	if float(w["bite"]) > 0.0:
		return
	w["bite"] = float(w["bite"]) + BITE_SECONDS
	var hit := hunt.poison(i)
	if hit.is_empty():
		return
	w["flash"] = FLASH_SECONDS
	if bool(hit["down"]):
		_take_hits([hit], "")


func _scare(i: int, seconds: float) -> void:
	if i < 0 or i >= _wild.size():
		return
	var away := _place(i) - Vector2(_tamer.position.x, _tamer.position.z)
	_wild[i]["away"] = away.normalized() if away.length() > 0.01 else Vector2(1, 0)
	_wild[i]["flee"] = seconds
	_wild[i]["round"] = []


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


func _ball_mesh(radius: float, color: Color) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	var ball := SphereMesh.new()
	ball.radius = radius
	ball.height = radius * 2.0
	node.mesh = ball
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.albedo_color = color
	if color.a < 1.0:
		# in the opaque pass: the tilt-shift draws over the transparent one (its screen texture is from before it)
		material.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_HASH
	node.material_override = material
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if color.a >= 1.0 \
		else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	node.visible = false
	add_child(node)
	return node


func _clock_text() -> String:
	if hunt == null:
		return ""
	var left := int(hunt.snapshot().get("minutes_left", 0))
	return tr("HUNT_CLOCK") % [left / 60, left % 60]


## Why something cannot be done now.
func _refuse(why: String) -> void:
	Sound.ui("refuse")
	_say(why)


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
		_target_name.text = name + (" · " + tr("HUNT_DOWN") if bool(w.get("down", false)) else "") \
			+ (" · " + tr("HUNT_STATUS_" + String(w["status"]).to_upper()) if not String(w.get("status", "")).is_empty() else "")
		_target_hp.max_value = maxi(1, int(w.get("max_hp", 1)))
		_target_hp.value = int(w.get("hp", 0))
		_action_label.text = act[1]
		_action_label.visible = not String(act[1]).is_empty()
		_info.text = "\n".join(_info_lines())
		_info.visible = not _info.text.is_empty()
	$Hud/Kit/KitHint.text = Settings.say("HINT_HUNT_ITEM")
	for i in _kit.size():
		var slot := _kit_slots.get_child(i)
		var item: Label = slot.get_child(1)
		item.text = "%s%s × %d" % ["▶ " if i == _kit_slot else "", String(_kit[i]["name"]), int(_kit[i]["held"])]
		item.add_theme_color_override("font_color", Color(1, 0.85, 0.35) if i == _kit_slot else Color(1, 0.97, 0.86))
		slot.modulate.a = 1.0 if int(_kit[i]["held"]) > 0 else 0.45
	var points: Variant = _radar_points()
	_radar.visible = points != null
	if points != null:
		_radar.show_points(FieldBuilder.SIZE, Vector2(_tamer.position.x, _tamer.position.z), points)
	var partner: Dictionary = snap.get("partner", {})
	_partner_name.text = GrowthText.display_name(String(partner.get("name", "")))
	_partner_state.text = tr("HUNT_PARTNER_REST") if bool(partner.get("down", false)) \
		else tr("HUNT_PARTNER_TP") % [int(partner.get("tp", 0)), int(partner.get("max_tp", 0))]
	if _message_left > 0.0:
		_hint.text = _message
	elif _scan_frames > 0:
		_hint.text = tr("HINT_HUNT_SCANNING")
	elif _fuse > 0.0:
		_hint.text = tr("HUNT_FUSE")
	elif act[0] == "fight":
		_hint.text = Settings.say("HINT_HUNT_FIGHT")
	elif act[0] == "scan":
		_hint.text = Settings.say("HINT_HUNT_SCAN")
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
