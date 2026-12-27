class_name TrainingPanel
extends Control
## Training from the sheet (docs/desenho-remake-ciclo-treino.md, "Treino"): the farm's facilities that train, the
## preview of the one in focus (each outcome's chance and what it can change, the failure, the costs), and Train,
## which runs one session and tells what it did. Train is disabled when the farm would refuse, with the reason.
## Controller, keyboard and mouse: up and down walk the facilities, then Train and Back; ui_cancel closes.

signal closed

const REFUSALS := {"no_data": "REFUSAL_NO_DATA", "too_weak": "REFUSAL_TOO_WEAK", "unwell": "REFUSAL_UNWELL",
		"is_egg": "REFUSAL_IS_EGG", "no_training": "REFUSAL_NO_TRAINING", "resting": "ENTRY_RESTING",
		"no_such_facility": "REFUSAL_NO_SUCH_FACILITY"}

@onready var _title: Label = %Title
@onready var _list: VBoxContainer = %List
@onready var _preview: Label = %Preview
@onready var _result: Label = %Result
@onready var _hint: Label = %Hint
@onready var _accept: Button = %Accept
@onready var _back: Button = %Back

var _core: FarmCore
var _digimon := 0
var _facility := ""  ## the facility in focus (the one Train uses)
var _lines: PackedStringArray = []


func _ready() -> void:
	visible = false
	_accept.pressed.connect(_train)
	_back.pressed.connect(close)
	_back.focus_entered.connect(func() -> void: _hint.text = tr("HINT_BACK"))
	_accept.focus_entered.connect(func() -> void: _hint.text = _accept.tooltip_text)
	_accept.focus_neighbor_right = _accept.get_path_to(_back)
	_back.focus_neighbor_left = _back.get_path_to(_accept)


func open(core: FarmCore, digimon_index: int) -> void:
	_core = core
	_digimon = digimon_index
	_result.text = ""
	_result.visible = false
	_accept.text = tr("TRAIN_ACCEPT")
	_back.text = tr("BACK")
	var list: Array = core.snapshot().get("digimon", [])
	var d: Dictionary = list[digimon_index] if digimon_index < list.size() else {}
	_title.text = tr("TRAINING_TITLE") % GrowthText.display_name(String(d.get("name", d.get("species", ""))))
	for child in _list.get_children():
		_list.remove_child(child)
		child.queue_free()
	var buttons: Array[Button] = []
	for f in core.facilities():
		if not f.get("trains", false):
			continue
		var button := Button.new()
		var name := String(f["name"])
		button.text = name if int(f["level"]) == 0 else tr("FACILITY_LEVEL") % [name, int(f["level"])]
		button.alignment = HORIZONTAL_ALIGNMENT_LEFT
		var id := String(f["id"])
		button.set_meta("id", id)
		button.focus_entered.connect(func() -> void: _show_facility(id))
		button.mouse_entered.connect(button.grab_focus)
		button.pressed.connect(func() -> void: _accept.grab_focus())
		_list.add_child(button)
		buttons.append(button)
	# Up and down walk the facilities and the footer round.
	var ring: Array[Control] = []
	ring.append_array(buttons)
	ring.append(_accept)
	for i in ring.size():
		ring[i].focus_neighbor_top = ring[i].get_path_to(ring[i - 1])
		ring[i].focus_neighbor_bottom = ring[i].get_path_to(ring[(i + 1) % ring.size()])
	_back.focus_neighbor_top = _back.get_path_to(buttons[-1] if not buttons.is_empty() else _accept)
	visible = true
	if buttons.is_empty():
		# No facility trains: without the growth data the farm says no_data, else nothing here trains.
		_facility = ""
		_lines = PackedStringArray()
		_preview.text = ""
		var no_data: bool = core.preview(digimon_index, "").get("refusal", "") == "no_data"
		_set_accept("REFUSAL_NO_DATA" if no_data else "REFUSAL_NO_TRAINING")
		_back.grab_focus()
		_hint.text = _accept.tooltip_text
	else:
		var at := 0  # the facility of the last time, whichever the Digimon (docs/desenho-remake-cursor.md)
		for i in buttons.size():
			if buttons[i].get_meta("id") == _facility:
				at = i
		buttons[at].grab_focus()  # its focus_entered shows the preview


## The texts on the panel: what the player reads.
func shown() -> Dictionary:
	var names := []
	for child in _list.get_children():
		if child is Button and not child.is_queued_for_deletion():
			names.append(child.text)
	return {"title": _title.text, "facilities": names, "preview": Array(_lines), "result": _result.text,
		"hint": _hint.text, "accept_disabled": _accept.disabled}


func close() -> void:
	if not visible:
		return
	visible = false
	closed.emit()


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		close()
		get_viewport().set_input_as_handled()


func _show_facility(id: String) -> void:
	_facility = id
	var p: Dictionary = _core.preview(_digimon, id)
	_lines = PackedStringArray()
	for o in p.get("outcomes", []):
		var parts := PackedStringArray()
		for g in o["gains"]:
			parts.append(GrowthText.amount_range(GrowthText.category(g["category"]), int(g["low"]), int(g["high"])))
		var what := " · ".join(parts) if not parts.is_empty() else tr("OUTCOME_NOTHING")
		_lines.append(tr("OUTCOME_LINE") % [int(o["weight"]), what])
	if int(p.get("fail_weight", 0)) > 0:
		_lines.append(tr("FAIL_LINE") % int(p["fail_weight"]))
	var costs := PackedStringArray()
	for e in p.get("effects", []):
		costs.append(GrowthText.amount_range(GrowthText.effect(e["kind"]), int(e["low"]), int(e["high"])))
	if not costs.is_empty():
		_lines.append(tr("COSTS_LINE") % " · ".join(costs))
	_preview.text = "\n".join(_lines)
	var refusal := String(p.get("refusal", ""))
	_set_accept(REFUSALS.get(refusal, refusal) if not refusal.is_empty() else "")
	_hint.text = tr("HINT_FACILITY") if refusal.is_empty() else _accept.tooltip_text


func _set_accept(refusal_key: String) -> void:
	_accept.disabled = not refusal_key.is_empty()
	_accept.tooltip_text = tr(refusal_key if not refusal_key.is_empty() else "HINT_TRAIN_ACCEPT")
	if _accept.has_focus():
		_hint.text = _accept.tooltip_text


func _train() -> void:
	if _core == null or _facility.is_empty():
		return
	var r: Dictionary = _core.train(_digimon, _facility)
	var refusal := String(r.get("refusal", ""))
	if not refusal.is_empty():
		_set_accept(REFUSALS.get(refusal, refusal))
		_hint.text = _accept.tooltip_text
		return
	if int(r.get("outcome", -1)) < 0:
		_result.text = tr("RESULT_FAILED")
	else:
		var parts := PackedStringArray()
		for g in r.get("gains", []):
			parts.append("%s %s" % [GrowthText.category(g["category"]), GrowthText.signed(int(g["amount"]))])
		_result.text = tr("RESULT_LINE") % " · ".join(parts)
	_result.visible = true
	var focused := _accept.has_focus()
	_show_facility(_facility)  # the farm changed: the preview and the refusal follow it
	if focused:
		_hint.text = _accept.tooltip_text
