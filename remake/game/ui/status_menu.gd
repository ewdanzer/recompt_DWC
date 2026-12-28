class_name StatusMenu
extends Control
## The Digimon's sheet: name, stage, satiety, waste, HP and TP, the four stats, its condition, and the game's day and
## time. On the remake's own farm (core set) it also shows what growth brings (each stat's range, when it evolves,
## the affinities and AP, generation, stress, fatigue, bond, battles), and has Train, Guide, Care, Feed (N), Clean and Rest (Wake while
## it rests), which act on FarmCore; a button that would be refused is disabled, and its hint says why. Train,
## Guide and Care open their panels over the sheet. An egg shows only when it hatches.
## Controller, keyboard and mouse: focus starts on Close; up and down walk the rows (each shows a hint), left and right
## the buttons; ui_cancel (B/Circle, Esc, right click) or open_status again closes it (an open panel first).

signal closed
signal let_go(index: int, name: String)  ## FarewellPanel.left: its place in the farm before that; the sheet closed
signal digimon_joined(index: int, into: int)  ## GuidePanel.fused: its place in the farm before that, and the other's now

## Rows of the left column: key of the label, key of the hint, how the value is shown.
const ROWS := [
	["HP", "HINT_HP", "bar_hp"],
	["TP", "HINT_TP", "bar_tp"],
	["SATIETY", "HINT_SATIETY", "satiety"],
	["WASTE", "HINT_WASTE", "waste"],
	["HOME", "HINT_HOME", "home"],
	["ATTACK", "HINT_ATTACK", "attack"],
	["DEFENSE", "HINT_DEFENSE", "defense"],
	["WISDOM", "HINT_WISDOM", "wisdom"],
	["SPEED", "HINT_SPEED", "speed"],
	["STATE", "HINT_STATE", "state"],
	["PERSONALITY", "HINT_PERSONALITY", "personality"],
	["EVOLVES", "HINT_EVOLVES", "deadline"],
	["HATCHES", "HINT_HATCHES", "hatch"],
	["LEGACY", "HINT_LEGACY", "legacy"],
]
## Rows of the right column, shown when the snapshot has growth (the remake's farm).
const SIDE_ROWS := [
	["GENERATION", "HINT_GENERATION", "generation"],
	["STRESS", "HINT_STRESS", "stress"],
	["FATIGUE", "HINT_FATIGUE", "fatigue"],
	["BOND", "HINT_BOND", "bond"],
	["BATTLES", "HINT_BATTLES", "battles"],
]
const GROWTH_KINDS := ["home", "personality", "deadline", "affinity", "ap", "generation", "stress", "fatigue", "bond", "battles"]
## The deadline row's label and hint by what the deadline brings (FarmCore's "deadline_outcome").
const DEADLINE_ROW := {"evolve": ["EVOLVES", "HINT_EVOLVES"], "lose": ["DEADLINE_LOSE", "HINT_DEADLINE_LOSE"],
		"extend": ["DEADLINE_EXTEND", "HINT_DEADLINE_EXTEND"], "blocked": ["DEADLINE_BLOCKED", "HINT_DEADLINE_BLOCKED"]}
const AFFINITY_SCALE := 20  ## the affinity bars are full at this value, or at the largest one when it is higher

@onready var _panel: PanelContainer = %Panel
@onready var _name: Label = %Name
@onready var _stage: Label = %Stage
@onready var _count: Label = %Count
@onready var _clock: Label = %Clock
@onready var _rows: VBoxContainer = %Rows
@onready var _side: VBoxContainer = %Side
@onready var _hint: Label = %Hint
@onready var _close: Button = %Close
@onready var _train: Button = %Train
@onready var _guide: Button = %Guide
@onready var _care: Button = %Care
@onready var _feed: Button = %Feed
@onready var _clean: Button = %Clean
@onready var _rest: Button = %Rest
@onready var _let_go: Button = %LetGo
@onready var _farewell: FarewellPanel = %FarewellPanel
@onready var _training: TrainingPanel = %TrainingPanel
@onready var _guide_panel: GuidePanel = %GuidePanel
@onready var _care_panel: CarePanel = %CarePanel

## The remake's farm the buttons act on; null (the recompiled game, or no farm) hides them.
var core: FarmCore
var digimon_index := 0  ## which Digimon of the farm the sheet shows
var digimon_count := 1  ## how many the farm has: "N of M" on the sheet, and L/R go round them, when more than one

var _values := {}  # value kind ("satiety", "affinity_holy") -> Label
var _bars := {}  # "bar_hp"/"bar_tp"/"affinity_<id>" -> ProgressBar
var _row_of := {}  # row kind ("satiety", "affinity") -> its PanelContainer
var _labels := {}  # row kind -> its label
var _row_nodes: Array[PanelContainer] = []  # every row, in focus order
var _minute := 0
var _days := 0
var _opener: Button  ## the button whose panel is open; focus goes back to it

const REFUSALS := {"no_food": "REFUSAL_NO_FOOD", "full": "REFUSAL_FULL", "nothing_to_clean": "REFUSAL_NOTHING_TO_CLEAN",
		"rotten": "REFUSAL_ROTTEN"}
const FAREWELL_REFUSALS := {"last_digimon": "MAIL_LAST_DIGIMON", "busy": "FAREWELL_BUSY", "no_such_digimon": "FAREWELL_BUSY"}
## FarmCore.rest_refusal's answers (core Farm::can_rest).
const REST_REFUSALS := {"full": "REFUSAL_REST_FULL", "no_infirmary": "REFUSAL_NO_INFIRMARY", "is_egg": "REFUSAL_IS_EGG",
		"no_data": "REFUSAL_NO_DATA", "resting": "REFUSAL_RESTING"}


func _ready() -> void:
	visible = false
	_close.text = tr("CLOSE")
	_close.pressed.connect(close)
	_close.focus_entered.connect(func() -> void: _hint.text = tr("HINT_CLOSE"))
	for row in ROWS:
		_add_row(_rows, row[0], row[1], row[2])
	_add_block("AFFINITIES", "HINT_AFFINITIES", "affinity", GrowthText.AFFINITIES, true)
	_add_block("AP_TITLE", "HINT_AP", "ap", GrowthText.AP, false)
	for row in SIDE_ROWS:
		_add_row(_side, row[0], row[1], row[2])
	for button in [_let_go, _train, _guide, _care, _feed, _clean, _rest]:
		button.visible = false
		button.focus_entered.connect(func() -> void: _hint.text = button.tooltip_text)
	_train.pressed.connect(open_training)
	_guide.pressed.connect(open_guide)
	_care.pressed.connect(open_care)
	_feed.pressed.connect(func() -> void: _command(_feed, core.feed(digimon_index)))
	_clean.pressed.connect(func() -> void: _command(_clean, core.clean(digimon_index)))
	_rest.pressed.connect(_rest_or_wake)
	_let_go.pressed.connect(open_farewell)
	_farewell.closed.connect(_panel_closed)
	_farewell.left.connect(func(index: int, digimon_name: String) -> void:
		close()
		let_go.emit(index, digimon_name))
	_training.closed.connect(_panel_closed)
	_guide_panel.closed.connect(_panel_closed)
	_guide_panel.fused.connect(func(index: int, gone: int) -> void:
		digimon_index = index
		digimon_joined.emit(gone, index)
		_panel_closed())
	_care_panel.closed.connect(_panel_closed)
	MenuFocus.cover(_panel, [_training, _guide_panel, _care_panel, _farewell])
	_link_focus()


func show_digimon(d: Dictionary, minute_of_day: int, days: int) -> void:
	_fill(d, minute_of_day, days)
	visible = true
	_close.grab_focus()


## Shows farm.digimon[index] (round the farm's list) from the core's snapshot, at the time it shows: L and R on the
## sheet.
func show_index(index: int) -> void:
	if core == null:
		return
	var list: Array = core.snapshot().get("digimon", [])
	if list.is_empty():
		return
	digimon_index = posmod(index, list.size())
	digimon_count = list.size()
	_fill(list[digimon_index], _minute, _days)


## Keeps an open sheet in step with the game (focus stays where it is).
func refresh(d: Dictionary, minute_of_day: int, days: int) -> void:
	if visible:
		_fill(d, minute_of_day, days)
		if _care_panel.visible:
			_care_panel.refresh()


## The texts on the sheet the player can see, by field: what the player reads.
func shown() -> Dictionary:
	var out := {"name": _name.text, "stage": _stage.text, "clock": _clock.text}
	if _count.visible:
		out["count"] = _count.text
	for kind in _values:
		if _row_visible(kind):
			out[kind.trim_prefix("bar_")] = _values[kind].text
	return out


## Whether the row of a value kind is shown ("affinity_holy" lives in the "affinity" row).
func _row_visible(kind: String) -> bool:
	var row: Control = _row_of.get(kind, _row_of.get(kind.get_slice("_", 0)))
	return row != null and row.visible and row.get_parent().visible


func _fill(d: Dictionary, minute_of_day: int, days: int) -> void:
	_minute = minute_of_day
	_days = days
	var raw := String(d.get("name", ""))
	_name.text = GrowthText.display_name(raw)
	if d.get("unknown", false):
		_name.text = str(d.get("species", ""))  # a species the table does not know: its ID
	_stage.text = tr("STAGE_%d" % int(d.get("stage", 0)))
	_count.visible = digimon_count > 1
	_count.text = tr("SHEET_COUNT") % [digimon_index + 1, digimon_count]
	var minute := posmod(minute_of_day, 1440)
	_clock.text = tr("DAY_TIME") % [days + 1, minute / 60, minute % 60]
	var egg: bool = d.get("is_egg", false)
	var growth := d.has("affinity")
	var focused := get_viewport().gui_get_focus_owner()
	for kind in _row_of:
		if kind == "legacy":
			continue  # hidden and shown again, it would lose the focus: _fill_legacy decides
		_row_of[kind].visible = (kind == "hatch") if egg else (kind != "hatch" and (growth or not kind in GROWTH_KINDS))
	_fill_legacy(d, egg)
	_side.visible = growth and not egg
	if egg:
		var hatch: Variant = d.get("hatch_at")
		_values["hatch"].text = tr("HATCH_AT") % int(hatch["day"]) if hatch is Dictionary else "—"
	else:
		_fill_values(d)
	for button in [_let_go, _train, _guide, _care, _feed, _clean, _rest]:
		button.visible = core != null and not egg
	if core != null and not egg:
		_fill_buttons(d)
	_link_focus()
	if focused is PanelContainer and focused in _row_nodes and not focused.is_visible_in_tree() and visible and not _panel_open():
		_close.grab_focus()  # the row that had it is gone


func _fill_values(d: Dictionary) -> void:
	var ranges: Dictionary = d.get("ranges", {})
	for kind in ["bar_hp", "bar_tp"]:
		var stat := "hp" if kind == "bar_hp" else "tp"
		var value := int(d.get(stat, 0))
		var maximum := int(d.get("max_" + stat, 0))
		_bars[kind].max_value = maxi(1, maximum)
		_bars[kind].value = value
		var range: Variant = ranges.get(stat)  # the range of the maximum
		_values[kind].text = "%d / %d" % [value, maximum]
		if range is Array and range.size() == 2:
			_values[kind].text = tr("BAR_RANGE") % [value, maximum, int(range[0]), int(range[1])]
	_values["satiety"].text = str(int(d.get("satiety", 0)))
	for stat in ["attack", "defense", "wisdom", "speed"]:
		_values[stat].text = _ranged(int(d.get(stat, 0)), ranges.get(stat))
	var state := condition(d)
	_values["state"].text = _state_text(d, state)
	_values["state"].add_theme_color_override("font_color", Settings.color(state.to_lower()))
	_values["waste"].text = str(int(d["waste"])) if d.has("waste") else "—"
	if int(d.get("dirt", 0)) > int(d.get("waste", 0)):
		_values["waste"].text = tr("WASTE_ROTTEN") % int(d["waste"])
	if not d.has("affinity"):
		return
	_fill_home(d)
	_fill_personality(d)
	var deadline: Variant = d.get("deadline")
	var row: Array = DEADLINE_ROW.get(String(d.get("deadline_outcome", "evolve")), DEADLINE_ROW["evolve"])
	_labels["deadline"].text = tr(row[0])
	_row_of["deadline"].set_meta(&"hint", row[1])
	_values["deadline"].text = "—"
	if deadline is Dictionary:
		var at := int(deadline["minute_of_day"])
		_values["deadline"].text = tr("DEADLINE_AT") % [int(deadline["day"]), at / 60, at % 60]
	var affinity: Dictionary = d["affinity"]
	var top := AFFINITY_SCALE
	for id in GrowthText.AFFINITIES:
		top = maxi(top, int(affinity.get(id, 0)))
	for id in GrowthText.AFFINITIES:
		var value := int(affinity.get(id, 0))
		_values["affinity_" + id].text = str(value)
		_bars["affinity_" + id].max_value = top
		_bars["affinity_" + id].value = maxi(0, value)
	for id in GrowthText.AP:
		_values["ap_" + id].text = _ranged(int(d.get(id, 0)), ranges.get(id))
	_values["generation"].text = str(int(d.get("generation", 0)))
	for kind in ["stress", "fatigue", "bond"]:
		_values[kind].text = str(int(d.get(kind, 0)))
	_values["battles"].text = tr("BATTLES_VALUE") % [int(d.get("wins", 0)), int(d.get("battles", 0))]


## How fierce and how gentle it is (docs/desenho-remake-personalidade.md); the hint says where that pulls it.
func _fill_personality(d: Dictionary) -> void:
	_values["personality"].text = tr("PERSONALITY_VALUE") % [int(d.get("fierce", 0)), int(d.get("gentle", 0))]
	var leaning := String(d.get("leaning", ""))
	var hint := tr("HINT_PERSONALITY")
	if not leaning.is_empty():
		hint += " " + tr("PERSONALITY_PULLS") % GrowthText.category(leaning)
	_set_row_hint("personality", hint)


## A row's hint that depends on the Digimon; the one on screen follows it.
func _set_row_hint(kind: String, hint: String) -> void:
	_row_of[kind].set_meta(&"hint", hint)
	if _row_of[kind].has_focus():
		_hint.text = hint


## What the last one left (docs/desenho-remake-heranca.md): the egg's stats, on average, and the move, which stays for life.
func _fill_legacy(d: Dictionary, egg: bool) -> void:
	var legacy: Dictionary = d.get("legacy", {}) if egg else {}
	var move := String(d.get("legacy_move", ""))
	_row_of["legacy"].visible = not legacy.is_empty() or not move.is_empty()
	var parts := PackedStringArray()
	var hint := tr("HINT_LEGACY_MOVE")
	if not legacy.is_empty():
		var sum := 0
		var each := PackedStringArray()
		for id: String in legacy:
			sum += int(legacy[id])
			each.append("%s %d %%" % [GrowthText.category(id), int(legacy[id])])
		parts.append(tr("LEGACY_STATS") % maxi(1, roundi(sum / 11.0)))
		hint = tr("HINT_LEGACY") % ", ".join(each)
	if not move.is_empty():
		parts.append(move)
	_values["legacy"].text = " · ".join(parts)
	_set_row_hint("legacy", hint)


## Where it lives, how many are there and the worst that troubles it; the hint explains each trouble. While it rests the
## count is the infirmary's, so it is left out.
func _fill_home(d: Dictionary) -> void:
	var at: Dictionary = d.get("cage", {})
	var text := String(d.get("home_name", ""))
	if int(at.get("capacity", 0)) > 0 and not d.get("resting", false):
		text += " %d/%d" % [int(at["living"]), int(at["capacity"])]
	var troubles := GrowthText.cage_troubles(at)
	var hint := tr("HINT_HOME")
	if not troubles.is_empty():
		text += " · " + tr(troubles[0])
		hint = " ".join(Array(troubles).map(func(key: String) -> String: return tr(key + "_WHY")))
	elif at.get("liked", false):
		text += " · " + tr("CAGE_LIKED")
	_values["home"].text = text
	_values["home"].modulate = Settings.color("state_injured") if not troubles.is_empty() else Color.WHITE
	_row_of["home"].set_meta(&"hint", hint)


## The condition and, on the remake's farm, when it gets worse if nothing is done.
func _state_text(d: Dictionary, state: String) -> String:
	var at: Variant = d.get("worse_at")
	if not at is Dictionary:
		return tr(state)
	if d.get("near_death", false) and d.get("weak_only", false):
		return tr("STATE_WEAK")
	if state == "STATE_HEALTHY":
		state = "STATE_HUNGRY"  # nothing but the hunger is running
	var minute := int(at["minute_of_day"])
	return tr("STATE_EGG_AT" if d.get("near_death", false) else "STATE_WORSE_AT") % [tr(state), int(at["day"]),
			minute / 60, minute % 60]


## "value (min–max)" with the species' range (the AP and stats stop at its top), else the value alone.
func _ranged(value: int, range: Variant) -> String:
	if range is Array and range.size() == 2:
		return tr("STAT_RANGE") % [value, int(range[0]), int(range[1])]
	return str(value)


## Train and Guide, Feed (N) with the food in stock, Clean; each disabled when the farm would refuse it, with the
## reason as its hint. The training refusals follow Farm::train's order (remake/core/training.cpp).
func _fill_buttons(d: Dictionary) -> void:
	var no_data: bool = core.preview(digimon_index, "").get("refusal", "") == "no_data"
	var train_refusal := ""
	if no_data:
		train_refusal = "REFUSAL_NO_DATA"
	elif not core.facilities().any(func(f: Dictionary) -> bool: return f["trains"]):
		train_refusal = "REFUSAL_NO_TRAINING"
	elif d.get("injured", false) or d.get("sick", false) or d.get("near_death", false):
		train_refusal = "REFUSAL_UNWELL"
	elif d.get("resting", false):
		train_refusal = "ENTRY_RESTING"
	elif int(d.get("hp", 0)) <= int(d.get("max_hp", 0)) / 10:
		train_refusal = "REFUSAL_TOO_WEAK"
	_train.text = tr("TRAIN")
	_set_button(_train, train_refusal, "HINT_TRAIN")
	_guide.text = tr("GUIDE")
	_set_button(_guide, "REFUSAL_NO_DATA" if no_data else "", "HINT_GUIDE")
	_care.text = tr("CARE")
	_set_button(_care, "", "HINT_CARE")
	var food := int(core.snapshot().get("stock", {}).get("food", 0))
	_feed.text = tr("FEED") % food
	var feed_refusal := ""
	if food <= 0:
		feed_refusal = "REFUSAL_NO_FOOD"
	elif int(d.get("satiety", 0)) >= int(d.get("max_satiety", 0)):
		feed_refusal = "REFUSAL_FULL"
	elif d.get("rotten", false):
		feed_refusal = "REFUSAL_ROTTEN"
	_set_button(_feed, feed_refusal, "HINT_FEED")
	_clean.text = tr("CLEAN")
	_set_button(_clean, "REFUSAL_NOTHING_TO_CLEAN" if int(d.get("dirt", 0)) <= 0 else "", "HINT_CLEAN")
	# Rest puts it in the farm's infirmary; while it rests the button wakes it (docs/desenho-remake-batalha.md)
	if d.get("resting", false):
		_rest.text = tr("WAKE")
		_set_button(_rest, "", "HINT_WAKE")
	else:
		_rest.text = tr("REST")
		var why := String(core.rest_refusal(digimon_index))
		if why == "full" and (d.get("injured", false) or d.get("sick", false)):
			why = "REFUSAL_REST_UNWELL"
		_set_button(_rest, REST_REFUSALS.get(why, why) if not why.is_empty() else "", "HINT_REST")
	_let_go.text = tr("FAREWELL")
	_set_button(_let_go, FAREWELL_REFUSALS.get(core.let_go_refusal(digimon_index), ""), "HINT_FAREWELL")


## Rest or Wake, whichever the button says now.
func _rest_or_wake() -> void:
	var list: Array = core.snapshot().get("digimon", [])
	var resting: bool = digimon_index < list.size() and list[digimon_index].get("resting", false)
	var refusal := String(core.wake(digimon_index) if resting else core.rest(digimon_index))
	if refusal == "no_such_digimon":
		close()
	else:
		_refresh_from_core()  # done or refused, the button follows the farm (a refusal is its hint)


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
		Sound.ui("refuse")
		button.disabled = true
		button.tooltip_text = tr(REFUSALS.get(refusal, refusal))
		_hint.text = button.tooltip_text
	else:
		_refresh_from_core()


func _refresh_from_core() -> void:
	var list: Array = core.snapshot().get("digimon", [])
	if digimon_index < list.size():
		refresh(list[digimon_index], _minute, _days)


## Opens the training panel over the sheet (the Train button; refused training is told there).
func open_training() -> void:
	if core != null and visible:
		_opener = _train
		_training.open(core, digimon_index)


## Opens the evolution guide over the sheet (the Guide button).
func open_guide() -> void:
	if core != null and visible:
		_opener = _guide
		_guide_panel.open(core, digimon_index)


## Opens the care panel over the sheet (the Care button).
func open_care() -> void:
	if core != null and visible:
		_opener = _care
		_care_panel.open(core, digimon_index)


## Asks before letting the Digimon go (the Farewell button).
func open_farewell() -> void:
	if core != null and visible:
		_opener = _let_go
		_farewell.open(core, digimon_index, _name.text)


## A panel closed: the sheet shows what it changed and focus goes back to the button that opened it.
func _panel_closed() -> void:
	if not visible:
		return
	_refresh_from_core()
	if _opener and _opener.visible:
		_opener.grab_focus()
	else:
		_close.grab_focus()


func _panel_open() -> bool:
	return _training.visible or _guide_panel.visible or _care_panel.visible or _farewell.visible


## Where the Train, Guide, Care, Feed, Clean and Rest buttons are, in the canvas's coordinates.
func button_rects() -> Dictionary:
	return {"train": _train.get_global_rect(), "guide": _guide.get_global_rect(),
		"care": _care.get_global_rect(), "feed": _feed.get_global_rect(),
		"clean": _clean.get_global_rect(), "rest": _rest.get_global_rect()}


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
	_training.visible = false
	_guide_panel.visible = false
	_care_panel.visible = false
	_farewell.visible = false
	visible = false
	closed.emit()


## Where the sheet's panel is, in the canvas's coordinates.
func panel_rect() -> Rect2:
	return _panel.get_global_rect()


func _input(event: InputEvent) -> void:
	if not visible or _panel_open():
		return
	if event.is_action_pressed("ui_cancel") or event.is_action_pressed("open_status"):
		close()
		get_viewport().set_input_as_handled()
	elif digimon_count > 1 and (event.is_action_pressed("sheet_next") or event.is_action_pressed("sheet_prev")):
		show_index(digimon_index + (1 if event.is_action_pressed("sheet_next") else -1))
		get_viewport().set_input_as_handled()


## Up and down walk the visible rows (the left column, then the right) and Close round; left and right walk the
## visible buttons round. A disabled button still takes focus: its hint says why.
func _link_focus() -> void:
	var ring: Array[Control] = []
	for row in _row_nodes:
		if row.visible and row.get_parent().visible:
			ring.append(row)
	var last_row: Control = ring[-1] if not ring.is_empty() else _close
	ring.append(_close)
	for i in ring.size():
		ring[i].focus_neighbor_top = ring[i].get_path_to(ring[i - 1])
		ring[i].focus_neighbor_bottom = ring[i].get_path_to(ring[(i + 1) % ring.size()])
	var footer: Array[Button] = []
	for button in [_let_go, _train, _guide, _care, _feed, _clean, _rest, _close]:
		if button.visible:
			footer.append(button)
	for i in footer.size():
		var button := footer[i]
		button.focus_neighbor_left = button.get_path_to(footer[i - 1])
		button.focus_neighbor_right = button.get_path_to(footer[(i + 1) % footer.size()])
		button.focus_neighbor_top = button.get_path_to(last_row)
		button.focus_neighbor_bottom = button.get_path_to(ring[0])


func _new_row(hint_key: String) -> PanelContainer:
	var row := PanelContainer.new()
	row.theme_type_variation = &"StatRow"
	row.focus_mode = Control.FOCUS_ALL
	row.mouse_filter = Control.MOUSE_FILTER_STOP
	row.set_meta(&"hint", hint_key)  # the deadline row changes it
	row.focus_entered.connect(func() -> void:
		row.theme_type_variation = &"StatRowFocused"
		_hint.text = tr(String(row.get_meta(&"hint"))))
	row.focus_exited.connect(func() -> void: row.theme_type_variation = &"StatRow")
	row.mouse_entered.connect(row.grab_focus)
	_row_nodes.append(row)
	return row


func _add_row(parent: VBoxContainer, label_key: String, hint_key: String, kind: String) -> void:
	var row := _new_row(hint_key)
	var line := HBoxContainer.new()
	line.add_theme_constant_override("separation", 20)
	row.add_child(line)
	var label := Label.new()
	label.text = tr(label_key)
	label.custom_minimum_size.x = 230 if parent == _rows else 200
	line.add_child(label)
	_labels[kind] = label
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
	value.custom_minimum_size.x = 260 if parent == _rows else 200
	line.add_child(value)
	_values[kind] = value
	_row_of[kind] = row
	parent.add_child(row)


## A row of the right column with a title and a grid: each category's name, a bar when `bars`, and its value.
func _add_block(label_key: String, hint_key: String, kind: String, ids: Array, bars: bool) -> void:
	var row := _new_row(hint_key)
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 4)
	row.add_child(column)
	var title := Label.new()
	title.text = tr(label_key)
	column.add_child(title)
	var grid := GridContainer.new()
	grid.columns = 6 if bars else 4
	grid.add_theme_constant_override("h_separation", 12)
	grid.add_theme_constant_override("v_separation", 2)
	column.add_child(grid)
	for id in ids:
		var name := Label.new()
		name.text = GrowthText.category(id)
		name.theme_type_variation = &"Muted"
		name.custom_minimum_size.x = 150
		grid.add_child(name)
		if bars:
			var bar := ProgressBar.new()
			bar.theme_type_variation = &"TpBar"
			bar.show_percentage = false
			bar.custom_minimum_size = Vector2(70, 14)
			bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
			grid.add_child(bar)
			_bars[kind + "_" + id] = bar
		var value := Label.new()
		value.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
		value.custom_minimum_size.x = 60
		grid.add_child(value)
		_values[kind + "_" + id] = value
	_row_of[kind] = row
	_side.add_child(row)
