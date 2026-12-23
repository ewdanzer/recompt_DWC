class_name StatusMenu
extends Control
## The Digimon's sheet: name, stage, satiety, waste, HP and TP, the four stats, its condition, and the game's day and
## time. On the remake's own farm (core set) it also has Feed (N) and Clean, which act on FarmCore; a button that
## would be refused is disabled, and its hint says why.
## Controller, keyboard and mouse: focus starts on Close; up and down walk the rows (each shows a hint), left and right
## the buttons; ui_cancel (B/Circle, Esc, right click) or open_status again closes it.

signal closed

## Rows: key of the label, key of the hint, how the value is shown.
const ROWS := [
	["HP", "HINT_HP", "bar_hp"],
	["TP", "HINT_TP", "bar_tp"],
	["SATIETY", "HINT_SATIETY", "satiety"],
	["WASTE", "HINT_WASTE", "waste"],
	["ATTACK", "HINT_ATTACK", "attack"],
	["DEFENSE", "HINT_DEFENSE", "defense"],
	["WISDOM", "HINT_WISDOM", "wisdom"],
	["SPEED", "HINT_SPEED", "speed"],
	["STATE", "HINT_STATE", "state"],
]
const STATE_COLORS := {"STATE_HEALTHY": Color(0.55, 0.9, 0.6), "STATE_INJURED": Color(1, 0.75, 0.35),
		"STATE_SICK": Color(0.85, 0.7, 1), "STATE_NEAR_DEATH": Color(1, 0.45, 0.45)}

@onready var _panel: PanelContainer = %Panel
@onready var _name: Label = %Name
@onready var _stage: Label = %Stage
@onready var _clock: Label = %Clock
@onready var _rows: VBoxContainer = %Rows
@onready var _hint: Label = %Hint
@onready var _close: Button = %Close
@onready var _feed: Button = %Feed
@onready var _clean: Button = %Clean

## The remake's farm the buttons act on; null (the recompiled game, or no farm) hides them.
var core: FarmCore:
	set(value):
		core = value
		if is_node_ready():
			_feed.visible = core != null
			_clean.visible = core != null
var digimon_index := 0  ## which Digimon of the farm the sheet shows

var _values := {}  # row value kind -> Label
var _bars := {}  # "bar_hp"/"bar_tp" -> ProgressBar
var _row_nodes: Array[PanelContainer] = []
var _minute := 0
var _days := 0

const REFUSALS := {"no_food": "REFUSAL_NO_FOOD", "full": "REFUSAL_FULL", "nothing_to_clean": "REFUSAL_NOTHING_TO_CLEAN"}


func _ready() -> void:
	visible = false
	_close.text = tr("CLOSE")
	_close.pressed.connect(close)
	_close.focus_entered.connect(func() -> void: _hint.text = tr("HINT_CLOSE"))
	for row in ROWS:
		_add_row(row[0], row[1], row[2])
	# Wrap around: down from Close goes to the first row, up from the first row back to Close.
	_close.focus_neighbor_bottom = _close.get_path_to(_row_nodes[0])
	_close.focus_neighbor_top = _close.get_path_to(_row_nodes[-1])
	_row_nodes[0].focus_neighbor_top = _row_nodes[0].get_path_to(_close)
	_row_nodes[-1].focus_neighbor_bottom = _row_nodes[-1].get_path_to(_close)
	_feed.visible = core != null
	_clean.visible = core != null
	# Left and right walk Feed, Clean and Close round (a disabled button still takes focus: its hint says why).
	var footer: Array[Button] = [_feed, _clean, _close]
	for i in footer.size():
		footer[i].focus_neighbor_left = footer[i].get_path_to(footer[i - 1])
		footer[i].focus_neighbor_right = footer[i].get_path_to(footer[(i + 1) % footer.size()])
	for button in [_feed, _clean]:
		button.focus_neighbor_bottom = button.get_path_to(_row_nodes[0])
		button.focus_neighbor_top = button.get_path_to(_row_nodes[-1])
		button.focus_entered.connect(func() -> void: _hint.text = button.tooltip_text)
	_feed.pressed.connect(func() -> void: _command(_feed, core.feed(digimon_index)))
	_clean.pressed.connect(func() -> void: _command(_clean, core.clean(digimon_index)))


func show_digimon(d: Dictionary, minute_of_day: int, days: int) -> void:
	_fill(d, minute_of_day, days)
	visible = true
	_close.grab_focus()


## Keeps an open sheet in step with the game (focus stays where it is).
func refresh(d: Dictionary, minute_of_day: int, days: int) -> void:
	if visible:
		_fill(d, minute_of_day, days)


## The texts on the sheet, by field: what the player reads.
func shown() -> Dictionary:
	var out := {"name": _name.text, "stage": _stage.text, "clock": _clock.text}
	for kind in _values:
		out[kind.trim_prefix("bar_")] = _values[kind].text
	return out


func _fill(d: Dictionary, minute_of_day: int, days: int) -> void:
	_minute = minute_of_day
	_days = days
	var raw := String(d.get("name", ""))
	_name.text = raw.substr(0, 1).to_upper() + raw.substr(1).to_lower()
	if d.get("unknown", false):
		_name.text = str(d.get("species", ""))  # a species the table does not know: its ID
	_stage.text = tr("STAGE_%d" % int(d.get("stage", 0)))
	var minute := posmod(minute_of_day, 1440)
	_clock.text = tr("DAY_TIME") % [days + 1, minute / 60, minute % 60]
	for kind in ["bar_hp", "bar_tp"]:
		var stat := "hp" if kind == "bar_hp" else "tp"
		var value := int(d.get(stat, 0))
		var maximum := maxi(1, int(d.get("max_" + stat, 0)))
		_bars[kind].max_value = maximum
		_bars[kind].value = value
		_values[kind].text = "%d / %d" % [value, int(d.get("max_" + stat, 0))]
	for stat in ["satiety", "attack", "defense", "wisdom", "speed"]:
		_values[stat].text = str(int(d.get(stat, 0)))
	var state := condition(d)
	_values["state"].text = tr(state)
	_values["state"].add_theme_color_override("font_color", STATE_COLORS[state])
	_values["waste"].text = str(int(d["waste"])) if d.has("waste") else "—"
	if core != null:
		_fill_buttons(d)


## Feed (N) with the food in stock, Clean; each disabled when the farm would refuse it, with the reason as its hint.
func _fill_buttons(d: Dictionary) -> void:
	var food := int(core.snapshot().get("stock", {}).get("food", 0))
	_feed.text = tr("FEED") % food
	var feed_refusal := ""
	if food <= 0:
		feed_refusal = "REFUSAL_NO_FOOD"
	elif int(d.get("satiety", 0)) >= int(d.get("max_satiety", 0)):
		feed_refusal = "REFUSAL_FULL"
	_set_button(_feed, feed_refusal, "HINT_FEED")
	_clean.text = tr("CLEAN")
	_set_button(_clean, "REFUSAL_NOTHING_TO_CLEAN" if int(d.get("waste", 0)) <= 0 else "", "HINT_CLEAN")


func _set_button(button: Button, refusal: String, hint: String) -> void:
	button.disabled = not refusal.is_empty()
	button.tooltip_text = tr(refusal if not refusal.is_empty() else hint)
	if button.has_focus():
		_hint.text = button.tooltip_text


## After a command: refused, the button is disabled and the hint says why; done, the sheet shows the farm now.
func _command(button: Button, refusal: String) -> void:
	if refusal == "no_such_digimon":
		close()
	elif not refusal.is_empty():
		button.disabled = true
		button.tooltip_text = tr(REFUSALS.get(refusal, refusal))
		_hint.text = button.tooltip_text
	else:
		var list: Array = core.snapshot().get("digimon", [])
		if digimon_index < list.size():
			refresh(list[digimon_index], _minute, _days)


## Where the Feed and Clean buttons are, in the canvas's coordinates.
func button_rects() -> Dictionary:
	return {"feed": _feed.get_global_rect(), "clean": _clean.get_global_rect()}


## The worst of the Digimon's flags, as a translation key.
static func condition(d: Dictionary) -> String:
	if d.get("near_death", false):
		return "STATE_NEAR_DEATH"
	if d.get("sick", false):
		return "STATE_SICK"
	if d.get("injured", false):
		return "STATE_INJURED"
	return "STATE_HEALTHY"


func close() -> void:
	if not visible:
		return
	visible = false
	closed.emit()


## Where the sheet's panel is, in the canvas's coordinates.
func panel_rect() -> Rect2:
	return _panel.get_global_rect()


func _input(event: InputEvent) -> void:
	if visible and (event.is_action_pressed("ui_cancel") or event.is_action_pressed("open_status")):
		close()
		get_viewport().set_input_as_handled()


func _add_row(label_key: String, hint_key: String, kind: String) -> void:
	var row := PanelContainer.new()
	row.theme_type_variation = &"StatRow"
	row.focus_mode = Control.FOCUS_ALL
	row.mouse_filter = Control.MOUSE_FILTER_STOP
	var line := HBoxContainer.new()
	line.add_theme_constant_override("separation", 20)
	row.add_child(line)
	var label := Label.new()
	label.text = tr(label_key)
	label.custom_minimum_size.x = 230
	line.add_child(label)
	if kind.begins_with("bar_"):
		var bar := ProgressBar.new()
		bar.theme_type_variation = &"HpBar" if kind == "bar_hp" else &"TpBar"
		bar.show_percentage = false
		bar.custom_minimum_size = Vector2(0, 22)
		bar.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		line.add_child(bar)
		_bars[kind] = bar
	else:
		var spacer := Control.new()
		spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		line.add_child(spacer)
	var value := Label.new()
	value.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	value.custom_minimum_size.x = 260
	line.add_child(value)
	_values[kind] = value
	row.focus_entered.connect(func() -> void:
		row.theme_type_variation = &"StatRowFocused"
		_hint.text = tr(hint_key))
	row.focus_exited.connect(func() -> void: row.theme_type_variation = &"StatRow")
	row.mouse_entered.connect(row.grab_focus)
	_rows.add_child(row)
	_row_nodes.append(row)
