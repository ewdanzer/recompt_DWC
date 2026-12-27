class_name SlotsMenu
extends Control
## The three saves over the title (docs/desenho-remake-conforto.md, "Espaços de save"): one to load, or the one a new
## game goes to. When loading, each slot can also be copied, deleted or have its replaced save back, by the buttons
## beside it. It only chooses; the title does it and asks.

signal chosen(slot: int)  ## 1 to 3
signal copy_asked(slot: int)
signal delete_asked(slot: int)
signal recover_asked(slot: int)
signal closed

const COUNT := 3

@onready var _hint: Label = %Hint
@onready var _back: Button = %Back
@onready var _lines: Array[Button] = [%Slot1, %Slot2, %Slot3]

@onready var _care := [[%Copy1, %Delete1, %Recover1], [%Copy2, %Delete2, %Recover2], [%Copy3, %Delete3, %Recover3]]

var _at := 1  ## the slot last in focus
var _summaries: Array = []  ## FarmCore.peek's of each slot
var _loading := true


func _ready() -> void:
	visible = false
	_back.text = tr("BACK")
	_back.pressed.connect(close)
	_back.focus_entered.connect(func() -> void: _hint.text = "")
	var does := [[copy_asked, "SLOT_COPY", "HINT_SLOT_COPY"], [delete_asked, "SLOT_DELETE", "HINT_SLOT_DELETE"],
			[recover_asked, "SLOT_RECOVER", "HINT_SLOT_RECOVER"]]
	for i in COUNT:
		for k in does.size():
			var button: Button = _care[i][k]
			button.text = tr(does[k][1])
			button.pressed.connect(func() -> void: (does[k][0] as Signal).emit(i + 1))
			button.focus_entered.connect(func() -> void:
				_at = i + 1
				_hint.text = tr(does[k][2]))
	for i in COUNT:
		_lines[i].pressed.connect(choose.bind(i + 1))
		_lines[i].focus_entered.connect(_on_slot_focus.bind(i))


## True for a save that can be opened (FarmCore.peek's answer).
static func holds(summary: Dictionary) -> bool:
	return String(summary.get("outcome", "new_game")) not in ["new_game", "both_broken"]


## `loading`: to open one, else to start a new game. `focus`: the slot in focus, 1 to 3.
func open(summaries: Array, loading: bool, focus: int) -> void:
	_summaries = summaries
	_loading = loading
	%Title.text = tr("SLOTS_LOAD" if loading else "SLOTS_NEW")
	for i in COUNT:
		_lines[i].text = "%d.  %s" % [i + 1, _line(summaries[i])]
	var rows := []  # the shown buttons of each slot, its line first
	for i in COUNT:
		var summary: Dictionary = summaries[i]
		_care[i][0].visible = loading and holds(summary) and free_slot(summaries) > 0
		_care[i][1].visible = loading and holds(summary)
		_care[i][2].visible = loading and bool(summary.get("replaced", false))
		rows.append(([_lines[i]] + _care[i]).filter(func(b: Button) -> bool: return b.visible))
	rows.append([_back])
	for i in rows.size():
		for k in rows[i].size():
			var button: Button = rows[i][k]
			button.focus_neighbor_left = button.get_path_to(rows[i][k - 1])
			button.focus_neighbor_right = button.get_path_to(rows[i][(k + 1) % rows[i].size()])
			button.focus_neighbor_top = button.get_path_to(rows[i - 1][0])
			button.focus_neighbor_bottom = button.get_path_to(rows[(i + 1) % rows.size()][0])
	visible = true
	_lines[focus - 1].grab_focus()
	_on_slot_focus(focus - 1)  # it may have had the focus already


func _on_slot_focus(i: int) -> void:
	_at = i + 1
	_hint.text = tr(_hint_key(i))


## The first slot with nothing in it, not even a broken save; 0 for none.
static func free_slot(summaries: Array) -> int:
	for i in summaries.size():
		if String(summaries[i].get("outcome", "new_game")) == "new_game":
			return i + 1
	return 0


func close() -> void:
	if not visible:
		return
	visible = false
	closed.emit()


## A line about what was just done.
func say(text: String) -> void:
	_hint.text = text


func is_loading() -> bool:
	return _loading


## An empty or broken one cannot be loaded.
func choose(slot: int) -> void:
	if _loading and not holds(_summaries[slot - 1]):
		_hint.text = tr(_hint_key(slot - 1))
		Sound.ui("refuse")
		return
	chosen.emit(slot)


func shown() -> Dictionary:
	return {"title": %Title.text, "hint": _hint.text, "lines": _lines.map(func(b: Button) -> String: return b.text),
		"care": _care[_at - 1].filter(func(b: Button) -> bool: return b.is_visible_in_tree()).map(func(b: Button) -> String: return b.text)}


func _line(s: Dictionary) -> String:
	if String(s.get("outcome", "new_game")) == "new_game":
		return tr("SLOT_EMPTY_KEPT" if s.get("replaced", false) else "SLOT_EMPTY")
	if not holds(s):
		return tr("SLOT_BROKEN")
	var minute := int(s.get("minute_of_day", 0))
	return tr("SLOT_LINE") % [int(s.get("day", 1)), minute / 60, minute % 60, (s.get("species", []) as PackedStringArray).size(),
			int(s.get("money", 0))]


func _hint_key(i: int) -> String:
	var s: Dictionary = _summaries[i] if i < _summaries.size() else {}
	if _loading:
		return "HINT_SLOT_LOAD" if holds(s) else "HINT_SLOT_NOTHING"
	return "HINT_SLOT_TAKEN" if holds(s) else "HINT_SLOT_FREE"


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		close()
		get_viewport().set_input_as_handled()
