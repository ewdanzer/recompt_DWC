class_name CageMenu
extends Control
## The farm's cages (docs/desenho-remake-fazenda.md, "Tela"): on the left each one with how many live in it, on the right
## what the chosen one is, the farm's Digimon (choosing one moves it there) and cleaning it, storing it or putting it
## on the farm.
## The farm's clock waits while it is open.
## Controller and keyboard: up and down walk the cages, right goes to the Digimon and the buttons, left back to the
## cages, A (ui_accept) does what the button says, B (ui_cancel) closes. With the mouse, a cage is chosen
## as the pointer passes.

signal closed

const REFUSALS := {"no_data": "REFUSAL_NO_DATA", "busy": "HUNT_BUSY"}

@onready var _panel: PanelContainer = %Panel
@onready var _space: Label = %Space
@onready var _cages: VBoxContainer = %Cages
@onready var _name: Label = %Name
@onready var _description: Label = %Description
@onready var _living: Label = %Living
@onready var _digimon: GridContainer = %Digimon
@onready var _told: Label = %Told
@onready var _clean: Button = %Clean
@onready var _place: Button = %Place
@onready var _back: Button = %Back

var _core: FarmCore
var _was_paused := false
var _all := {}  ## FarmCore.cages() now
var _selected := ""


func _ready() -> void:
	visible = false
	_clean.pressed.connect(clean)
	_place.pressed.connect(place_or_store)
	_back.pressed.connect(close)


## Opens on `core`'s farm at the cage of the last time (docs/desenho-remake-cursor.md), else at the Waiting Room; its clock waits until close.
func open(core: FarmCore) -> void:
	_core = core
	_was_paused = core.paused
	core.paused = true
	visible = true
	_told.text = ""
	_all = core.cages()
	if _row(_selected).is_empty():
		_selected = "waiting_room"
	_refresh()
	_cage_button(_selected).grab_focus()
	MenuFocus.show_row(_cage_button(_selected))


func close() -> void:
	if not visible:
		return
	visible = false
	_core.paused = _was_paused
	closed.emit()


## The texts on the menu: what the player reads.
func shown() -> Dictionary:
	var texts := func(b: Button) -> String: return b.text
	return {"visible": visible, "space": _space.text, "cages": _cages.get_children().map(texts), "selected": _selected,
		"name": _name.text, "description": _description.text, "digimon": _digimon.get_children().map(texts),
		"clean_disabled": _clean.disabled, "place": _place.text, "place_disabled": _place.disabled, "told": _told.text}


## Chooses cage `id`: what it is, and who can move there, on the right.
func select(id: String) -> void:
	if id == _selected or _row(id).is_empty():
		return
	_selected = id
	_told.text = ""
	_show()


## Moves farm.digimon[index] to the chosen cage.
func bring(index: int) -> void:
	var refusal := _core.move_home(index, _selected)
	if refusal == "already":
		return
	_refresh()
	if refusal.is_empty():
		var d: Dictionary = _core.snapshot()["digimon"][index]
		_told.text = tr("CAGES_FULL_NOW" if d["cage"]["crowded"] and not d["resting"] else "CAGES_MOVED") % [
				GrowthText.display_name(String(d["name"])), String(d["home_name"])]
	else:
		_told.text = tr(REFUSALS.get(refusal, refusal))
		Sound.ui("refuse")
	(_digimon.get_child(index) as Button).grab_focus()


## Cleans the chosen cage, also with nobody there.
func clean() -> void:
	var refusal := _core.clean_cage(_selected)
	if refusal.is_empty():
		_told.text = tr("CAGES_CLEANED") % String(_row(_selected)["name"])
	else:
		_told.text = tr("REFUSAL_NOTHING_TO_CLEAN")
		Sound.ui("refuse")
	_refresh()
	_clean.grab_focus()


func place_or_store() -> void:
	var c := _row(_selected)
	if _place.disabled:
		_told.text = _why_not(c)
		Sound.ui("refuse")
		return
	var refusal := _core.store_cage(_selected) if c["placed"] else _core.place_cage(_selected)
	_refresh()
	if not refusal.is_empty():
		_told.text = tr(REFUSALS.get(refusal, refusal))
		Sound.ui("refuse")
	elif c["placed"]:
		_told.text = tr("CAGES_STORED_NOW") % [String(c["name"]), String(_row("waiting_room")["name"])]
	else:
		_told.text = tr("CAGES_PLACED_NOW") % String(c["name"])
	_place.grab_focus()


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		close()
		get_viewport().set_input_as_handled()


func _row(id: String) -> Dictionary:
	for c: Dictionary in _all["list"]:
		if c["id"] == id and c["owned"]:
			return c
	return {}


func _cage_button(id: String) -> Button:
	for b: Button in _cages.get_children():
		if b.get_meta("id") == id:
			return b
	return _back


## The farm as it is now: the list, then the chosen cage.
func _refresh() -> void:
	_all = _core.cages()
	var cells := int(_all["cells"])
	_space.text = tr("CAGES_NO_LIMIT") % int(_all["used"]) if cells < 0 else tr("CAGES_SPACE") % [int(_all["used"]), cells]
	_clear(_cages)
	for c: Dictionary in _all["list"]:
		if not c["owned"]:
			continue
		var id := String(c["id"])
		var button := _button(_cages, String(c["name"]))
		button.set_meta("id", id)
		if not c["placed"]:
			button.text += " (%s)" % tr("CAGES_STORED")
			button.modulate.a = 0.55
		elif int(c["capacity"]) > 0:
			button.text += "  %d/%d" % [int(c["living"]), int(c["capacity"])]
		else:
			button.text += "  %d" % int(c["living"])
		if int(c["level"]) > 0:
			button.text += " · " + tr("CAGE_LEVEL") % [int(c["level"]), ShopMenu.TOP_CAGE_LEVEL]
		if int(c["dirt"]) > 0:
			button.text += " · " + tr("CAGES_DIRT") % int(c["dirt"])
		button.focus_entered.connect(select.bind(id))
	_show()


func _show() -> void:
	var c := _row(_selected)
	_name.text = String(c["name"])
	_description.text = GrowthText.cage(c) if int(c["cells"]) > 0 else ""
	_living.visible = c["placed"]
	_clear(_digimon)
	var list: Array = _core.snapshot().get("digimon", [])
	for i in list.size():
		var d: Dictionary = list[i]
		var here: bool = d["home"] == _selected
		var who := GrowthText.display_name(String(d["name"])) if not d.get("is_egg", false) else tr("STAGE_0")
		var button := _button(_digimon, "%s%d · %s" % ["✓ " if here else "", i + 1, who])
		if not here:
			button.text += " (%s)" % String(d["home_name"])
		var troubles := GrowthText.cage_troubles(d["cage"])
		if here and not troubles.is_empty():
			button.text += "\n" + tr(troubles[0])
		button.visible = c["placed"]
		button.pressed.connect(bring.bind(i))
	_place.text = tr("CAGES_STORE" if c["placed"] else "CAGES_PLACE")
	_clean.disabled = int(c["dirt"]) == 0
	var why := _why_not(c)
	_place.disabled = not why.is_empty()
	if not why.is_empty() and _told.text.is_empty():
		_told.text = why
	_link_focus()
	_fit_panel.call_deferred()


## Why the chosen cage cannot be stored or put on the farm; "" when it can.
func _why_not(c: Dictionary) -> String:
	if c["id"] == "waiting_room":
		return tr("CAGES_FIXED")
	if c["placed"] or String(c["place_refusal"]).is_empty():
		return ""
	if c["place_refusal"] == "no_space":
		return tr("CAGES_NO_SPACE") % [int(c["cells"]), maxi(int(_all["cells"]) - int(_all["used"]), 0)]
	return tr(REFUSALS.get(c["place_refusal"], c["place_refusal"]))


func _button(parent: Control, text: String) -> Button:
	var button := Button.new()
	button.text = text
	button.alignment = HORIZONTAL_ALIGNMENT_LEFT
	button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	button.mouse_entered.connect(button.grab_focus)
	parent.add_child(button)
	return button


static func _clear(parent: Control) -> void:
	for child in parent.get_children():
		parent.remove_child(child)
		child.queue_free()


## The cages are one ring; the Digimon, the place button and Back another, two Digimon a line.
func _link_focus() -> void:
	var cages := _cages.get_children()
	var right: Array = _digimon.get_children().filter(func(b: Button) -> bool: return b.visible)
	var columns := _digimon.columns
	var chosen := _cage_button(_selected)
	var first := _place if _clean.disabled else _clean  # of the buttons below
	for i in cages.size():
		_link(cages[i], cages[i - 1], cages[(i + 1) % cages.size()], cages[i], right[0] if not right.is_empty() else first)
	for i in right.size():
		_link(right[i], right[i - columns] if i >= columns else _back, right[i + columns] if i + columns < right.size() else first,
				chosen if i % columns == 0 else right[i - 1], right[mini(i + 1, right.size() - 1)])
	var above: Control = right[-1] if not right.is_empty() else _back
	_link(_clean, above, right[0] if not right.is_empty() else _clean, chosen, _place)
	_link(_place, above, right[0] if not right.is_empty() else _place, chosen if _clean.disabled else _clean, _back)
	_link(_back, above, right[0] if not right.is_empty() else _back, _place, _back)


static func _link(from: Control, top: Control, bottom: Control, left: Control, right: Control) -> void:
	from.focus_neighbor_top = from.get_path_to(top)
	from.focus_neighbor_bottom = from.get_path_to(bottom)
	from.focus_neighbor_left = from.get_path_to(left)
	from.focus_neighbor_right = from.get_path_to(right)


## The panel at its content's size, in the middle of the screen.
func _fit_panel() -> void:
	_panel.reset_size()
	_panel.position = ((size - _panel.size) / 2.0).round()
