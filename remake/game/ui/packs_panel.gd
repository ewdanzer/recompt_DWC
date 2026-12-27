class_name PacksPanel
extends Control
## The art packs, over the options (docs/desenho-remake-menu-pacotes.md): which are on and which comes first, and a .zip
## installed, from the file dialog or dropped on the window.
## Controller, keyboard and mouse: ui_accept turns a pack on or off, left and right take it up and down the list.

signal closed

const REASONS := {"not_pack": "PACK_NOT_PACK", "broken": "PACK_BROKEN", "large": "PACK_LARGE", "exists": "PACK_EXISTS",
		"disk": "PACK_DISK", "incomplete": "PACK_INCOMPLETE"}

@onready var _lines: VBoxContainer = %Lines
@onready var _hint: Label = %Hint
@onready var _install: Button = %Install
@onready var _folder: Button = %Folder
@onready var _back: Button = %Back
@onready var _dialog: FileDialog = %Dialog

var _packs := ArtPacks.new()
var _buttons: Array[Button] = []  ## one for each of _packs.found
var _thread: Thread  ## installs
var _choosing := false  ## the file dialog is open (the system's own is not `visible`)


func _ready() -> void:
	visible = false
	%Title.text = tr("PACKS_TITLE")
	_install.text = tr("PACKS_INSTALL")
	_folder.text = tr("PACKS_FOLDER")
	_back.text = tr("BACK")
	_dialog.title = tr("PACKS_INSTALL")
	_dialog.filters = PackedStringArray(["*.zip;.zip"])
	_install.pressed.connect(func() -> void:
		_choosing = true
		_dialog.use_native_dialog = not Settings.uses_pad  # the system's may not know a controller
		_dialog.popup_centered_ratio(0.7))
	_dialog.file_selected.connect(func(path: String) -> void:
		_choosing = false
		install(path))
	_dialog.canceled.connect(func() -> void:
		_choosing = false
		if visible:
			_install.grab_focus())
	_folder.pressed.connect(func() -> void:
		DirAccess.make_dir_recursive_absolute(ArtPacks.packs_dir)
		OS.shell_open(ProjectSettings.globalize_path(ArtPacks.packs_dir)))
	_back.pressed.connect(close)
	for pair: Array in [[_install, "HINT_PACKS_INSTALL"], [_folder, "HINT_PACKS_FOLDER"], [_back, "HINT_BACK"]]:
		(pair[0] as Button).focus_entered.connect(func() -> void: _hint.text = tr(pair[1]))
	get_window().files_dropped.connect(func(files: PackedStringArray) -> void:
		if not files.is_empty():
			install(files[0]))


func open() -> void:
	visible = true
	_show(0)


func close() -> void:
	if not visible or busy():
		return
	visible = false
	_choosing = false
	Sound.packs_changed()
	closed.emit()


## On a thread: a large pack takes seconds. Meanwhile the panel only waits.
func install(path: String) -> void:
	if not visible or busy():
		return
	_hint.text = tr("PACK_INSTALLING")
	_thread = Thread.new()
	_thread.start(ArtPacks.install.bind(path))


func busy() -> bool:
	return _thread != null


func _process(_delta: float) -> void:
	if _thread == null or _thread.is_alive():
		return
	var why: String = _thread.wait_to_finish()
	_thread = null
	_show(0)
	if why.is_empty():
		for pack in _packs.found:
			if pack["folder"] == ArtPacks.installed:
				_hint.text = tr("PACK_INSTALLED") % pack["name"]
	else:
		_hint.text = tr(REASONS[why])
		Sound.ui("refuse")


func _notification(what: int) -> void:
	if what == NOTIFICATION_PREDELETE and _thread != null:
		_thread.wait_to_finish()


func shown() -> Dictionary:
	return {"lines": _buttons.map(func(b: Button) -> String: return b.text), "hint": _hint.text}


## Reads the packs again, with the focus on the line `at`. The lines stay when they are as many: new ones would have no
## place yet, and the list would not follow the focus.
func _show(at: int) -> void:
	_packs.scan()
	if _buttons.size() != _packs.found.size():
		_make_lines()
	for i in _buttons.size():
		var pack := _packs.found[i]
		_buttons[i].text = ("✔ " if pack["on"] else "–  ") + _say(pack)
		_buttons[i].modulate.a = 1.0 if pack["on"] else 0.6
	if _buttons.is_empty():
		_install.grab_focus()
		_hint.text = tr("PACKS_NONE")
	else:
		_buttons[at].grab_focus()
		_on_line(at)  # it may have had the focus already


func _make_lines() -> void:
	for row in _lines.get_children():
		_lines.remove_child(row)
		row.queue_free()
	_buttons.clear()
	%Scroll.scroll_vertical = 0
	for i in _packs.found.size():
		_lines.add_child(_row(i))
	for i in _buttons.size():
		var line := _buttons[i]
		line.focus_neighbor_top = line.get_path_to(_buttons[i - 1] if i > 0 else _back)
		line.focus_neighbor_bottom = line.get_path_to(_buttons[i + 1] if i + 1 < _buttons.size() else _install)
	var footer: Array[Button] = [_install, _folder, _back]
	for i in footer.size():
		var button := footer[i]
		button.focus_neighbor_left = button.get_path_to(footer[i - 1])
		button.focus_neighbor_right = button.get_path_to(footer[(i + 1) % footer.size()])
		button.focus_neighbor_top = button.get_path_to(_buttons[-1] if not _buttons.is_empty() else button)
		button.focus_neighbor_bottom = button.get_path_to(_buttons[0] if not _buttons.is_empty() else button)
	var all := _buttons + footer
	for i in all.size():  # Tab stays here: the options are behind
		all[i].focus_previous = all[i].get_path_to(all[i - 1])
		all[i].focus_next = all[i].get_path_to(all[(i + 1) % all.size()])


func _row(i: int) -> Control:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 8)
	var line := Button.new()
	line.alignment = HORIZONTAL_ALIGNMENT_LEFT
	line.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	line.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	line.custom_minimum_size.y = 56
	line.pressed.connect(func() -> void:
		if not busy():
			_done(ArtPacks.set_on(_packs.found[i]["folder"], not _packs.found[i]["on"]), i))
	line.gui_input.connect(func(event: InputEvent) -> void: _move(i, Settings.step_of(event, line)))
	line.focus_entered.connect(_on_line.bind(i))
	row.add_child(line)
	for way: int in [-1, 1]:  # for the mouse; the others have left and right
		var arrow := Button.new()
		arrow.text = "▲" if way < 0 else "▼"
		arrow.focus_mode = Control.FOCUS_NONE
		arrow.custom_minimum_size.x = 78
		arrow.disabled = i + way < 0 or i + way >= _packs.found.size()
		arrow.pressed.connect(_move.bind(i, way))
		row.add_child(arrow)
	_buttons.append(line)
	return row


func _on_line(i: int) -> void:
	var pack := _packs.found[i]
	_hint.text = "%s: %s" % [pack["folder"], pack["error"]] if pack.has("error") else tr("HINT_PACK_LINE")


func _say(pack: Dictionary) -> String:
	if pack.has("error"):
		return tr("PACK_LINE_BROKEN") % pack["folder"]
	return tr("PACK_LINE") % [pack["name"], pack["version"], pack["author"], (pack["species"] as PackedStringArray).size(),
			(pack["music"] as PackedStringArray).size()]


func _move(i: int, way: int) -> void:
	if way != 0 and not busy() and i + way >= 0 and i + way < _packs.found.size():
		_done(ArtPacks.move(_packs.found[i]["folder"], way), i + way)


func _done(kept: bool, at: int) -> void:
	_show(at)
	if not kept:
		_hint.text = tr("PACK_DISK")
		Sound.ui("refuse")


func _input(event: InputEvent) -> void:
	if visible and not _choosing and event.is_action_pressed("ui_cancel"):
		close()
		get_viewport().set_input_as_handled()
