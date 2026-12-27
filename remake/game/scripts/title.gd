class_name Title
extends Control
## The title screen, the main scene: the project's name, Continue (with the save's day and time), New game and Quit,
## and a line about what happened to the save (docs/desenho-remake-especies-save.md, "Tela de título").
## Controller, keyboard and mouse: up and down walk the buttons (each shows a hint), ui_accept presses one. New game
## over a save asks first, and keeps that save as the backup. In the browser there is no Quit. Options opens over it.
## User argument: --save-dir DIR (the save's folder instead of user://save, for the tests).

## Emitted when Continue or New game leads to the farm (before the scene changes).
signal farm_requested

const FARM := "res://scenes/farm.tscn"

## The save's folder: farm.json, farm.bak.json and the copies set aside.
static var save_dir := "user://save"
## In the browser (OS.has_feature("web")): no Quit. The tests set it.
static var web := false

## False in the tests: the title then only touches the save, and does not open the farm.
var open_farm := true
## FarmCore.peek's answer for save_dir.
var summary := {}

@onready var _name: Label = %Name
@onready var _warning: Label = %Warning
@onready var _continue: Button = %Continue
@onready var _new_game: Button = %NewGame
@onready var _options_button: Button = %OptionsButton
@onready var _options: OptionsMenu = %Options
@onready var _quit: Button = %Quit
@onready var _hint: Label = %Hint
@onready var _confirm: ConfirmationDialog = %Confirm


func _ready() -> void:
	var args := OS.get_cmdline_user_args()
	var at := args.find("--save-dir")
	if at >= 0 and at + 1 < args.size():
		save_dir = args[at + 1]
	if OS.has_feature("web"):
		web = true
	_name.text = String(ProjectSettings.get_setting("application/config/name", ""))
	_new_game.text = tr("TITLE_NEW_GAME")
	_options_button.text = tr("TITLE_OPTIONS")
	_quit.text = tr("TITLE_QUIT")
	for pair in [[_continue, "HINT_CONTINUE"], [_new_game, "HINT_NEW_GAME"],
			[_options_button, "HINT_OPTIONS"], [_quit, "HINT_QUIT"]]:
		var hint: String = pair[1]
		pair[0].focus_entered.connect(func() -> void: _hint.text = tr(hint))
	_continue.pressed.connect(_open_farm)
	_new_game.pressed.connect(_on_new_game)
	_options_button.pressed.connect(_options.open)
	_options.closed.connect(func() -> void: _options_button.grab_focus())
	_quit.pressed.connect(func() -> void: get_tree().quit())
	_confirm.dialog_text = tr("TITLE_CONFIRM")
	_confirm.ok_button_text = tr("TITLE_CONFIRM_OK")
	_confirm.cancel_button_text = tr("TITLE_CONFIRM_CANCEL")
	_confirm.confirmed.connect(_on_confirmed)
	_confirm.canceled.connect(func() -> void: _new_game.grab_focus())
	refresh()
	Sound.prepare()
	Sound.music("SEQ_N_01")


## Reads the save again (peek: nothing is copied or changed) and lays the screen out for it.
func refresh() -> void:
	var core := FarmCore.new()
	summary = core.peek(save_dir)
	core.free()
	_continue.visible = has_save()
	if has_save():
		var minute := int(summary.get("minute_of_day", 0))
		_continue.text = tr("TITLE_CONTINUE") % [int(summary.get("day", 1)), minute / 60, minute % 60]
	_quit.visible = not web
	var warning := warning_text(summary)
	_warning.text = warning
	_warning.visible = not warning.is_empty()
	# Up and down walk the shown buttons round.
	var shown: Array[Button] = []
	for button: Button in [_continue, _new_game, _options_button, _quit]:
		if button.visible:
			shown.append(button)
	for i in shown.size():
		shown[i].focus_neighbor_top = shown[i].get_path_to(shown[i - 1])
		shown[i].focus_neighbor_bottom = shown[i].get_path_to(shown[(i + 1) % shown.size()])
	(_continue if has_save() else _new_game).grab_focus()


## True when there is a save to go back to (the main one, migrated or edited, or the backup).
func has_save() -> bool:
	return String(summary.get("outcome", "new_game")) not in ["new_game", "both_broken"]


## The line about the save for a FarmCore.start or peek answer; "" when there is nothing to say.
static func warning_text(answer: Dictionary) -> String:
	match String(answer.get("outcome", "")):
		"restored_backup":
			var minute := int(answer.get("minute_of_day", 0))
			return TranslationServer.translate("SAVE_RESTORED") % [int(answer.get("day", 1)), minute / 60, minute % 60]
		"loaded_edited":
			return TranslationServer.translate("SAVE_EDITED")
		"both_broken":
			return TranslationServer.translate("SAVE_BROKEN")
	return ""


func _on_new_game() -> void:
	if not has_save():
		_open_farm()  # nothing to keep (a broken save is set aside by the farm's start)
		return
	_confirm.popup_centered()
	_confirm.get_cancel_button().grab_focus()


## New game over a save: the save becomes the backup, the new game's farm is saved, and the farm loads it.
func _on_confirmed() -> void:
	var core := FarmCore.new()
	core.start_new_game(save_dir)
	core.free()
	_open_farm()


func _open_farm() -> void:
	farm_requested.emit()
	if not open_farm:
		return
	var farm: Node = load(FARM).instantiate()
	farm.save_dir = save_dir
	farm.shown_warning = _warning.text if _warning.visible else ""
	var tree := get_tree()
	tree.root.add_child(farm)
	tree.current_scene = farm
	queue_free()
