class_name GameSettings
extends Node
## The player's comfort (docs/desenho-remake-conforto.md), the autoload Settings: the farm's speed, the size of the
## text, the safe colours and the controls. Kept in user://settings.cfg beside the sound's section (SoundPlayer); what
## is missing or strange in the file is the default. All of it is invented; the game's rules do not depend on it.

## Something changed: a screen that shows it draws again.
signal changed

const SPEEDS := [0.5, 1.0, 2.0, 4.0]
const LANGUAGES := ["en", "pt"]
const TEXT_SCALES := [1.0, 1.15, 1.3]
const SCREEN := Vector2(1920, 1080)  ## the size the screens are drawn for (project.godot)
const MARGIN := 20.0  ## what a panel that shrinks leaves free around it

const COLORS := {"hp": Color(0.35, 0.82, 0.45), "tp": Color(0.38, 0.62, 1.0),
	"state_healthy": Color(0.55, 0.9, 0.6), "state_injured": Color(1, 0.75, 0.35), "state_sick": Color(0.85, 0.7, 1),
	"state_near_death": Color(1, 0.45, 0.45),
	"none": Color(1.0, 0.95, 0.8), "heat": Color(1.0, 0.45, 0.15), "cold": Color(0.55, 0.85, 1.0),
	"thunder": Color(1.0, 0.92, 0.3), "light": Color(1.0, 1.0, 0.85), "darkness": Color(0.6, 0.35, 0.9),
	"stage_0": Color(0.9, 0.9, 0.9), "stage_1": Color(1.0, 0.75, 0.85), "stage_2": Color(1.0, 0.6, 0.75),
	"stage_3": Color(0.55, 0.9, 0.45), "stage_4": Color(0.4, 0.7, 1.0), "stage_5": Color(1.0, 0.65, 0.25),
	"stage_6": Color(0.85, 0.5, 1.0)}
## From the palette of Okabe and Ito, made for the colour-blind.
const SAFE_COLORS := {"hp": Color("f0e442"), "tp": Color("56b4e9"),
	"state_healthy": Color("56b4e9"), "state_injured": Color("f0e442"), "state_sick": Color("cc79a7"),
	"state_near_death": Color("d55e00"),
	"none": Color.WHITE, "heat": Color("d55e00"), "cold": Color("56b4e9"), "thunder": Color("f0e442"),
	"light": Color.WHITE, "darkness": Color("0072b2"),
	"stage_0": Color.WHITE, "stage_1": Color("cc79a7"), "stage_2": Color("f0e442"), "stage_3": Color("009e73"),
	"stage_4": Color("56b4e9"), "stage_5": Color("e69f00"), "stage_6": Color("d55e00")}

## The actions the player can change, in the order of the controls page, and the screens each one works on: the same
## key may do two things only on different screens. "menu" is any menu; "farm" is the farm with none open.
const ACTIONS := {
	"ui_accept": ["menu", "battle"], "ui_cancel": ["menu", "farm", "battle", "hunt"],
	"sheet_prev": ["menu"], "sheet_next": ["menu"], "pack_remove": ["menu"],
	"open_status": ["farm", "menu"], "open_match": ["farm"], "open_hunt": ["farm"], "open_shop": ["farm"],
	"open_mail": ["farm"], "open_cages": ["farm"],
	"clock_slower": ["farm"], "clock_faster": ["farm"], "clock_pause": ["farm"], "clock_skip": ["farm"],
	"battle_orders": ["battle"], "battle_speed": ["battle"],
	"hunt_up": ["hunt"], "hunt_down": ["hunt"], "hunt_left": ["hunt"], "hunt_right": ["hunt"],
	"hunt_act": ["hunt"], "hunt_target": ["hunt"], "hunt_use": ["hunt"], "hunt_kit": ["hunt"], "hunt_menu": ["hunt"],
	"sound_mute": ["menu", "farm", "battle", "hunt"]}
## Newer than the files of some players: where the player already uses its button, it takes the first free of SPARE.
const LATER := ["pack_remove"]
const SPARE := [KEY_DELETE, KEY_BACKSPACE, KEY_INSERT, KEY_F9, KEY_F10, KEY_F11, "b2", "b7", "b8", "b4", "b6", "b3"]
## Always as they are, so that nobody gets stuck: these keys of any action stay and go to no other.
const FIXED_KEYS := [KEY_ENTER, KEY_KP_ENTER, KEY_ESCAPE]
## What walks: fixed too, but the farm with no menu open does not walk and may use them.
const WALK_KEYS := [KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN]
const WALK_BUTTONS := [JOY_BUTTON_DPAD_LEFT, JOY_BUTTON_DPAD_RIGHT, JOY_BUTTON_DPAD_UP, JOY_BUTTON_DPAD_DOWN]
## What the hunt reads as held (hunt_scene.gd). Only these may be on a trigger, which says "pressed" again at every bit
## it moves.
const HELD := ["hunt_act", "hunt_target", "hunt_use", "hunt_kit"]
const TRIGGERS := [JOY_AXIS_TRIGGER_LEFT, JOY_AXIS_TRIGGER_RIGHT]

## The sticks that may walk, and how far one moves before the hunt sees it (docs/desenho-remake-analogico.md).
const STICKS := ["left", "right", "both"]
const STICK_SLACKS := [0.2, 0.35, 0.5]

const KEY_NAMES := {KEY_LEFT: "←", KEY_RIGHT: "→", KEY_UP: "↑", KEY_DOWN: "↓", KEY_ESCAPE: "Esc", KEY_ENTER: "Enter",
	KEY_COMMA: ",", KEY_PERIOD: ".", KEY_SEMICOLON: ";", KEY_SLASH: "/", KEY_MINUS: "-", KEY_EQUAL: "="}
const BUTTON_NAMES := {JOY_BUTTON_A: "A", JOY_BUTTON_B: "B", JOY_BUTTON_X: "X", JOY_BUTTON_Y: "Y",
	JOY_BUTTON_BACK: "Select", JOY_BUTTON_START: "Start", JOY_BUTTON_LEFT_STICK: "L3", JOY_BUTTON_RIGHT_STICK: "R3",
	JOY_BUTTON_LEFT_SHOULDER: "L", JOY_BUTTON_RIGHT_SHOULDER: "R", JOY_BUTTON_DPAD_UP: "↑", JOY_BUTTON_DPAD_DOWN: "↓",
	JOY_BUTTON_DPAD_LEFT: "←", JOY_BUTTON_DPAD_RIGHT: "→"}

## Where the settings are kept; "" keeps nothing. Tests point it at a file of their own.
var settings_path := default_path()
## The farm's speed, one of SPEEDS. The player's pause is not kept (farm.gd).
var clock_speed := 1.0:
	set(value):
		clock_speed = value if value in SPEEDS else 1.0
		_touch()
## An index of TEXT_SCALES.
var text_size := 0:
	set(value):
		text_size = clampi(value, 0, TEXT_SCALES.size() - 1)
		_touch()
## The palette the colour-blind can tell apart.
var safe_colors := false:
	set(value):
		safe_colors = value
		_touch()
## Whether the player gives orders in a battle; off, it is the original's: the Digimon alone.
var orders := true:
	set(value):
		orders = value
		_touch()
## One of LANGUAGES, or "" for the system's (never chosen).
var language := "":
	set(value):
		language = value if value in LANGUAGES else ""
		if not language.is_empty():
			TranslationServer.set_locale(language)
		_touch()
## One of STICKS: what walks on a hunt and in the menus, beside the directional.
var stick := "left":
	set(value):
		stick = value if value in STICKS else "left"
		_put_stick()
		_touch()
## An index of STICK_SLACKS, for the hunt; the menus' own is the engine's.
var stick_slack := 0:
	set(value):
		stick_slack = clampi(value, 0, STICK_SLACKS.size() - 1)
		_put_stick()
		_touch()
## The last thing pressed was the controller's: the hints name its buttons.
var uses_pad := false:
	set(value):
		if value != uses_pad:
			uses_pad = value
			_say_again()

var _tilts := {}  ## [device, axis] of a stick -> -1, 0 or 1: the way it is tilted
var _tilted_now := false  ## the event being told is a tilt that begins
var _said := {}  ## each text of say -> its key
var _dirty := false
var _defaults := {}  ## action -> its events in the project
var _loading := false
var _font_sizes := {}  ## the theme's own: type -> size; "" for the default


## The player's file; none for the tests and the pictures (-s, --render-1080p), which must not depend on it. User
## argument: --settings FILE (this one instead).
static func default_path() -> String:
	var args := OS.get_cmdline_user_args()
	var at := args.find("--settings")
	if at >= 0 and at + 1 < args.size():
		return args[at + 1]
	var test := "-s" in OS.get_cmdline_args() or "--script" in OS.get_cmdline_args() \
			or "--render-1080p" in OS.get_cmdline_user_args()
	return "" if test else "user://settings.cfg"


func _init() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS


func _ready() -> void:
	var theme := ThemeDB.get_project_theme()
	_font_sizes[""] = theme.default_font_size
	for type in theme.get_font_size_type_list():
		_font_sizes[type] = theme.get_font_size("font_size", type)
	changed.connect(_dress)
	get_tree().node_added.connect(_on_node_added)
	for action: String in ACTIONS:
		_defaults[action] = InputMap.action_get_events(action)
	uses_pad = not Input.get_connected_joypads().is_empty()
	load_settings()


func _touch() -> void:
	if not _loading:
		_dirty = true
		changed.emit()


func load_settings() -> void:
	_loading = true
	var file := ConfigFile.new()
	if FileAccess.file_exists(settings_path):
		file.parse(FileAccess.get_file_as_string(settings_path))
	var speed: Variant = file.get_value("comfort", "clock_speed", 1.0)
	clock_speed = float(speed) if speed is float or speed is int else 1.0
	var size: Variant = file.get_value("comfort", "text_size", 0)
	text_size = size if size is int else 0
	var safe: Variant = file.get_value("comfort", "safe_colors", false)
	safe_colors = safe is bool and safe
	var kept_orders: Variant = file.get_value("comfort", "orders", true)
	orders = kept_orders if kept_orders is bool else true
	var kept_language: Variant = file.get_value("comfort", "language", "")
	language = kept_language if kept_language is String else ""
	_put_defaults()
	for action: String in ACTIONS:
		for pad: bool in [false, true]:
			var key := action + ("_pad" if pad else "_key")
			var kept: Variant = file.get_value("controls", key) if file.has_section_key("controls", key) else null
			var events := _read_events(action, kept, pad) if kept is Array else ([] as Array[InputEvent])
			if not events.is_empty():
				_replace(action, pad, events)
	var kept_stick: Variant = file.get_value("controls", "stick", "left")
	stick = kept_stick if kept_stick is String else "left"
	var slack: Variant = file.get_value("controls", "stick_slack", 0)
	stick_slack = slack if slack is int else 0
	for action: String in LATER:
		for pad: bool in [false, true]:
			if not file.has_section_key("controls", action + ("_pad" if pad else "_key")):
				_make_room(action, pad)
	if not conflicts().is_empty():  # a file edited by hand: two actions on one key
		_put_defaults()
	_loading = false
	_dirty = false
	changed.emit()


func _make_room(action: String, pad: bool) -> void:
	for code: Variant in [null] + SPARE:
		if conflicts().all(func(c: Array) -> bool: return not action in c):
			return
		if code != null and pad == (code is String):
			_replace(action, pad, [_from_code(code)])


## Keeps what changed, with whatever else is in the file.
func save_settings() -> void:
	if not _dirty or settings_path.is_empty():
		return
	var file := ConfigFile.new()
	if FileAccess.file_exists(settings_path) and file.parse(FileAccess.get_file_as_string(settings_path)) != OK:
		file.clear()
	file.set_value("comfort", "clock_speed", clock_speed)
	file.set_value("comfort", "text_size", text_size)
	file.set_value("comfort", "safe_colors", safe_colors)
	file.set_value("comfort", "orders", orders)
	if not language.is_empty():
		file.set_value("comfort", "language", language)
	if file.has_section("controls"):
		file.erase_section("controls")
	if stick != "left":
		file.set_value("controls", "stick", stick)
	if stick_slack != 0:
		file.set_value("controls", "stick_slack", stick_slack)
	for action: String in ACTIONS:
		for pad: bool in [false, true]:
			if pad and _walks(action):
				continue  # the stick's, above
			var now := _codes(_events(action, pad))
			if now != _codes(_of_kind(_defaults[action], pad)):
				file.set_value("controls", action + ("_pad" if pad else "_key"), now)
	if file.save(settings_path) == OK:
		_dirty = false


func _exit_tree() -> void:
	save_settings()


func _input(event: InputEvent) -> void:
	if event is InputEventJoypadMotion:
		var way := int(event.axis_value > 0.5) - int(event.axis_value < -0.5)
		_tilted_now = way != 0 and way != _tilts.get([event.device, event.axis], 0)
		_tilts[[event.device, event.axis]] = way
	if event is InputEventJoypadButton or (event is InputEventJoypadMotion and absf(event.axis_value) > 0.5):
		uses_pad = true
	elif event is InputEventKey or event is InputEventMouseButton:
		uses_pad = false


## -1 or 1 when `event`, told to `line`, asks for what is before or after with left or right, else 0. A stick tells every
## bit it moves: a tilt is one step. The line keeps the event, so that the focus stays.
func step_of(event: InputEvent, line: Control) -> int:
	var way := int(event.is_action_pressed("ui_right", true)) - int(event.is_action_pressed("ui_left", true))
	if way != 0:
		line.accept_event()
	return way if not event.is_echo() and (not event is InputEventJoypadMotion or _tilted_now) else 0


## For who keeps the events to itself for a while: how the sticks were is not known any more.
func forget_tilts() -> void:
	_tilts.clear()


# The text and the colours -------------------------------------------------------------------------------------------

## `size` as the player reads it, for what does not take it from the theme.
func font(size: int) -> int:
	return roundi(size * TEXT_SCALES[text_size])


## A colour with a meaning, by its name in COLORS.
func color(name: String) -> Color:
	return (SAFE_COLORS if safe_colors else COLORS)[name]


func _dress() -> void:
	var theme := ThemeDB.get_project_theme()
	for type: String in _font_sizes:
		if type.is_empty():
			theme.default_font_size = font(_font_sizes[type])
		else:
			theme.set_font_size("font_size", type, font(_font_sizes[type]))
	for pair: Array in [["HpBar", "hp"], ["TpBar", "tp"]]:
		(theme.get_stylebox("fill", pair[0]) as StyleBoxFlat).bg_color = color(pair[1])


## Every screen's panel stands in the middle: one larger than the screen is drawn smaller, whole.
func _on_node_added(node: Node) -> void:
	if node is PanelContainer and String(node.name) in ["Panel", "KitPanel"] and not node.resized.is_connected(_fit.bind(node)):
		node.resized.connect(_fit.bind(node))


static func _fit(panel: Control) -> void:
	var room := SCREEN - Vector2(MARGIN, MARGIN) * 2.0
	var most := minf(1.0, minf(room.x / maxf(panel.size.x, 1.0), room.y / maxf(panel.size.y, 1.0)))
	panel.pivot_offset = panel.size / 2.0
	panel.scale = Vector2(most, most)


# The controls -----------------------------------------------------------------------------------------------------

## The keys of `action`, or its controller's buttons: "E / Q"; "—" for none.
func shown(action: String, pad: bool) -> String:
	var names := _events(action, pad).map(_name_of)
	if names.size() > 1 and names[0] == names[1]:  # both sticks
		names.remove_at(0)
	return " / ".join(PackedStringArray(names)) if not names.is_empty() else "—"


## The text `key` with each {action} in it as the button that does it, on the device last used.
func say(key: String) -> String:
	var text := tr(key)
	for action: String in ACTIONS:
		var mark := "{%s}" % action
		if text.contains(mark):
			var events := _events(action, uses_pad)
			if events.is_empty():
				events = _events(action, not uses_pad)
			text = text.replace(mark, _name_of(events[0]) if not events.is_empty() else "—")
	_said[text] = key
	return text


## The device changed: what say wrote on the open screens is said again, for the other one.
func _say_again() -> void:
	if not is_inside_tree() or _said.is_empty():
		return
	var was := _said
	_said = {}
	for node: Control in get_tree().root.find_children("*", "Control", true, false):
		if was.has(node.tooltip_text):
			node.tooltip_text = say(was[node.tooltip_text])
		if (node is Label or node is Button) and was.has(node.text):
			node.text = say(was[node.text])
	for text: String in was:
		_said[text] = was[text]


## True for what assign may take: a key, a button or a trigger pulled.
static func is_input(event: InputEvent) -> bool:
	return event.is_pressed() and not event.is_echo() and (event is InputEventKey or event is InputEventJoypadButton) \
			or event is InputEventJoypadMotion and event.axis in TRIGGERS and event.axis_value > 0.5


## Gives `event` to `action` in place of what it has on that device. The two swap: another action of the same screen
## that used it gets the old one, and so on with those that then clash. "", or why not: "fixed", "trigger" (only for HELD), or "taken" when there is
## no old one to give and the other would be left with none.
func assign(action: String, event: InputEvent) -> String:
	var pad := not event is InputEventKey
	var fresh := _clean(event)
	if fresh is InputEventJoypadMotion and not action in HELD:
		return "trigger"
	if fresh == null or _is_fixed(action, fresh) or (pad and action.begins_with("hunt_") and _walks(action)):
		return "fixed"
	var plan := {}
	for a: String in ACTIONS:
		plan[a] = _events(a, pad)
	var had: Array = plan[action].filter(func(e: InputEvent) -> bool: return not _is_fixed(action, e))
	if had.size() == 1 and _same(had[0], fresh):
		return ""
	var old: InputEvent = null
	for e: InputEvent in had:
		if old == null and not _same(e, fresh):
			old = e
	plan[action] = plan[action].filter(func(e: InputEvent) -> bool: return _is_fixed(action, e))
	plan[action].push_front(fresh)
	var moved := [action]
	for mover: String in moved:  # it grows: each one moved may clash with others
		for other: String in ACTIONS:
			if other in moved or not _meet(mover, other):
				continue
			var gives: InputEvent = null
			for e: InputEvent in plan[mover]:
				if (_same(e, fresh) or (old != null and _same(e, old))) and _has(plan[other], e):
					gives = e
			if gives == null:
				continue
			var gets := old if _same(gives, fresh) else fresh
			plan[other] = plan[other].filter(func(e: InputEvent) -> bool:
				return not _same(e, gives) and (gets == null or not _same(e, gets)))
			if gets != null and not _is_fixed(other, gets):
				plan[other].push_front(gets)
			if plan[other].is_empty() and not _of_kind(_defaults[other], pad).is_empty():
				return "taken"
			moved.append(other)
	for a: String in ACTIONS:
		_replace(a, pad, plan[a])
	_touch()
	return ""


## The hunt's walking: the controller's stick and directional do it, always.
static func _walks(action: String) -> bool:
	return action in ["hunt_up", "hunt_down", "hunt_left", "hunt_right"]


func restore_controls() -> void:
	_loading = true
	stick = "left"
	stick_slack = 0
	_loading = false
	_put_defaults()
	_touch()


## The pairs of actions that share a key on one screen (none, but for a file edited by hand).
func conflicts() -> Array:
	var out := []
	var names := ACTIONS.keys()
	for i in names.size():
		for j in range(i + 1, names.size()):
			if not _meet(names[i], names[j]):
				continue
			for pad: bool in [false, true]:
				for e: InputEvent in _events(names[i], pad):
					if not (e is InputEventKey and e.keycode in FIXED_KEYS) and _has(_events(names[j], pad), e):
						out.append([names[i], names[j], _name_of(e)])
	return out


static func _meet(a: String, b: String) -> bool:
	return (ACTIONS[a] as Array).any(func(screen: String) -> bool: return screen in ACTIONS[b])


## An event of `action` nobody changes, or one that cannot go to it.
static func _is_fixed(action: String, event: InputEvent) -> bool:
	if event is InputEventKey and event.keycode in FIXED_KEYS:
		return true
	if event is InputEventJoypadMotion and event.axis in TRIGGERS:
		return not action in HELD
	var walks: bool = (event is InputEventKey and event.keycode in WALK_KEYS) \
			or (event is InputEventJoypadButton and event.button_index in WALK_BUTTONS) \
			or event is InputEventJoypadMotion
	return walks and ACTIONS[action] != ["farm"]


static func _of_kind(events: Array, pad: bool) -> Array[InputEvent]:
	var out: Array[InputEvent] = []
	for e: InputEvent in events:
		if e is InputEventKey if not pad else (e is InputEventJoypadButton or e is InputEventJoypadMotion):
			out.append(e)
	return out


static func _events(action: String, pad: bool) -> Array[InputEvent]:
	return _of_kind(InputMap.action_get_events(action), pad)


func _put_defaults() -> void:
	for action: String in ACTIONS:
		InputMap.action_erase_events(action)
		for e: InputEvent in _defaults[action]:
			InputMap.action_add_event(action, e)
	_put_stick()


## The chosen stick on what walks, before the directional.
func _put_stick() -> void:
	var axes: Array = {"left": [0], "right": [2], "both": [0, 2]}[stick]
	for prefix: String in ["hunt_", "ui_"]:
		for way: Array in [["left", "%d-"], ["right", "%d"], ["up", "%d-"], ["down", "%d"]]:
			var action: String = prefix + way[0]
			var events: Array = axes.map(func(axis: int) -> InputEvent:
				return _from_code("a" + way[1] % (axis + int(way[0] in ["up", "down"]))))
			events.append_array(_events(action, true).filter(func(e: InputEvent) -> bool: return not e is InputEventJoypadMotion))
			_replace(action, true, events)
			Input.action_release(action)  # what a stick at rest off its centre still said
	for way: String in ["left", "right", "up", "down"]:
		InputMap.action_set_deadzone("hunt_" + way, STICK_SLACKS[stick_slack])


static func _replace(action: String, pad: bool, events: Array) -> void:
	for e in _events(action, pad):
		InputMap.action_erase_event(action, e)
	for e: InputEvent in events:
		InputMap.action_add_event(action, e)


## `event` without what does not belong to a binding: the device, the modifiers, how far it is pulled.
static func _clean(event: InputEvent) -> InputEvent:
	if event is InputEventKey:
		return _from_code(event.keycode if event.keycode != KEY_NONE else event.physical_keycode)
	if event is InputEventJoypadButton:
		return _from_code("b%d" % event.button_index)
	return _from_code("a%d" % event.axis)


static func _same(a: InputEvent, b: InputEvent) -> bool:
	return _code(a) == _code(b)


static func _has(events: Array, event: InputEvent) -> bool:
	return events.any(func(e: InputEvent) -> bool: return _same(e, event))


## An event as the file keeps it: a key's code, "b9" for a button, "a5" for a trigger ("a0-" for a stick's way).
static func _code(event: InputEvent) -> Variant:
	if event is InputEventKey:
		return int(event.keycode)
	if event is InputEventJoypadButton:
		return "b%d" % event.button_index
	return "a%d%s" % [event.axis, "-" if event.axis_value < 0.0 else ""]


static func _codes(events: Array) -> Array:
	return events.map(_code)


## The event of a code; null for one that is not a key, a button or a stick's or trigger's way.
static func _from_code(code: Variant) -> InputEvent:
	if code is int and code > 0 and not OS.get_keycode_string(code).is_empty():
		var key := InputEventKey.new()
		key.keycode = code
		return key
	if not code is String or (code as String).length() < 2:
		return null
	var number := (code as String).substr(1).trim_suffix("-")
	if not number.is_valid_int():
		return null
	if (code as String).begins_with("b") and int(number) in BUTTON_NAMES:
		var button := InputEventJoypadButton.new()
		button.button_index = int(number) as JoyButton
		button.device = -1
		return button
	if (code as String).begins_with("a") and int(number) >= 0 and int(number) < JOY_AXIS_SDL_MAX:
		var axis := InputEventJoypadMotion.new()
		axis.axis = int(number) as JoyAxis
		axis.axis_value = -1.0 if (code as String).ends_with("-") else 1.0
		axis.device = -1
		return axis
	return null


## The events of a file's list that `action` may have, and its fixed ones whatever the list says.
func _read_events(action: String, codes: Array, pad: bool) -> Array[InputEvent]:
	var out: Array[InputEvent] = []
	for code: Variant in codes:
		var e := _from_code(code)
		if e != null and not _of_kind([e], pad).is_empty() and not _is_fixed(action, e) and not _has(out, e):
			out.append(e)
	if out.is_empty():
		return out
	for e in _of_kind(_defaults[action], pad):
		if _is_fixed(action, e):
			out.append(e)
	return out


func _name_of(event: InputEvent) -> String:
	if event is InputEventKey:
		if event.keycode == KEY_SPACE:
			return tr("KEY_NAME_SPACE")
		return KEY_NAMES.get(int(event.keycode), OS.get_keycode_string(event.keycode))
	if event is InputEventJoypadButton:
		return BUTTON_NAMES.get(int(event.button_index), "?")
	if event.axis in TRIGGERS:
		return "L2" if event.axis == JOY_AXIS_TRIGGER_LEFT else "R2"
	if stick == "both":
		return tr("KEY_NAME_STICKS")
	return tr("KEY_NAME_STICK_RIGHT" if event.axis in [JOY_AXIS_RIGHT_X, JOY_AXIS_RIGHT_Y] else "KEY_NAME_STICK")
