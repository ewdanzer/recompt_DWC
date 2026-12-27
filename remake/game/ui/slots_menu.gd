class_name SlotsMenu
extends Control
## The three saves over the title (docs/desenho-remake-conforto.md, "Espaços de save"): one to load, or the one a new
## game goes to. It only chooses; the title opens and asks.

signal chosen(slot: int)  ## 1 to 3
signal closed

const COUNT := 3

@onready var _hint: Label = %Hint
@onready var _back: Button = %Back
@onready var _lines: Array[Button] = [%Slot1, %Slot2, %Slot3]

var _summaries: Array = []  ## FarmCore.peek's of each slot
var _loading := true


func _ready() -> void:
	visible = false
	_back.text = tr("BACK")
	_back.pressed.connect(close)
	_back.focus_entered.connect(func() -> void: _hint.text = "")
	var ring: Array[Control] = []
	ring.assign(_lines)
	ring.append(_back)
	for i in ring.size():
		ring[i].focus_neighbor_top = ring[i].get_path_to(ring[i - 1])
		ring[i].focus_neighbor_bottom = ring[i].get_path_to(ring[(i + 1) % ring.size()])
	for i in COUNT:
		_lines[i].pressed.connect(choose.bind(i + 1))
		_lines[i].focus_entered.connect(func() -> void: _hint.text = tr(_hint_key(i)))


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
	visible = true
	_lines[focus - 1].grab_focus()


func close() -> void:
	if not visible:
		return
	visible = false
	closed.emit()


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
	return {"title": %Title.text, "hint": _hint.text, "lines": _lines.map(func(b: Button) -> String: return b.text)}


func _line(s: Dictionary) -> String:
	if String(s.get("outcome", "new_game")) == "new_game":
		return tr("SLOT_EMPTY")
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
