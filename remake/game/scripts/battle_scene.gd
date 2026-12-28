class_name BattleScene
extends Node3D
## A battle on screen (docs/desenho-remake-batalha.md, "A cena"; docs/plano-remake-batalha.md, task 18): the core's
## arena of 16 x 10 units (16 of the original's pixels each) as 8 x 5 m of ground, the fighters' HD sprites standing
## on it as on the farm, with the farm's kind of camera; HP and TP bars over each fighter, damage numbers that rise
## (bigger for a critical), a burst of particles in the move's element, the last five lines of the battle, the clock,
## 1x/2x/4x (R or a shoulder button) and Skip. b2 (docs/desenho-remake-ordens.md): the team's meter at the bottom,
## with a mark at each order's cost, and Orders (E or Y), whose menu pauses the battle; an order shows a balloon over
## the Digimon and a line in the log. At the end FarmCore.finish_battle changes the farm and BattleResult shows what it
## did; Continue sends finished, Replay (replay) plays the same battle again from FarmCore.replay_battle, without
## orders, with Pause, 1x/2x/4x, Skip, Back and a timeline to go back and forth (seek), and comes back to the same result. start_replay shows the last battle
## from the match menu: it holds on its end, and Back sends finished({}). The environment rides on the camera (no WorldEnvironment), so the scene
## can open over the farm, hidden meanwhile, without two of them. b3 (docs/desenho-remake-campeonato.md): an event's
## rounds follow one another here: FarmCore.finish_round at each end, RoundPanel between them ("Next round",
## next_round; "Give up", give_up), the result once the event is over; Replay there shows its last round. The
## championship won shows the finale (Finale: congratulations, credits) before the result; skip skips its pages. c1
## (docs/desenho-remake-caca.md, "Revisão de 2026-12-25"): a hunt's fight (start_hunt_fight) ends in HuntCore.finish_fight
## and a result that says what it means for the hunt, without Replay; Continue sends finish_fight's answer.

signal finished(result: Dictionary)
## An event's next round, before the scene draws its fighters: the farm extracts the sprite sets the cache lacks (the
## round's opponents are new species), as it does before the first round.
signal round_starting(battle: BattleCore)

const METERS_PER_UNIT := 0.5  ## a core unit is 16 original pixels; an original texel is 1/32 m
const BEHIND := -4.3  ## metres from the arena's middle: where a field's pieces may stand (show_field)
const BESIDE := 6.5
const IN_FRONT := 2.8
const ARENA_UNITS := Vector2(16.0, 10.0)  ## remake/core/battle.cpp, Pace::width and height
const SEEK_SECONDS := 5  ## what left and right on the timeline move
const SPEEDS := [1, 2, 4]
const LOG_LINES := 5
const NUMBER_SECONDS := 0.9
## The sparks of the orders (invented: docs/desenho-remake-ordens.md).
const ORDER_COLORS := {"strong": Color(1.0, 0.45, 0.15), "retreat": Color(0.55, 0.8, 1.0), "cheer": Color(0.55, 1.0, 0.5)}
const BURST_SECONDS := 0.7
const PARTY_HIDES := ["Bars", "Clock", "Log", "Controls"]  ## of the HUD; the meter too, which _attach shows again
const BALLOON_SECONDS := 1.5
const ELEMENTS := ["none", "heat", "cold", "thunder", "light", "darkness"]  ## Settings.color has each one's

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
@onready var _orders: Button = %Orders
@onready var _meter: ProgressBar = %Meter
@onready var _menu: OrdersMenu = %OrdersMenu
@onready var _pause: Button = %Pause
@onready var _back: Button = %Back
@onready var _replay_tag: Label = %ReplayTag
@onready var _timeline_box: Control = %TimelineBox
@onready var _timeline: HSlider = %Timeline
@onready var _time: Label = %Time
@onready var _round_panel: RoundPanel = %RoundPanel

var _core: FarmCore
var _offer: Dictionary = {}
var _result: Dictionary = {}
var _before := {}  ## the team's records before the battle: Digimon index -> snapshot entry
var _team_names := {}  ## Digimon index -> its name on the result screen
var _names: Array[String] = []  ## by fighter
var _moves: Array[String] = []  ## the move each fighter is making, as the snapshot has it
var _skipping := false  ## no sound for what a skip runs through
var _sprites: Array[DigimonSprite] = []
var _bar_boxes: Array[Control] = []
var _numbers: Array = []  ## [Label3D, seconds left]
var _mark: Label  ## over the foe the team is told to focus on
var _podium: Node3D  ## while the champions celebrate
var _camera_was := Transform3D()
var _stands: ArenaStands  ## round a match; none in a practice nor in a hunt's fight
var _bursts: Array = []  ## [CPUParticles3D, seconds left]
var _log: Array[String] = []
var _art: ArtPacks
var _orders_open := false
var _with_orders := true  ## Settings.orders when the battle began; never in a replay
var _balloons: Array = []  ## [PanelContainer (its Label inside), seconds left, fighter]
var _finale: Finale  ## the championship's finale while it is on
var _ballooned: Array[int] = []  ## fighters given a balloon by give_order whose order event has not come yet
var _paused := false  ## a replay's Pause
var _dragging := false  ## the mouse holds the timeline: the replay waits for it
var _replay_from := ""  ## "result" (Replay on the result screen) or "menu" (start_replay); "" in a battle
var _farm_was_paused := false  ## the farm's clock before a replay from the result screen (it waits meanwhile)
var _hunt: HuntCore  ## a hunt's fight: its hunt
var _wild_name := ""  ## the wild one fought, as the result names it


func _ready() -> void:
	_speed.pressed.connect(cycle_speed)
	_skip.pressed.connect(skip)
	_orders.pressed.connect(open_orders)
	_mark = _focus_mark()
	_bars.add_child(_mark)
	_result_panel.continued.connect(func() -> void: finished.emit(_result))
	_result_panel.replay_requested.connect(replay)
	_result_panel.rematch_requested.connect(rematch)
	_pause.pressed.connect(toggle_pause)
	_back.pressed.connect(leave_replay)
	_timeline.value_changed.connect(func(value: float) -> void: seek(int(value)))
	_timeline.drag_started.connect(func() -> void: _dragging = true)
	_timeline.drag_ended.connect(func(_changed: bool) -> void: _dragging = false)
	_timeline.gui_input.connect(_on_timeline_input)
	_timeline.focus_neighbor_bottom = _timeline.get_path_to(_pause)
	_timeline.focus_neighbor_top = _timeline.get_path_to(_timeline)
	var frame := _pill(Color(0.05, 0.06, 0.1, 0.85))
	frame.border_color = Color(1.0, 0.8, 0.3)
	_timeline_box.add_theme_stylebox_override("panel", frame)
	_timeline.focus_entered.connect(frame.set_border_width_all.bind(3))
	_timeline.focus_exited.connect(frame.set_border_width_all.bind(0))
	for button: Button in [_pause, _speed, _skip, _back]:
		button.focus_neighbor_top = button.get_path_to(_timeline)
	_menu.order_chosen.connect(func(kind: String, fighter: int, target: int) -> void: give_order(kind, fighter, target))
	_menu.closed.connect(_on_menu_closed)
	MenuFocus.cover($Hud/Controls, [_menu, _result_panel, _round_panel])
	MenuFocus.cover(_timeline_box, [_menu, _result_panel, _round_panel])
	_round_panel.next_requested.connect(next_round)
	_round_panel.give_up_requested.connect(give_up)
	_speed.focus_neighbor_right = _speed.get_path_to(_skip)
	_skip.focus_neighbor_left = _skip.get_path_to(_speed)
	_pause.focus_neighbor_right = _pause.get_path_to(_speed)
	_skip.focus_neighbor_right = _skip.get_path_to(_back)
	_back.focus_neighbor_left = _back.get_path_to(_skip)
	# the meter and the replay's tag read at a glance over the grass
	var fill := StyleBoxFlat.new()
	fill.bg_color = Color(1.0, 0.8, 0.3)
	fill.set_corner_radius_all(6)
	_meter.add_theme_stylebox_override("fill", fill)
	_meter.add_theme_stylebox_override("background", _pill(Color(0.05, 0.06, 0.1, 0.85)))
	_replay_tag.add_theme_stylebox_override("normal", _pill(Color(0.05, 0.06, 0.1, 0.85)))
	_clock.add_theme_stylebox_override("normal", _pill(Color(0.05, 0.06, 0.1, 0.7)))  # over the crowd
	_replay_tag.add_theme_color_override("font_color", Color(1.0, 0.92, 0.55))


## The weather over the arena (docs/desenho-remake-clima.md), before it starts: the grass, the light and what falls.
func show_weather(weather: Dictionary) -> void:
	var kind: String = weather["kind"]
	var ground: MeshInstance3D = $Ground
	var grass: StandardMaterial3D = ground.get_active_material(0).duplicate()
	Weather.dress(grass, weather)
	ground.set_surface_override_material(0, grass)
	Weather.fall(self, kind)
	if kind.is_empty():
		return
	var environment: Environment = $Camera.environment.duplicate(true)  # the scene's own is every battle's
	var sky: ProceduralSkyMaterial = environment.sky.sky_material
	var s := FarmSky.overcast({"sun_energy": $Sun.light_energy, "sun_color": $Sun.light_color,
		"ambient_color": environment.ambient_light_color, "sky_top": sky.sky_top_color, "sky_horizon": sky.sky_horizon_color}, kind)
	$Sun.light_energy = s["sun_energy"]
	$Sun.light_color = s["sun_color"]
	environment.ambient_light_color = s["ambient_color"]
	sky.sky_top_color = s["sky_top"]
	sky.sky_horizon_color = s["sky_horizon"]
	sky.ground_horizon_color = s["sky_horizon"]
	$Camera.environment = environment


## The ground of a hunt's fight, before it starts: the gate's field (FieldBuilder.build's arguments) in the place of the
## grass, the sun and the sky. No piece stands on the arena nor between it and the
## camera.
func show_field(terrain: String, field_seed: int, night: bool, weather: Dictionary) -> void:
	var field := FieldBuilder.build(terrain, field_seed, night, weather)
	for piece: Node3D in field.get_node("Pieces").get_children():
		var at := piece.position
		if at.z >= BEHIND and absf(at.x) <= BESIDE:
			piece.position.z = BEHIND - 0.7 - absf(at.z) / 4.0  # to the back, which is what the camera sees
		elif at.z >= IN_FRONT:
			piece.free()
	add_child(field)
	$Ground.visible = false
	$Sun.visible = false
	var ground: MeshInstance3D = field.get_node("Area")
	var arena := FieldBuilder.lay(ground.get_meta("grain"), ($Arena.mesh as PlaneMesh).size)
	arena.albedo_color = Color.WHITE.darkened(0.16)
	$Arena.set_surface_override_material(0, arena)
	var falls: String = field.get_meta("weather")["kind"]
	_camera.environment = FieldBuilder.environment(String(field.get_meta("theme")), night, falls)
	if night:  # brighter than the hunt's, and from the front, for the fighters to be told apart
		var moon: DirectionalLight3D = field.get_node("Light")
		moon.rotation = $Sun.rotation
		moon.light_energy = maxf(0.6, moon.light_energy * 2.5)
		_camera.environment.ambient_light_energy = 0.7
	Weather.fall(self, falls)


## Shows `battle` (just begun by FarmCore.begin_battle for `offer`) and plays it from the next frame.
func start(core: FarmCore, a_battle: BattleCore, offer: Dictionary) -> void:
	_core = core
	_offer = offer
	var records: Array = core.snapshot().get("digimon", [])
	for i in records.size():
		_before[i] = records[i]
		_team_names[i] = GrowthText.display_name(String(records[i].get("name", records[i].get("species", ""))))
	_attach(a_battle)


## Shows a hunt's fight: `a_battle` from `a_hunt`.fight with the wild one `wild_name`. Its end goes to
## HuntCore.finish_fight, whose answer the result shows and Continue sends.
func start_hunt_fight(a_hunt: HuntCore, a_battle: BattleCore, wild_name: String) -> void:
	_hunt = a_hunt
	_wild_name = wild_name
	_attach(a_battle)


## Shows the replay `a_battle` (FarmCore.replay_battle, from the match menu): it holds on its end; Back sends
## finished({}). The farm is not touched.
func start_replay(core: FarmCore, a_battle: BattleCore) -> void:
	_core = core
	_replay_from = "menu"
	_attach(a_battle)


## Replay on the result screen: the same battle again, from FarmCore.replay_battle; at its end, or with Back, the same
## result screen. Nothing (the result stays) unless this battle is the farm's last one.
func replay() -> void:
	if not _can_replay():
		return
	var again := _core.replay_battle()
	if again == null:
		return
	_result_panel.visible = false
	_detach()
	_replay_from = "result"
	_farm_was_paused = _core.paused  # as from the match menu (farm.gd), the farm waits while the battle is replayed
	_core.paused = true
	_attach(again)


## Rematch on the result screen: FarmCore.rematch, a new battle of the same offer with the same team and strategies.
func rematch() -> void:
	if not _can_replay() or not _result_panel.visible:
		return
	var again := _core.rematch()
	if again == null:
		_show_result()  # with why not
		return
	_result_panel.visible = false
	_detach()
	_replay_from = ""
	_result = {}
	_before.clear()
	_team_names.clear()
	round_starting.emit(again)
	start(_core, again, _offer)


## What the result screen says of a rematch: {} for none to speak of, or {"refusal", "fee"}.
func _rematch_state() -> Dictionary:
	if not _can_replay() or _offer.get("event", false):
		return {}
	var refusal := _core.rematch_refusal()
	if refusal == "no_such_offer":  # a letter's challenge: once
		return {}
	return {"refusal": refusal, "fee": int(_offer.get("fee", 0))}


## A replay's Pause and Resume.
func toggle_pause() -> void:
	if battle == null or not battle.is_replay() or battle.is_over():
		return
	_paused = not _paused
	_pause.text = tr("REPLAY_RESUME") if _paused else tr("REPLAY_PAUSE")


## A replay at `tick` (BattleCore.seek), playing or paused as it was: the log of then, and nothing left in the air.
func seek(tick: int) -> void:
	if battle == null or not battle.is_replay() or _result_panel.visible:
		return
	var past := battle.seek(tick)
	_clear_effects()
	_log.clear()
	for k in range(past.size() - 1, -1, -1):  # the last lines are enough
		var line := event_line(past[k])
		if not line.is_empty():
			_log.push_front(line)
		if _log.size() == LOG_LINES:
			break
	_log_label.text = "\n".join(_log)
	_pause.disabled = false
	_skip.disabled = false
	_skipping = true  # a move already under way has no sound
	_refresh()
	_skipping = false


## Left and right on the timeline: SEEK_SECONDS back or forth.
func _on_timeline_input(event: InputEvent) -> void:
	var way := 1 if event.is_action_pressed("ui_right", true) else -1 if event.is_action_pressed("ui_left", true) else 0
	if way == 0 or battle == null:
		return
	seek(int(battle.snapshot()["ticks"]) + way * SEEK_SECONDS * 60)
	_timeline.accept_event()


## A replay's Back: the result screen again (from Replay), or finished({}) (from the match menu).
func leave_replay() -> void:
	if battle == null or not battle.is_replay():
		return
	if _replay_from == "result":
		_show_result()
	else:
		finished.emit({})


## Puts `a_battle` on the scene: its fighters, their bars, the controls of a battle or of a replay.
func _attach(a_battle: BattleCore) -> void:
	battle = a_battle
	add_child(battle)
	battle.set_process(false)
	battle.battle_event.connect(_on_event)
	battle.battle_over.connect(_on_over)
	var fighters: Array = battle.snapshot().get("fighters", [])
	for f: Dictionary in fighters:
		_names.append(GrowthText.display_name(String(f["name"])))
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
	_orders.text = tr("ORDERS")
	_pause.text = tr("REPLAY_PAUSE")
	_back.text = tr("REPLAY_BACK")
	_replay_tag.text = tr("REPLAY")
	var replaying := battle.is_replay()
	_paused = false
	_with_orders = Settings.orders and not replaying
	_orders.visible = _with_orders
	_meter.visible = _with_orders
	_pause.visible = replaying
	_back.visible = replaying
	_replay_tag.visible = replaying
	_dragging = false
	_timeline.set_value_no_signal(0)  # the last replay's, past a shorter one's end, would seek
	_timeline.max_value = maxi(1, battle.length())
	_timeline_box.visible = replaying
	_pause.disabled = false
	_skip.disabled = false
	_speed.focus_neighbor_left = _speed.get_path_to(_pause if replaying else _orders if _with_orders else _skip)
	_moves.clear()
	if _stands == null and _hunt == null and not battle.is_practice():
		_stands = ArenaStands.new()
		add_child(_stands)
	_play_song()
	_meter_marks()
	(_pause if replaying else _skip).grab_focus()
	_refresh()


## Takes the battle off the scene, with all it drew.
func _detach() -> void:
	_end_party()
	if battle != null:
		remove_child(battle)
		battle.queue_free()
		battle = null
	_clear_effects()
	for node in _sprites:
		node.queue_free()
	for node in _bar_boxes:
		node.queue_free()
	_sprites.clear()
	_bar_boxes.clear()
	_names.clear()
	_ballooned.clear()
	_log.clear()
	_log_label.text = ""


func _clear_effects() -> void:
	for list in [_numbers, _bursts, _balloons]:
		for item in list:
			item[0].queue_free()
		list.clear()


## Plays `delta` seconds of the battle at its speed and moves what is on screen.
func advance(delta: float) -> void:
	if battle == null:
		return
	# the orders' menu pauses the battle (its orders' lengths with it); a replay has Pause; nothing plays under the
	# result screen
	if not _orders_open and not _paused and not _dragging and not _result_panel.visible and not _round_panel.visible:
		battle.advance(delta)
	_age(delta)
	_refresh()


func _process(delta: float) -> void:
	advance(delta)


## 1x, 2x, 4x, 1x...
func cycle_speed() -> void:
	if battle == null or _orders_open:
		return
	battle.speed = SPEEDS[(SPEEDS.find(battle.speed) + 1) % SPEEDS.size()]
	_speed.text = tr("SPEED_N") % battle.speed


## To the end at once (the same end as playing it: the battle does not depend on the frames).
func skip() -> void:
	if _finale != null:  # the finale's next page
		_finale.skip()
		return
	if battle != null and not battle.is_over() and not _orders_open and not _result_panel.visible \
			and not _round_panel.visible:
		_skipping = true
		battle.skip()
		_skipping = false
		_refresh()


## Opens the orders' menu, which pauses the battle; nothing once it is over, in a replay, with the
## result up or with the orders off.
func open_orders() -> void:
	if battle == null or battle.is_over() or not _with_orders or _orders_open or _result_panel.visible \
			or _round_panel.visible:
		return
	_orders_open = true
	_menu.open(battle, _names)


## Gives the order: BattleCore.order's answer; accepted, a balloon over each Digimon it went to (the order, or that it
## ignored it, fighter by fighter: a Focus reaches the whole team) and, with the next tick's events, a line for each in
## the log.
func give_order(kind: String, fighter: int, target: int) -> Dictionary:
	if battle == null:
		return {"accepted": false, "obeyed": false, "refusal": "over", "cost": 0, "recipients": []}
	var r := battle.order(kind, fighter, target)
	for to: Dictionary in r.get("recipients", []):
		_balloon(int(to["fighter"]), tr(OrdersMenu.NAMES.get(kind, kind)) if to["obeyed"] else tr("ORDER_IGNORED"))
		if to["obeyed"]:
			_order_sparks(int(to["fighter"]), kind)
		_ballooned.append(int(to["fighter"]))
	_refresh()
	return r


## FarmCore.finish_battle's answer, once the battle is over; {} before.
func result() -> Dictionary:
	return _result


## What the screen shows: counts of what is drawn, the texts, and the result screen's texts.
func shown() -> Dictionary:
	return {"fighters": _names.size(), "sprites": _sprites.size(), "bars": _bar_boxes.size(), "clock": _clock.text,
		"speed": battle.speed if battle != null else 1, "over": battle != null and battle.is_over(),
		"log": Array(_log), "numbers": _numbers.size(), "result": _result_panel.shown(),
		"meter": battle.meter() if battle != null else 0, "orders_open": _orders_open,
		"balloons": _balloons.map(func(b: Array) -> String: return (b[0].get_child(0) as Label).text),
		"names": Array(_names),
		"replay": battle != null and battle.is_replay(), "paused": _paused,
		"timeline": _time.text if _timeline_box.visible else "", "round_panel": _round_panel.shown(),
		"event": _core.event_state() if _core != null else {}, "finale": _finale.shown() if _finale != null else {}}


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
		"order":
			var order := tr(OrdersMenu.NAMES.get(String(e.get("order", "")), String(e.get("order", ""))))
			return (tr("LOG_ORDER") if e.get("obeyed", false) else tr("LOG_ORDER_IGNORED")) % [actor, order]
	return ""


func _input(event: InputEvent) -> void:
	if battle == null or _result_panel.visible or _round_panel.visible or _finale != null:
		return
	if event.is_action_pressed("battle_speed"):
		cycle_speed()
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("battle_orders") and not _orders_open:
		open_orders()
		get_viewport().set_input_as_handled()
	elif battle.is_replay() and event.is_action_pressed("ui_cancel"):
		leave_replay()
		get_viewport().set_input_as_handled()


func _on_menu_closed() -> void:
	_orders_open = false
	if _orders.is_visible_in_tree():
		_orders.grab_focus()


func _name_of(fighter: int) -> String:
	return _names[fighter] if fighter >= 0 and fighter < _names.size() else ""


## The battle's song: its arena's (ov019:0x02117728). A hunt's fight has the tutorial fight's (invented:
## docs/desenho-remake-som.md, "Que som onde").
func _play_song() -> void:
	if _hunt != null:
		Sound.music("SEQ_N_10")
	else:
		Sound.arena_music(int(battle.snapshot().get("field", 0)))


## The original's song of the result: all won, or not (ov008:0x02114B48).
func _play_result(won: bool) -> void:
	Sound.music("SEQ_N_15" if won else "SEQ_N_14")


## A hit's sound is its move's (ov019:0x02137A6C); one that does nothing and a fall have their own (docs/rom-facts.md,
## "Som").
func _sound_of(e: Dictionary) -> void:
	if _skipping:
		return
	match String(e.get("kind", "")):
		"hit":
			Sound.move_sound(String(e.get("move", "")), "hit")
		"no_damage":
			Sound.effect("BATTLE_SE_067_2")
		"fell":
			Sound.effect("BATTLE_SE_066_5")


func _on_event(e: Dictionary) -> void:
	_sound_of(e)
	if _stands != null:
		_stands.cheer("fell" if e.get("kind", "") == "fell" else "critical" if e.get("critical", false) else "")
	var line := event_line(e)
	if not line.is_empty():
		_log.append(line)
		while _log.size() > LOG_LINES:
			_log.pop_front()
		_log_label.text = "\n".join(_log)
	if e.get("kind", "") == "order":  # given here, its balloons are up; in a replay the events bring them
		var actor := int(e.get("actor", -1))
		if _ballooned.has(actor):
			_ballooned.erase(actor)
		elif actor >= 0 and actor < _sprites.size():
			var order := tr(OrdersMenu.NAMES.get(String(e.get("order", "")), ""))
			_balloon(actor, order if e.get("obeyed", false) else tr("ORDER_IGNORED"))
			if e.get("obeyed", false):
				_order_sparks(actor, String(e.get("order", "")))
		return
	var target := int(e.get("target", -1))
	if target < 0 or target >= _sprites.size():
		return
	if e["kind"] == "hit" or e["kind"] == "no_damage":
		_number(target, int(e["amount"]) if e["kind"] == "hit" else 0, e.get("critical", false))
		if int(e.get("actor", -1)) >= 0:
			_burst(target, String(e.get("element", "none")))


func _on_over(_end: Dictionary) -> void:
	_refresh()
	if _stands != null:
		_stands.cheer("over")
	if battle.is_replay():  # the farm changed with the battle, not with its replay
		_pause.disabled = true
		_skip.disabled = true
		if _replay_from == "result":
			_show_result()
		else:
			_back.grab_focus()
		return
	if _hunt != null:
		_result = _hunt.finish_fight(battle)
		_play_result(_result.get("down", false))
		_result_panel.show_hunt(_result, _wild_name)
		return
	if _offer.get("event", false):
		var r := _core.finish_round(battle)
		if r.get("over", true):
			_result = r
			if r.get("champion", false):
				_start_finale()
			else:
				_show_result()
		else:
			_round_panel.show_round(r, _core.event_state())
		return
	_result = _core.finish_battle(battle)
	_show_result()


## The finale over the scene with the champion team (the player's side of the last round); the result after it.
func _start_finale() -> void:
	var team := []
	for f: Dictionary in battle.snapshot().get("fighters", []):
		if int(f.get("side", 0)) == 0:
			team.append({"name": f.get("name", ""), "species": f.get("species", "")})
	_begin_party()
	_finale = preload("res://scenes/finale.tscn").instantiate()
	_result_panel.get_parent().add_child(_finale)
	_finale.finished.connect(func() -> void:
		_finale.queue_free()
		_finale = null
		_show_result())
	_finale.start(team)


## The champions on a podium in the middle of the arena, seen from nearer, with the crowd up and paper falling: behind the
## finale and the result after it, until the scene shows a battle again.
func _begin_party() -> void:
	_clear_effects()
	for name in PARTY_HIDES:
		(get_node("Hud/" + name) as Control).visible = false
	_meter.visible = false
	_mark.visible = false
	_podium = Node3D.new()
	_podium.name = "Podium"
	add_child(_podium)
	var champions: Array[DigimonSprite] = []
	var fighters: Array = battle.snapshot().get("fighters", [])
	for i in mini(fighters.size(), _sprites.size()):
		_sprites[i].visible = int(fighters[i]["side"]) == 0
		if _sprites[i].visible:
			champions.append(_sprites[i])
	var apart := 1.5
	var tallest := 1.0
	for sprite in champions:
		if sprite.sprite_frames != null:
			apart = maxf(apart, sprite.get_aabb().size.x * 0.85)
			tallest = maxf(tallest, sprite.get_aabb().end.y)
	for i in champions.size():
		var from_middle := i - (champions.size() - 1) / 2.0
		var step := MeshInstance3D.new()
		var box := BoxMesh.new()
		box.size = Vector3(apart, 0.5 if absf(from_middle) < 0.6 else 0.3, 1.2)
		step.mesh = box
		step.material_override = FieldBuilder.textured(ArenaStands.STONE, FieldBuilder.STONE)
		step.position = Vector3(from_middle * apart, box.size.y / 2.0, 0)
		_podium.add_child(step)
		champions[i].position = Vector3(step.position.x, box.size.y, 0.1)
		champions[i].modulate = Color.WHITE
		champions[i].play_pose("win")
	_podium.add_child(_confetti())
	_camera_was = _camera.transform
	_camera.rotation_degrees = Vector3(-28, 0, 0)  # the ground's far edge stays above the screen
	var far := maxf(8.0, maxf(tallest * 3.4, champions.size() * apart * 1.6))
	_camera.position = Vector3(0, tallest * 0.5 + 0.4, 0) + _camera.basis.z * far
	if _stands != null:
		_stands.party()


func _end_party() -> void:
	if _podium == null:
		return
	remove_child(_podium)
	_podium.queue_free()
	_podium = null
	_camera.transform = _camera_was
	for name in PARTY_HIDES:
		(get_node("Hud/" + name) as Control).visible = true
	if _stands != null:
		_stands.party(false)


static func _confetti() -> CPUParticles3D:
	var paper := Weather.falling("snow", Vector2(14, 8))
	paper.name = "Confetti"
	var material := StandardMaterial3D.new()
	material.vertex_color_use_as_albedo = true
	material.cull_mode = BaseMaterial3D.CULL_DISABLED
	var quad := QuadMesh.new()
	quad.size = Vector2(0.08, 0.12)
	quad.material = material
	paper.mesh = quad
	paper.amount = 240
	paper.angle_min = -180.0
	paper.angle_max = 180.0
	paper.angular_velocity_min = -200.0
	paper.angular_velocity_max = 200.0
	paper.particle_flag_rotate_y = true
	var colors := Gradient.new()
	colors.interpolation_mode = Gradient.GRADIENT_INTERPOLATE_CONSTANT
	colors.offsets = PackedFloat32Array([0.0, 0.2, 0.4, 0.6, 0.8])
	colors.colors = PackedColorArray([Color(0.95, 0.3, 0.3), Color(1.0, 0.8, 0.25), Color(0.35, 0.8, 0.4),
			Color(0.3, 0.6, 1.0), Color(0.95, 0.95, 0.95)])
	paper.color_initial_ramp = colors
	return paper


## "Next round" on the panel: the event's next battle (FarmCore.next_round) on the scene in place of the last one.
func next_round() -> void:
	if not _round_panel.visible:
		return
	var next := _core.next_round()
	if next == null:
		return
	round_starting.emit(next)
	_round_panel.visible = false
	_detach()
	_attach(next)


## "Give up" on the panel: FarmCore.give_up ends the event; its result screen.
func give_up() -> void:
	if not _round_panel.visible:
		return
	var r := _core.give_up()
	if String(r.get("refusal", "")) != "":
		return
	_round_panel.visible = false
	_result = r
	_show_result()


## The result screen of the battle (kept: a replay shows it again; the farm's clock as it was before the replay).
func _show_result() -> void:
	if battle != null and battle.is_replay() and _replay_from == "result":
		_core.paused = _farm_was_paused
	_play_result(_result.get("won", false))
	var names := {}
	for f: Dictionary in _result.get("fighters", []):
		names[int(f["digimon"])] = _team_names.get(int(f["digimon"]), "?")
	_result_panel.show_result(_result, _before, names, _offer, _can_replay(), _rematch_state())


## This battle can be replayed: the farm took its end (finish_battle refused nothing), so it is the farm's last one.
func _can_replay() -> bool:
	return _core != null and not _result.is_empty() and String(_result.get("refusal", "")) == "" \
		and not _core.last_battle().is_empty()


## A number over the fighter that rises and fades (NUMBER_SECONDS); bigger for a critical.
func _number(fighter: int, amount: int, critical: bool) -> void:
	var label := Label3D.new()
	label.text = str(amount) if amount > 0 else tr("LOG_MISS")
	label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	label.no_depth_test = true
	label.font_size = Settings.font(64 if critical else 44)
	label.outline_size = 12
	label.modulate = Color(1.0, 0.85, 0.3) if critical else Color(1, 1, 1)
	label.pixel_size = 0.004
	label.position = _top_of(fighter) + Vector3(0, 0.1, 0)
	_effects.add_child(label)
	_numbers.append([label, NUMBER_SECONDS])


## A balloon over the fighter's bars with an order's text, for BALLOON_SECONDS; it follows the fighter.
func _balloon(fighter: int, text: String) -> void:
	if fighter < 0 or fighter >= _sprites.size():
		return
	var balloon := PanelContainer.new()
	balloon.mouse_filter = Control.MOUSE_FILTER_IGNORE
	balloon.add_theme_stylebox_override("panel", _pill(Color(0.05, 0.06, 0.1, 0.88)))
	var label := Label.new()
	label.text = text
	label.add_theme_font_size_override("font_size", Settings.font(30))
	label.add_theme_color_override("font_color", Color(1.0, 0.92, 0.55))
	balloon.add_child(label)
	_bars.add_child(balloon)
	balloon.size = balloon.get_combined_minimum_size()
	_balloons.append([balloon, BALLOON_SECONDS, fighter])
	_place_balloon(_balloons[-1])


## A balloon centred over its fighter's bars.
func _place_balloon(b: Array) -> void:
	var balloon: Control = b[0]
	var box := _bar_boxes[int(b[2])]
	balloon.size = balloon.get_combined_minimum_size()
	balloon.position = Vector2(box.position.x + (box.size.x - balloon.size.x) / 2.0, box.position.y - balloon.size.y - 6.0)
	balloon.visible = box.visible


## A rounded panel of `color`, with room around its text.
func _pill(color: Color) -> StyleBoxFlat:
	var box := StyleBoxFlat.new()
	box.bg_color = color
	box.set_corner_radius_all(10)
	box.content_margin_left = 14
	box.content_margin_right = 14
	box.content_margin_top = 4
	box.content_margin_bottom = 4
	return box


## A mark on the meter at each order's cost.
func _meter_marks() -> void:
	for child in _meter.get_children():
		child.queue_free()
	var costs: Dictionary = battle.costs()
	for cost in costs.values():
		var mark := ColorRect.new()
		mark.color = Color(1, 1, 1, 0.8)
		mark.mouse_filter = Control.MOUSE_FILTER_IGNORE
		mark.anchor_left = float(cost) / 100.0
		mark.anchor_right = mark.anchor_left
		mark.anchor_bottom = 1.0
		mark.offset_left = -1.0
		mark.offset_right = 1.0
		_meter.add_child(mark)


## A short burst of sparks in the move's element at the fighter.
func _burst(fighter: int, element: String) -> void:
	var burst := _sparks(fighter, Settings.color(element if element in ELEMENTS else "none"))
	burst.direction = Vector3(0, 1, 0)
	burst.spread = 70.0
	burst.initial_velocity_min = 1.5
	burst.initial_velocity_max = 3.0
	burst.gravity = Vector3(0, -6, 0)
	burst.position.y += 0.5
	_fly(burst)


## The sparks of an order just obeyed, each with its own way as well as its colour: Strong shoots up, Retreat spreads
## on the ground, Cheer rises slowly round the Digimon. Focus has its mark instead.
func _order_sparks(fighter: int, kind: String) -> void:
	if fighter < 0 or fighter >= _sprites.size() or not ORDER_COLORS.has(kind):
		return
	var burst := _sparks(fighter, ORDER_COLORS[kind])
	burst.gravity = Vector3.ZERO
	burst.direction = Vector3(0, 1, 0)
	burst.spread = 0.0
	burst.emission_shape = CPUParticles3D.EMISSION_SHAPE_RING
	burst.emission_ring_axis = Vector3(0, 1, 0)
	burst.emission_ring_height = 0.0
	burst.emission_ring_radius = 0.45
	burst.emission_ring_inner_radius = 0.3
	burst.position.y += _sprites[fighter].get_aabb().position.y + 0.05  # where the drawing ends
	match kind:
		"strong":
			burst.initial_velocity_min = 2.0
			burst.initial_velocity_max = 4.0
		"retreat":
			burst.direction = Vector3(1, 0, 0)
			burst.spread = 180.0
			burst.flatness = 1.0
			burst.initial_velocity_min = 1.5
			burst.initial_velocity_max = 2.0
		"cheer":
			burst.explosiveness = 0.3
			burst.initial_velocity_min = 0.6
			burst.initial_velocity_max = 1.2
	_fly(burst)


## The arrow over the bars of the foe that is focused on, hidden until there is one.
func _focus_mark() -> Label:
	var mark := Label.new()
	mark.name = "FocusMark"
	mark.text = "▼"
	mark.add_theme_font_size_override("font_size", 40)
	mark.add_theme_color_override("font_color", Color(1.0, 0.78, 0.2))
	mark.add_theme_color_override("font_outline_color", Color.BLACK)
	mark.add_theme_constant_override("outline_size", 10)
	mark.mouse_filter = Control.MOUSE_FILTER_IGNORE
	mark.visible = false
	return mark


## A burst of sparks at the fighter's feet, for BURST_SECONDS. The caller says how they fly and then calls
## _fly: born before that, they would all stand still at one point.
func _sparks(fighter: int, color: Color) -> CPUParticles3D:
	var burst := CPUParticles3D.new()
	var mesh := SphereMesh.new()
	mesh.radius = 0.04
	mesh.height = 0.08
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.albedo_color = color
	material.emission_enabled = true
	material.emission = material.albedo_color
	mesh.material = material
	burst.mesh = mesh
	burst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	burst.amount = 24
	burst.lifetime = BURST_SECONDS
	burst.one_shot = true
	burst.explosiveness = 1.0
	burst.position = _sprites[fighter].position
	burst.emitting = false
	return burst


func _fly(burst: CPUParticles3D) -> void:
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
	for b in _balloons:
		b[1] -= delta
		(b[0] as Control).modulate.a = clampf(b[1] / 0.4, 0.0, 1.0)
	for list in [_numbers, _bursts, _balloons]:
		for k in range(list.size() - 1, -1, -1):
			if list[k][1] <= 0.0:
				list[k][0].queue_free()
				list.remove_at(k)


func _refresh() -> void:
	if battle == null or _podium != null:  # the champions stay where the party put them
		return
	var s := battle.snapshot()
	_meter.value = int(s.get("meter", 0))
	var seconds := int(s.get("seconds_left", 0))
	_clock.text = "%d:%02d" % [seconds / 60, seconds % 60]
	if battle.is_replay():
		var at := int(s.get("ticks", 0))
		_timeline.set_value_no_signal(at)
		_time.text = "%d:%02d / %d:%02d" % [at / 3600, at / 60 % 60, battle.length() / 3600, battle.length() / 60 % 60]
	var fighters: Array = s.get("fighters", [])
	for i in mini(fighters.size(), _sprites.size()):
		var f: Dictionary = fighters[i]
		var sprite := _sprites[i]
		sprite.position = _arena_point(float(f["x"]), float(f["y"]))
		sprite.play_pose(String(f["anim"]))
		if _moves.size() <= i:
			_moves.append("")
		if _moves[i] != String(f["move"]):  # a move begins: its caster's sound (ov019:0x02137AF8)
			_moves[i] = f["move"]
			if not _skipping and not battle.is_over():
				Sound.move_sound(_moves[i], "cast")
		sprite.look(_foe_x(fighters, i) - float(f["x"]))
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
	for b in _balloons:
		_place_balloon(b)
	var focus := -1
	for f: Dictionary in fighters:
		focus = maxi(focus, int(f["focus"]))
	_mark.visible = focus >= 0 and focus < _sprites.size() and not battle.is_over()
	if _mark.visible:
		var box := _bar_boxes[focus]
		_mark.size = _mark.get_combined_minimum_size()
		_mark.position = box.position + Vector2((box.size.x - _mark.size.x) / 2.0, -_mark.size.y)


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
	for color: Color in [Settings.color("hp"), Settings.color("tp")]:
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
