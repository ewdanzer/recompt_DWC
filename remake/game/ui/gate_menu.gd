class_name GateMenu
extends Control
## The hunt's gates (docs/desenho-remake-caca.md, "Como fica"; docs/plano-remake-caca.md, task 11): the list of the
## gates on the left (FarmCore.gates), each with its fee and, when closed, what opens it; on the right the chosen gate's
## name, terrain, day or night there now, description, fee and the hunt's time from now. Enter calls
## FarmCore.begin_hunt and hands the hunt on (hunt_started); it is disabled, with the reason, while the farm would refuse
## it (FarmCore.can_hunt). The Partner button, left of Enter, names the Digimon that goes along (FarmCore.partners) and
## passes to the next on A or a click (docs/desenho-remake-caca.md, "Revisão de 2026-12-25"). Controller, keyboard and
## mouse: up and down walk the list (a gate is chosen as it takes the focus or the mouse), A (ui_accept) or a click
## enters it, B (ui_cancel) closes.

signal closed
## Enter started a hunt: the hunt's scene plays it (FarmCore.finish_hunt ends it).
signal hunt_started(hunt: HuntCore, gate: Dictionary)

## FarmCore.can_hunt's refusals; "closed" reads as what opens the gate.
const REFUSALS := {"no_data": "GATE_NONE", "no_such_gate": "GATE_NONE", "too_late": "HUNT_TOO_LATE",
		"no_money": "HUNT_NO_MONEY", "busy": "HUNT_BUSY", "no_partner": "HUNT_NO_PARTNER"}

@onready var _panel: PanelContainer = %Panel
@onready var _gates: VBoxContainer = %Gates
@onready var _name: Label = %Name
@onready var _terrain: Label = %Terrain
@onready var _light: Label = %Light
@onready var _description: Label = %Description
@onready var _fee: Label = %Fee
@onready var _time: Label = %Time
@onready var _refusal: Label = %Refusal
@onready var _hint: Label = %Hint
@onready var _enter: Button = %Enter
@onready var _partner_button: Button = %Partner
@onready var _back: Button = %Back

var _core: FarmCore
var _list: Array = []  ## FarmCore.gates() when the menu opened
var _selected: Dictionary = {}  ## the gate on the right
var _buttons: Array[Button] = []
var _partners: Array = []  ## FarmCore.partners() when the menu opened
var _partner := 0  ## the one along, in _partners


func _ready() -> void:
	visible = false
	_enter.pressed.connect(enter)
	_back.pressed.connect(close)
	_back.focus_entered.connect(func() -> void: _hint.text = tr("HINT_MATCH_BACK"))
	_enter.focus_entered.connect(func() -> void: _hint.text = _enter.tooltip_text)
	_partner_button.pressed.connect(next_partner)
	_partner_button.focus_entered.connect(func() -> void: _hint.text = tr("HINT_GATE_PARTNER"))
	_partner_button.focus_neighbor_right = _partner_button.get_path_to(_enter)
	_enter.focus_neighbor_left = _enter.get_path_to(_partner_button)
	_enter.focus_neighbor_right = _enter.get_path_to(_back)
	_back.focus_neighbor_left = _back.get_path_to(_enter)


## Opens the gates of `core`'s farm, the first chosen.
func open(core: FarmCore) -> void:
	_core = core
	_list = core.gates()
	_partners = core.partners()
	_partner = 0
	_show_partner()
	visible = true
	_build()


## The texts on the menu: what the player reads.
func shown() -> Dictionary:
	var rows := []
	for button in _buttons:
		rows.append(button.get_meta("row"))
	return {"visible": visible, "rows": rows, "selected": String(_selected.get("id", "")),
		"description": _description.text, "enter_disabled": _enter.disabled, "refusal": _refusal.text,
		"partner": String(_partners[_partner]["name"]) if _partner < _partners.size() else "",
		"partner_index": _partner_index(), "partners": _partners.size(), "partner_text": _partner_button.text}


## The Partner button: the next Digimon that can fight goes along (back to the first after the last).
func next_partner() -> void:
	if _partners.size() < 2:
		return
	_partner = (_partner + 1) % _partners.size()
	_show_partner()
	if not _selected.is_empty():
		_set_refusal(_core.can_hunt(String(_selected["id"]), _partner_index()), _selected)


## Chooses gate `id` (its details on the right, Enter as the farm would answer) and focuses its row.
func select(id: String) -> void:
	for i in _list.size():
		if _list[i]["id"] == id:
			_show(_list[i])
			if i < _buttons.size() and not _buttons[i].has_focus():
				_buttons[i].grab_focus()


## Enter: FarmCore.begin_hunt at the chosen gate; the hunt goes to hunt_started and the menu closes. A refusal stays on
## the screen.
func enter() -> void:
	if _core == null or _selected.is_empty():
		return
	var gate := _selected
	var hunt := _core.begin_hunt(String(gate["id"]), _partner_index())
	if hunt == null:
		_set_refusal(_core.last_error(), gate)
		return
	visible = false
	hunt_started.emit(hunt, gate)


func close() -> void:
	if not visible:
		return
	visible = false
	closed.emit()


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		close()
		get_viewport().set_input_as_handled()


func _build() -> void:
	for child in _gates.get_children():
		_gates.remove_child(child)
		child.queue_free()
	_buttons.clear()
	for g: Dictionary in _list:
		var button := Button.new()
		var reason := _reason(g)
		var line := "%s · %s" % [String(g["name"]), _fee_text(int(g["fee"]))]
		if bool(g["open"]) and bool(g["night"]):
			line += " · " + tr("GATE_NIGHT")
		button.text = line if reason.is_empty() else "%s\n%s" % [line, reason]
		button.alignment = HORIZONTAL_ALIGNMENT_LEFT
		button.set_meta("row", {"id": g["id"], "name": g["name"], "fee": g["fee"], "open": g["open"],
			"night": g["night"], "reason": reason, "text": button.text})
		var id := String(g["id"])
		button.focus_entered.connect(func() -> void: select(id))
		button.mouse_entered.connect(button.grab_focus)
		button.pressed.connect(enter)
		_gates.add_child(button)
		_buttons.append(button)
	var ring: Array[Control] = []
	ring.append_array(_buttons)
	ring.append(_partner_button)
	for i in ring.size():
		ring[i].focus_neighbor_top = ring[i].get_path_to(ring[i - 1])
		ring[i].focus_neighbor_bottom = ring[i].get_path_to(ring[(i + 1) % ring.size()])
	for button: Button in [_enter, _back]:
		button.focus_neighbor_top = button.get_path_to(_buttons[-1] if not _buttons.is_empty() else _partner_button)
		button.focus_neighbor_bottom = button.get_path_to(_buttons[0] if not _buttons.is_empty() else _partner_button)
	_fit_panel.call_deferred()
	if _list.is_empty():
		_selected = {}
		_name.text = tr("GATE_NONE")
		for label in [_terrain, _light, _description, _fee, _time, _refusal]:
			label.text = ""
		_terrain.visible = false
		_light.visible = false
		_enter.disabled = true
		_back.grab_focus()
		return
	select(String(_list[0]["id"]))


func _show(g: Dictionary) -> void:
	_selected = g
	_name.text = String(g["name"])
	_terrain.text = String(g["terrain"])
	_terrain.visible = true
	_light.text = tr("GATE_NIGHT") if bool(g["night"]) else tr("GATE_DAY")
	_light.visible = true
	_description.text = String(g["description"])
	_fee.text = _fee_text(int(g["fee"]))
	var minutes := int(g.get("minutes", 0))
	_time.text = tr("GATE_TIME") % [minutes / 60, minutes % 60]
	_set_refusal(_core.can_hunt(String(g["id"]), _partner_index()) if _core != null else "no_data", g)
	_hint.text = _refusal.text if not _refusal.text.is_empty() else tr("HINT_GATE")


func _set_refusal(refusal: String, g: Dictionary) -> void:
	_refusal.text = "" if refusal.is_empty() else (_reason(g) if refusal == "closed" else tr(REFUSALS.get(refusal, refusal)))
	_enter.disabled = not refusal.is_empty()
	_enter.tooltip_text = _refusal.text if not refusal.is_empty() else tr("HINT_GATE")


## What opens a closed gate ("Rank 2 needed", "Win: Bloom Cup"); "" when it is open.
func _reason(g: Dictionary) -> String:
	if bool(g["open"]):
		return ""
	match String(g["unlock"]):
		"rank":
			return tr("GATE_NEEDS_RANK") % int(g["value"])
		"title":
			return tr("GATE_NEEDS_TITLE") % String(g["title_name"])
		"password":
			return tr("GATE_NEEDS_PASSWORD")
	return ""


## The farm's index of the one along, -1 when none can fight.
func _partner_index() -> int:
	return int(_partners[_partner]["index"]) if _partner < _partners.size() else -1


func _show_partner() -> void:
	_partner_button.text = tr("GATE_PARTNER") % GrowthText.display_name(String(_partners[_partner]["name"])) \
		if _partner < _partners.size() else tr("GATE_NO_PARTNER")
	_partner_button.disabled = _partners.size() < 2


func _fee_text(fee: int) -> String:
	return tr("GATE_FREE") if fee == 0 else tr("GATE_FEE") % fee


## The panel at its content's size, in the middle of the screen.
func _fit_panel() -> void:
	_panel.reset_size()
	_panel.position = ((size - _panel.size) / 2.0).round()
