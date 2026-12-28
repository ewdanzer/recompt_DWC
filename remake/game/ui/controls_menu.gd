class_name ControlsMenu
extends Control
## The controls page of the options (docs/desenho-remake-conforto.md, "Controles"): a line for each action with its keys
## and its controller's buttons. Accepting one waits for the next key or button and gives it to the action
## (GameSettings.assign); Esc or WAIT seconds without one gives it up. After them, which stick walks and its slack
## (docs/desenho-remake-analogico.md). Restore puts everything back.

signal closed

const WAIT := 10.0  ## seconds
## The lines, by the screen they are for.
const GROUPS := {
	"CONTROLS_MENUS": ["ui_accept", "ui_cancel", "sheet_prev", "sheet_next", "pack_remove", "sound_mute"],
	"CONTROLS_FARM": ["open_status", "open_match", "open_hunt", "open_shop", "open_mail", "open_cages", "clock_slower",
		"clock_faster", "clock_pause", "clock_skip"],
	"CONTROLS_BATTLE": ["battle_orders", "battle_speed"],
	"CONTROLS_HUNT": ["hunt_up", "hunt_down", "hunt_left", "hunt_right", "hunt_act", "hunt_target", "hunt_use",
		"hunt_kit", "hunt_menu"]}

@onready var _lines: VBoxContainer = %Lines
@onready var _hint: Label = %Hint
@onready var _restore: Button = %Restore
@onready var _back: Button = %Back

var _cells := {}  ## action -> [the keys' button, the controller's]
var _stick: Button
var _slack: Button
var _action := ""  ## the action that waits for a key
var _pad := false
var _left := 0.0  ## seconds it still waits
var _since := -1  ## the frame it began to wait


func _ready() -> void:
	visible = false
	%Title.text = tr("OPTIONS_CONTROLS")
	%Keyboard.text = tr("CONTROLS_KEYBOARD")
	%Pad.text = tr("CONTROLS_PAD")
	_restore.text = tr("CONTROLS_RESTORE")
	_back.text = tr("BACK")
	for group: String in GROUPS:
		_add_title(group)
		for action: String in GROUPS[group]:
			_add_line(action)
	_add_title("CONTROLS_STICK")
	_stick = _add_choice("STICK_WALKS", "HINT_STICK", func(step: int) -> void:
		var at := GameSettings.STICKS.find(Settings.stick)
		Settings.stick = GameSettings.STICKS[posmod(at + step, GameSettings.STICKS.size())])
	_slack = _add_choice("STICK_SLACK", "HINT_SLACK", func(step: int) -> void:
		Settings.stick_slack = posmod(Settings.stick_slack + step, GameSettings.STICK_SLACKS.size()))
	var column := _cells.keys()
	for i in column.size():
		for pad in 2:
			var cell: Button = _cells[column[i]][pad]
			var above: Control = _cells[column[i - 1]][pad] if i > 0 else _back
			var below: Control = _cells[column[i + 1]][pad] if i + 1 < column.size() else _stick
			cell.focus_neighbor_top = cell.get_path_to(above)
			cell.focus_neighbor_bottom = cell.get_path_to(below)
			for side in ["left", "right"]:
				cell.set("focus_neighbor_" + side, cell.get_path_to(_cells[column[i]][1 - pad]))
	_stick.focus_neighbor_top = _stick.get_path_to(_cells[column[-1]][1])
	_stick.focus_neighbor_bottom = _stick.get_path_to(_slack)
	_slack.focus_neighbor_top = _slack.get_path_to(_stick)
	_slack.focus_neighbor_bottom = _slack.get_path_to(_restore)
	_restore.focus_neighbor_top = _restore.get_path_to(_slack)
	_restore.focus_neighbor_bottom = _restore.get_path_to(_back)
	_back.focus_neighbor_top = _back.get_path_to(_restore)
	_back.focus_neighbor_bottom = _back.get_path_to(_cells[column[0]][0])
	_restore.pressed.connect(func() -> void:
		Settings.restore_controls()
		_hint.text = tr("CONTROLS_RESTORED")
		refresh())
	_restore.focus_entered.connect(func() -> void: _hint.text = tr("HINT_CONTROLS_RESTORE"))
	_back.focus_entered.connect(func() -> void: _hint.text = "")
	_back.pressed.connect(close)


func _add_title(key: String) -> void:
	var title := Label.new()
	title.text = tr(key)
	title.theme_type_variation = &"Hint"
	_lines.add_child(title)


## A line whose button goes through a few choices, by accepting it or with left and right.
func _add_choice(key: String, hint: String, change: Callable) -> Button:
	var line := HBoxContainer.new()
	line.add_theme_constant_override("separation", 16)
	var name := Label.new()
	name.text = tr(key)
	name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	name.clip_text = true
	line.add_child(name)
	var button := Button.new()
	button.custom_minimum_size = Vector2(300, 0)
	button.clip_text = true
	button.pressed.connect(func() -> void:
		change.call(1)
		refresh())
	button.gui_input.connect(func(event: InputEvent) -> void:
		var step := Settings.step_of(event, button)
		if step != 0:
			change.call(step)
			Sound.ui("focus")
			refresh())
	button.focus_entered.connect(func() -> void: _hint.text = tr(hint))
	line.add_child(button)
	_lines.add_child(line)
	return button


func _add_line(action: String) -> void:
	var line := HBoxContainer.new()
	line.add_theme_constant_override("separation", 16)
	var name := Label.new()
	name.text = tr("ACTION_" + action.to_upper())
	name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	name.clip_text = true
	line.add_child(name)
	_cells[action] = []
	for pad: bool in [false, true]:
		var cell := Button.new()
		cell.custom_minimum_size = Vector2(300, 0)
		cell.clip_text = true
		cell.pressed.connect(wait_for.bind(action, pad))
		cell.focus_entered.connect(func() -> void: _hint.text = Settings.say("HINT_CONTROLS_CELL"))
		line.add_child(cell)
		_cells[action].append(cell)
	_lines.add_child(line)


func open() -> void:
	visible = true
	_action = ""
	refresh()
	(_cells["ui_accept"][1 if Settings.uses_pad else 0] as Button).grab_focus()


func close() -> void:
	if not visible:
		return
	_action = ""
	visible = false
	Settings.save_settings()
	closed.emit()


func refresh() -> void:
	for action: String in _cells:
		for pad in 2:
			var waits: bool = action == _action and _pad == (pad == 1)
			(_cells[action][pad] as Button).text = tr("CONTROLS_PRESS") if waits else Settings.shown(action, pad == 1)

	_stick.text = tr("STICK_" + Settings.stick.to_upper())
	_slack.text = tr("STICK_SLACK_%d" % Settings.stick_slack)


## Waits for a key (or, with `pad`, a controller's button) for `action`.
func wait_for(action: String, pad: bool) -> void:
	_action = action
	_pad = pad
	_left = WAIT
	_since = Engine.get_process_frames()
	_hint.text = tr("HINT_CONTROLS_WAIT_PAD" if pad else "HINT_CONTROLS_WAIT_KEY")
	refresh()


func shown() -> Dictionary:
	var out := {"waiting": _action, "hint": _hint.text, "stick": _stick.text, "slack": _slack.text}
	for action: String in _cells:
		out[action] = [_cells[action][0].text, _cells[action][1].text]
	return out


func _give_up() -> void:
	_action = ""
	Settings.forget_tilts()
	_hint.text = tr("CONTROLS_GAVE_UP")
	refresh()


func _process(delta: float) -> void:
	if not visible or _action.is_empty():
		return
	_left -= delta
	if _left <= 0.0:
		_give_up()


func _input(event: InputEvent) -> void:
	if not visible:
		return
	if _action.is_empty():
		if event.is_action_pressed("ui_cancel"):
			close()
			get_viewport().set_input_as_handled()
		return
	if event is InputEventMouseMotion:
		return
	get_viewport().set_input_as_handled()  # nothing else happens while it waits
	if Engine.get_process_frames() == _since:  # the press that chose the cell
		return
	if event is InputEventMouseButton and event.pressed or event is InputEventKey and event.pressed \
			and event.keycode == KEY_ESCAPE:
		_give_up()
		return
	if not GameSettings.is_input(event) or _pad == (event is InputEventKey):
		return
	var action := _action
	_action = ""
	Settings.forget_tilts()
	match Settings.assign(action, event):
		"fixed":
			_hint.text = tr("CONTROLS_WALK_FIXED" if _pad and GameSettings._walks(action) else "CONTROLS_FIXED")
			Sound.ui("refuse")
		"trigger":
			_hint.text = tr("CONTROLS_TRIGGER")
			Sound.ui("refuse")
		"taken":
			_hint.text = tr("CONTROLS_TAKEN")
			Sound.ui("refuse")
		_:
			_hint.text = tr("CONTROLS_DONE") % [tr("ACTION_" + action.to_upper()), Settings.shown(action, _pad)]
			Sound.ui("confirm")
	refresh()
