class_name BattleResult
extends Control
## The end of a battle (docs/plano-remake-batalha.md, task 18): victory or defeat; for each Digimon of the team what
## the battle changed on its record (battles, wins, renown, stress); the fee, the prize, the title won and the new rank.
## Continue (A or B) goes back to the farm.

signal continued

@onready var _title: Label = %Title
@onready var _note: Label = %Note
@onready var _lines: VBoxContainer = %Lines
@onready var _money: Label = %Money
@onready var _honors: Label = %Honors
@onready var _continue: Button = %Continue

const STATS := [["battles", "RESULT_BATTLES"], ["wins", "RESULT_WINS"], ["renown", "RESULT_RENOWN"],
		["stress", "RESULT_STRESS"]]


func _ready() -> void:
	visible = false
	_continue.pressed.connect(func() -> void:
		visible = false
		continued.emit())


## Shows FarmCore.finish_battle's `result`. `before`: each fighting Digimon's record before the battle (its index ->
## the snapshot's entry); `names`: index -> the name shown; `offer`: the offer fought (its name for a title).
func show_result(result: Dictionary, before: Dictionary, names: Dictionary, offer: Dictionary) -> void:
	var won: bool = result.get("won", false)
	_title.text = tr("RESULT_VICTORY") if won else tr("RESULT_DEFEAT")
	_note.text = tr("RESULT_TIME_UP") if result.get("time_up", false) else ""
	_note.visible = not _note.text.is_empty()
	for child in _lines.get_children():
		_lines.remove_child(child)
		child.queue_free()
	for f: Dictionary in result.get("fighters", []):
		var i := int(f["digimon"])
		var was: Dictionary = before.get(i, {})
		var parts := PackedStringArray()
		for stat in STATS:
			parts.append(tr(stat[1]) % GrowthText.signed(int(f.get(stat[0], 0)) - int(was.get(stat[0], 0))))
		var line := Label.new()
		line.text = "%s: %s" % [names.get(i, "?"), " · ".join(parts)]
		_lines.add_child(line)
	var money := PackedStringArray()
	if int(result.get("fee", 0)) > 0:
		money.append(tr("RESULT_FEE") % GrowthText.signed(-int(result["fee"])))
	if int(result.get("prize", 0)) > 0:
		money.append(tr("RESULT_PRIZE") % GrowthText.signed(int(result["prize"])))
	_money.text = " · ".join(money)
	_money.visible = not money.is_empty()
	var honors := PackedStringArray()
	if not String(result.get("title", "")).is_empty():
		honors.append(tr("RESULT_TITLE") % String(offer.get("name", result["title"])))
	if result.get("rank_up", false):
		honors.append(tr("RESULT_RANK_UP") % int(result.get("rank", 0)))
	_honors.text = " · ".join(honors)
	_honors.visible = not honors.is_empty()
	_continue.text = tr("CONTINUE")
	visible = true
	_continue.grab_focus()


## The texts on the screen: what the player reads.
func shown() -> Dictionary:
	var lines := []
	for child in _lines.get_children():
		if not child.is_queued_for_deletion():
			lines.append(child.text)
	return {"visible": visible, "title": _title.text, "note": _note.text, "lines": lines, "money": _money.text,
		"honors": _honors.text}


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		_continue.pressed.emit()
		get_viewport().set_input_as_handled()
