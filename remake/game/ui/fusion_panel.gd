class_name FusionPanel
extends Control
## The fusions (docs/desenho-remake-fusao.md), over the guide: the pairs on the left (the form is "???" until the farm
## has seen it); on the right who stays, who joins it, and why not when it cannot be. Two presses of Fuse do it.
## The farm waits while it is open, so that what is shown is what is done.
## Controller, keyboard and mouse: up and down walk the pairs, then what is on the right and the buttons; left and
## right change who stays and who joins; ui_cancel or Back closes.

signal closed
## Done: where the new one is now, and where the other was.
signal fused(index: int, gone: int)

const REFUSALS := {"unwell": "FUSION_UNWELL", "low_bond": "FUSION_LOW_BOND", "rank_too_low": "FUSION_RANK",
		"no_room": "FUSION_NO_ROOM", "busy": "FUSION_BUSY"}

@onready var _title: Label = %Title
@onready var _pairs: VBoxContainer = %Pairs
@onready var _form: Label = %Form
@onready var _keep: Button = %Keep
@onready var _join: Button = %Join
@onready var _why: Label = %Why
@onready var _hint: Label = %Hint
@onready var _fuse: Button = %Fuse
@onready var _back: Button = %Back

var _core: FarmCore
var _digimon: Array = []  ## the farm's, from the snapshot
var _list: Array = []  ## FarmCore.fusions()
var _at := 0  ## the pair chosen
var _keeps: Array[int] = []  ## who may stay, by place in the farm
var _joins: Array[int] = []
var _keep_at := 0
var _join_at := 0
var _was_paused := false
var _sure := false  ## Fuse was pressed once


func _ready() -> void:
	visible = false
	_back.pressed.connect(close)
	_back.focus_entered.connect(func() -> void: _hint.text = tr("HINT_BACK_TO_GUIDE"))
	_fuse.pressed.connect(_on_fuse)
	_fuse.focus_entered.connect(func() -> void: _hint.text = tr("HINT_FUSE"))
	_fuse.focus_exited.connect(func() -> void: _ask(false))
	for line: Button in [_keep, _join]:
		line.focus_entered.connect(func() -> void: _hint.text = tr("HINT_FUSION_LINE"))
		line.pressed.connect(_step.bind(line, 1))
		line.gui_input.connect(func(event: InputEvent) -> void:
			var step := Settings.step_of(event, line)
			if step != 0:
				Sound.ui("focus")
				_step(line, step))
	var ring: Array[Button] = [_keep, _join, _fuse, _back]
	for i in range(1, ring.size()):
		ring[i].focus_neighbor_top = ring[i].get_path_to(ring[i - 1])
		ring[i - 1].focus_neighbor_bottom = ring[i - 1].get_path_to(ring[i])
	_fuse.focus_neighbor_right = _fuse.get_path_to(_back)
	_back.focus_neighbor_left = _back.get_path_to(_fuse)


## The pairs, on the first that farm.digimon[digimon_index] is of, else the first that can be done, else the first.
func open(core: FarmCore, digimon_index: int) -> void:
	_core = core
	if not visible:
		_was_paused = core.paused
	core.paused = true
	_at = 0
	_keeps.clear()
	_joins.clear()
	_digimon = core.snapshot().get("digimon", [])
	_list = core.fusions()
	_title.text = tr("FUSIONS")
	_back.text = tr("BACK")
	for child in _pairs.get_children():
		_pairs.remove_child(child)
		child.queue_free()
	var rows: Array[Button] = []
	var own := -1
	var ready := -1
	var species := String(_digimon[digimon_index]["species"]) if digimon_index < _digimon.size() else ""
	for i in _list.size():
		var f: Dictionary = _list[i]
		var row := Button.new()
		row.alignment = HORIZONTAL_ALIGNMENT_LEFT
		row.clip_text = true
		row.set_meta("text", "%s + %s → %s" % [_name(f["a_name"]), _name(f["b_name"]), _form_name(f)])
		row.focus_entered.connect(_choose.bind(i))
		row.pressed.connect(func() -> void: _keep.grab_focus())
		_pairs.add_child(row)
		rows.append(row)
		if own < 0 and species in [f["a"], f["b"]]:
			own = i
		if ready < 0 and not _of(f["a"]).is_empty() and not _of(f["b"]).is_empty():
			ready = i
	for i in rows.size():
		rows[i].focus_neighbor_top = rows[i].get_path_to(rows[i - 1] if i > 0 else _back)
		rows[i].focus_neighbor_bottom = rows[i].get_path_to(rows[i + 1] if i + 1 < rows.size() else _keep)
		rows[i].focus_neighbor_right = rows[i].get_path_to(_keep)
	visible = true
	if rows.is_empty():
		_back.grab_focus()
		return
	_back.focus_neighbor_bottom = _back.get_path_to(rows[0])
	var first := own if own >= 0 else maxi(ready, 0)
	_choose(first)
	if species in [_list[first]["a"], _list[first]["b"]]:
		_keep_at = maxi(_keeps.find(digimon_index), 0)
		_show_pair()
	rows[first].grab_focus()
	MenuFocus.show_row(rows[first])


func close() -> void:
	if not visible:
		return
	visible = false
	_core.paused = _was_paused
	closed.emit()


func shown() -> Dictionary:
	return {"pairs": _pairs.get_children().map(func(b: Button) -> String: return b.text), "form": _form.text,
		"keep": _keep.text, "join": _join.text, "why": _why.text, "fuse": _fuse.text, "fuse_disabled": _fuse.disabled,
		"hint": _hint.text}


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		close()
		get_viewport().set_input_as_handled()


static func _name(raw: String) -> String:
	return GrowthText.display_name(raw)


func _form_name(f: Dictionary) -> String:
	return _name(f["name"]) if f["seen"] else tr("UNKNOWN_NAME")


## The places in the farm of the Digimon of a species.
func _of(species: String) -> Array[int]:
	var out: Array[int] = []
	for i in _digimon.size():
		if String(_digimon[i]["species"]) == species:
			out.append(i)
	return out


func _choose(index: int) -> void:
	if index == _at and not _keeps.is_empty():
		return
	_at = index
	_keep_at = 0
	_join_at = 0
	_show_pair()


func _step(line: Button, step: int) -> void:
	if line == _keep:
		_keep_at = posmod(_keep_at + step, maxi(_keeps.size(), 1))
		_join_at = 0
	else:
		_join_at = posmod(_join_at + step, maxi(_joins.size(), 1))
	_show_pair()


func _show_pair() -> void:
	var f: Dictionary = _list[_at]
	_keeps = _of(f["a"]) + _of(f["b"])
	var other: String = f["b"]
	if not _keeps.is_empty() and String(_digimon[_keeps[_keep_at]]["species"]) == f["b"]:
		other = f["a"]
	_joins = _of(other) if not _keeps.is_empty() else ([] as Array[int])
	_form.text = _form_name(f)
	for i in _pairs.get_child_count():
		var row: Button = _pairs.get_child(i)
		if i == _at:
			_keep.focus_neighbor_top = _keep.get_path_to(row)
		row.text = ("▶ " if i == _at else "") + String(row.get_meta("text"))
	_keep.text = tr("FUSION_KEEP") % (_line(_keeps[_keep_at]) if not _keeps.is_empty() else "—")
	_join.text = tr("FUSION_JOIN") % (_line(_joins[_join_at]) if not _joins.is_empty() else "—")
	_keep.disabled = _keeps.is_empty()
	_join.disabled = _joins.is_empty()
	var why := ""
	if _joins.is_empty():
		var missing: String = f["a_name"] if _of(f["a"]).is_empty() else f["b_name"]
		why = tr("FUSION_BOTH_MISSING") if _keeps.is_empty() else tr("FUSION_MISSING") % _name(missing)
	else:
		var refusal := _core.can_fuse(_keeps[_keep_at], _joins[_join_at])
		why = tr(REFUSALS.get(refusal, refusal)) if not refusal.is_empty() else ""
	_why.text = why if not why.is_empty() else tr("FUSION_READY")
	_fuse.disabled = not why.is_empty()
	_ask(false)


## "Koromon · bond 60".
func _line(index: int) -> String:
	var d: Dictionary = _digimon[index]
	return tr("FUSION_LINE") % [_name(String(d["name"])), int(d["bond"])]


func _ask(on: bool) -> void:
	_sure = on
	_fuse.text = tr("FUSION_SURE" if on else "FUSE")


func _on_fuse() -> void:
	if not _sure:
		_ask(true)
		_hint.text = tr("HINT_FUSION_SURE")
		return
	var gone := _joins[_join_at]
	var r := _core.fuse(_keeps[_keep_at], gone)
	if not String(r["refusal"]).is_empty():
		_digimon = _core.snapshot().get("digimon", [])
		_keep_at = 0
		_join_at = 0
		_show_pair()
		Sound.ui("refuse")
		return
	visible = false
	_core.paused = _was_paused
	fused.emit(int(r["digimon"]), gone)
