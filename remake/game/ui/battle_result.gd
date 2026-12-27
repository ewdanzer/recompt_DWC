class_name BattleResult
extends Control
## The end of a battle (docs/plano-remake-batalha.md, task 18): victory or defeat; for each Digimon of the team what
## the battle changed on its record (battles, wins, bond, fatigue); the fee, the prize, the title won and the new rank.
## Continue (A or B) goes back to the farm. b2: Replay (docs/desenho-remake-ordens.md, "Rever") plays the battle
## again, its orders with it, and comes back to this screen. b3 (docs/desenho-remake-campeonato.md): an event's end
## (FarmCore.finish_round or give_up): "Eliminated" unless every round was won, the champion, and each classification.
## c1: a hunt's fight (show_hunt), with what it means for the hunt. c2 (docs/desenho-remake-treino.md): a practice's
## end ("practice" in the result): "Blue wins!" or "Red wins!" and each fighter's team before its name; no money, no
## honors.

signal continued
signal replay_requested
## The same battle once more, for real (docs/desenho-remake-conforto.md, "Revanche").
signal rematch_requested

@onready var _title: Label = %Title
@onready var _note: Label = %Note
@onready var _lines: VBoxContainer = %Lines
@onready var _money: Label = %Money
@onready var _honors: Label = %Honors
@onready var _continue: Button = %Continue
@onready var _replay: Button = %Replay
@onready var _rematch: Button = %Rematch
@onready var _no_rematch: Label = %NoRematch  ## why there is none now

const STATS := [["battles", "RESULT_BATTLES"], ["wins", "RESULT_WINS"], ["bond", "RESULT_BOND"],
		["fatigue", "RESULT_FATIGUE"]]


func _ready() -> void:
	visible = false
	_continue.pressed.connect(func() -> void:
		visible = false
		continued.emit())
	_replay.pressed.connect(func() -> void: replay_requested.emit())  # the scene hides this screen once it replays
	_rematch.pressed.connect(func() -> void: rematch_requested.emit())
	_rematch.focus_neighbor_right = _rematch.get_path_to(_replay)
	_replay.focus_neighbor_right = _replay.get_path_to(_continue)
	_continue.focus_neighbor_left = _continue.get_path_to(_replay)


## Shows FarmCore.finish_battle's `result`. `before`: each fighting Digimon's record before the battle (its index ->
## the snapshot's entry); `names`: index -> the name shown; `offer`: the offer fought (its name for a title);
## `replay`: Replay is offered. `rematch`: {} or {"refusal", "fee"} (BattleScene): Rematch is offered, or why not.
func show_result(result: Dictionary, before: Dictionary, names: Dictionary, offer: Dictionary, replay := false,
		rematch := {}) -> void:
	var won: bool = result.get("won", false)
	var event: bool = offer.get("event", false)
	var practice: bool = result.get("practice", false)
	_title.text = tr("RESULT_VICTORY") if won else tr("RESULT_ELIMINATED") if event else tr("RESULT_DEFEAT")
	if practice:  # won: Blue's, the side the player leads
		_title.text = tr("RESULT_BLUE_WINS") if won else tr("RESULT_RED_WINS")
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
		if practice:
			line.text = "%s — %s" % [tr("PRACTICE_BLUE") if int(f.get("team", 0)) == 0 else tr("PRACTICE_RED"), line.text]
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
	if result.get("champion", false):
		honors.append(tr("RESULT_CHAMPION"))
	var qualified := String(result.get("qualified", ""))
	if qualified == "preliminaries":
		honors.append(tr("RESULT_QUALIFIED_PRELIMINARIES"))
	elif qualified == "championship":
		honors.append(tr("RESULT_QUALIFIED_CHAMPIONSHIP"))
	if result.get("rank_up", false):
		honors.append(tr("RESULT_RANK_UP") % int(result.get("rank", 0)))
	_honors.text = " · ".join(honors)
	_honors.visible = not honors.is_empty()
	_continue.text = tr("CONTINUE")
	_replay.text = tr("REPLAY")
	_replay.visible = replay
	var refusal := String(rematch.get("refusal", ""))
	_rematch.visible = not rematch.is_empty() and refusal.is_empty()
	_rematch.text = tr("REMATCH_FEE") % int(rematch["fee"]) if int(rematch.get("fee", 0)) > 0 else tr("REMATCH")
	_replay.focus_neighbor_left = _replay.get_path_to(_rematch if _rematch.visible else _replay)
	_no_rematch.visible = not refusal.is_empty()
	_no_rematch.text = tr("NO_REMATCH") % tr(MatchMenu.REFUSALS.get(refusal, "ENTRY_STAGE")) if _no_rematch.visible else ""
	visible = true
	_continue.grab_focus()


## Shows HuntCore.finish_fight's `result` for the fight with `wild_name`: victory with "Scan it!", or a defeat with the
## partner resting or the wild one gone; "The time is up" when the fight's minutes ended the hunt. No record lines,
## money or Replay.
func show_hunt(result: Dictionary, wild_name: String) -> void:
	var down: bool = result.get("down", false)
	_title.text = tr("RESULT_VICTORY") if down else tr("RESULT_DEFEAT")
	if result.get("over", false):
		_note.text = tr("HUNT_TIME_UP")
	elif down:
		_note.text = tr("HUNT_SCAN_NOW") % wild_name
	elif result.get("partner_down", false):
		_note.text = tr("HUNT_PARTNER_REST")
	else:
		_note.text = tr("HUNT_RAN_OFF") % wild_name
	_note.visible = true
	for child in _lines.get_children():
		_lines.remove_child(child)
		child.queue_free()
	_money.visible = false
	_honors.visible = false
	_continue.text = tr("CONTINUE")
	_replay.visible = false
	_rematch.visible = false
	_no_rematch.visible = false
	visible = true
	_continue.grab_focus()


## The texts on the screen: what the player reads.
func shown() -> Dictionary:
	var lines := []
	for child in _lines.get_children():
		if not child.is_queued_for_deletion():
			lines.append(child.text)
	return {"visible": visible, "title": _title.text, "note": _note.text, "lines": lines, "money": _money.text,
		"honors": _honors.text, "replay": _replay.visible,
		"rematch": _rematch.text if _rematch.visible else "", "no_rematch": _no_rematch.text}


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		_continue.pressed.emit()
		get_viewport().set_input_as_handled()
