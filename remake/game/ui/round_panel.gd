class_name RoundPanel
extends Control
## Between an event's rounds (docs/desenho-remake-campeonato.md, "A interface"; docs/plano-remake-campeonato.md,
## task 7): the round won, each Digimon's HP and TP as the next round starts it (the HP full, the TP after the
## recovery: every battle fills the HP, docs/notes/campeonato.md), the rounds as a bracket (the teams beaten, the
## next one, the rest unknown) and the next opponent. "Next round" (focused) starts it; "Give up" ends the event. B does
## not give up: leaving an event takes the button.

signal next_requested
signal give_up_requested

@onready var _title: Label = %Title
@onready var _note: Label = %Note
@onready var _lines: VBoxContainer = %Lines
@onready var _bracket: VBoxContainer = %Bracket
@onready var _next_foe: Label = %NextFoe
@onready var _hint: Label = %Hint
@onready var _next: Button = %Next
@onready var _give_up: Button = %GiveUp


func _ready() -> void:
	visible = false
	_next.pressed.connect(func() -> void: next_requested.emit())
	_give_up.pressed.connect(func() -> void: give_up_requested.emit())
	_give_up.focus_neighbor_right = _give_up.get_path_to(_next)
	_next.focus_neighbor_left = _next.get_path_to(_give_up)


## Shows FarmCore.finish_round's `result` (a round won, the event not over) with FarmCore.event_state's `state`.
func show_round(result: Dictionary, state: Dictionary) -> void:
	_title.text = tr("ROUND_TITLE") % [int(result.get("round", 0)) + 1, int(result.get("rounds", 0))]
	_note.text = tr("ROUND_WON")
	_clear(_lines)
	for d: Dictionary in state.get("team", []):
		_add(_lines, "%s: HP %d/%d · TP %d/%d" % [GrowthText.display_name(String(d.get("species", ""))), int(d["hp"]),
			int(d["max_hp"]), int(d["tp"]), int(d["max_tp"])])
	_clear(_bracket)
	var beaten: Array = Array(state.get("beaten", []))
	var next: Dictionary = state.get("next", {})
	var round := int(state.get("round", 0))
	for k in int(state.get("rounds", 0)):
		if k < round:
			_add(_bracket, "✓ %s" % (beaten[k] if k < beaten.size() else "?"))
		elif k == round:
			_add(_bracket, "▶ %s" % String(next.get("name", "?")))
		else:
			_add(_bracket, "?")
	var species := PackedStringArray()
	for id in next.get("species", []):
		species.append(GrowthText.display_name(String(id)))
	_next_foe.text = tr("ROUND_NEXT_FOE") % String(next.get("name", "?"))
	if not species.is_empty():
		_next_foe.text += " (%s)" % ", ".join(species)
	_hint.text = Settings.say("HINT_ROUND")
	_next.text = tr("ROUND_NEXT")
	_give_up.text = tr("ROUND_GIVE_UP")
	visible = true
	_next.grab_focus()


## The texts on the screen: what the player reads.
func shown() -> Dictionary:
	return {"visible": visible, "title": _title.text, "note": _note.text, "lines": _texts(_lines),
		"bracket": _texts(_bracket), "next": _next_foe.text}


func _texts(box: VBoxContainer) -> Array:
	var out := []
	for child in box.get_children():
		if not child.is_queued_for_deletion():
			out.append((child as Label).text)
	return out


func _add(box: VBoxContainer, text: String) -> void:
	var line := Label.new()
	line.text = text
	box.add_child(line)


func _clear(box: VBoxContainer) -> void:
	for child in box.get_children():
		box.remove_child(child)
		child.queue_free()


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):  # B stays on the panel: giving up takes its button
		get_viewport().set_input_as_handled()
