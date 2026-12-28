class_name PacksPanel
extends Control
## The art packs, over the options (docs/desenho-remake-menu-pacotes.md): which are on and which comes first, and a .zip
## installed, from the file dialog or dropped on the window.
## Controller, keyboard and mouse: ui_accept turns a pack on or off, left and right take it up and down the list,
## pack_remove twice sends it to the system's trash. Below the list, pictures of the pack in focus.

signal closed

const PICTURES := 6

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
var _reader: Thread  ## reads the pictures `_on_thread`
var _on_thread: Reading
var _reading: Reading  ## the pictures of the pack in focus; null without one
var _asked_at := 0  ## when, in ms
var drawn := ""  ## the folder of the pack whose pictures are shown
var _asked := -1:  ## the line of the pack that a second Delete removes
	set(line):
		_asked = line
		_asked_at = Time.get_ticks_msec()
		_hint.modulate = Color.WHITE if line < 0 else Color(1.0, 0.8, 0.35)  # a question, not a hint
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
	_want({}, true)  # its files may have changed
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
	_asked = -1
	_hint.text = tr("PACK_INSTALLING")
	_thread = Thread.new()
	_thread.start(ArtPacks.install.bind(path))


func busy() -> bool:
	return _thread != null


func _process(_delta: float) -> void:
	_read_pictures()
	if _thread == null or _thread.is_alive():
		return
	var why: String = _thread.wait_to_finish()
	_thread = null
	_want({}, true)
	_show(0)
	if why.is_empty():
		for pack in _packs.found:
			if pack["folder"] == ArtPacks.installed:
				_hint.text = tr("PACK_INSTALLED") % pack["name"]
	else:
		_hint.text = tr(REASONS[why])
		Sound.ui("refuse")


func _notification(what: int) -> void:
	if what == NOTIFICATION_PREDELETE:
		if _reading != null:
			_reading.left = true
		for thread: Thread in [_thread, _reader]:
			if thread != null:
				thread.wait_to_finish()


## The pictures of one pack, to be read on the thread, which only looks at `left`.
class Reading extends RefCounted:
	var pack: Dictionary
	var begun := false
	var left := false  ## nobody waits for it any more

	func read() -> Array[Image]:
		return ArtPacks.pictures(pack, PICTURES, func() -> bool: return not left)


## The pictures of `pack` ({}: none) are wanted from now on. `again`: even if it is the one there, for its files may be others.
func _want(pack: Dictionary, again := false) -> void:
	if _reading != null and not again and _reading.pack.get("folder", "") == pack.get("folder", ""):
		return
	if _reading != null:
		_reading.left = true
	_reading = null
	drawn = ""
	_clear_pictures()
	if not pack.is_empty():
		_reading = Reading.new()
		_reading.pack = pack


## On a thread, for a large one takes a second; one pack at a time.
func _read_pictures() -> void:
	if _reader != null:
		if _reader.is_alive():
			return
		var images: Array[Image] = _reader.wait_to_finish()
		_reader = null
		if not _on_thread.left:
			_draw_pictures(images)
	if _reading != null and not _reading.begun:
		_reading.begun = true
		_on_thread = _reading
		_reader = Thread.new()
		_reader.start(_reading.read)


func _draw_pictures(images: Array[Image]) -> void:
	drawn = _on_thread.pack["folder"]
	for image in images:
		var picture := TextureRect.new()
		picture.texture = ImageTexture.create_from_image(image)
		picture.custom_minimum_size = Vector2(96, 96)
		picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		picture.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		%Pictures.add_child(picture)


func _clear_pictures() -> void:
	for picture in %Pictures.get_children():
		%Pictures.remove_child(picture)
		picture.queue_free()


func pictures() -> Array:
	return %Pictures.get_children().map(func(p: TextureRect) -> Texture2D: return p.texture)


func shown() -> Dictionary:
	return {"lines": _buttons.map(func(b: Button) -> String: return b.text), "hint": _hint.text}


## Reads the packs again, with the focus on the line `at`, or the last one. The lines stay when they are as many: new ones would have no
## place yet, and the list would not follow the focus.
func _show(at: int) -> void:
	_packs.scan()
	_asked = -1
	if _buttons.size() != _packs.found.size():
		_make_lines()
		_follow_focus()
	for i in _buttons.size():
		var pack := _packs.found[i]
		_buttons[i].text = ("✔ " if pack["on"] else "–  ") + _say(pack)
		_buttons[i].modulate.a = 1.0 if pack["on"] else 0.6
	if _buttons.is_empty():
		_want({})
		_install.grab_focus()
		_hint.text = tr("PACKS_NONE")
	else:
		at = mini(at, _buttons.size() - 1)  # a folder may have gone by itself
		_buttons[at].grab_focus()
		_on_line(at)  # it may have had the focus already


## Lines just made have no place until the next frames.
func _follow_focus() -> void:
	for i in 2:
		await get_tree().process_frame
	var line := get_viewport().gui_get_focus_owner()
	if line in _buttons:
		%Scroll.ensure_control_visible(line)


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
	line.gui_input.connect(func(event: InputEvent) -> void:
		if event.is_action_pressed("pack_remove"):
			line.accept_event()
			_remove(i)
		else:
			_move(i, Settings.step_of(event, line)))
	line.focus_exited.connect(func() -> void: _asked = -1)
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
	var cross := Button.new()
	cross.text = "✕"
	cross.focus_mode = Control.FOCUS_NONE
	cross.custom_minimum_size.x = 78
	cross.pressed.connect(func() -> void:
		line.grab_focus()
		if _asked != i or Time.get_ticks_msec() - _asked_at > 400:  # not a double click
			_remove(i))
	row.add_child(cross)
	_buttons.append(line)
	return row


func _on_line(i: int) -> void:
	var pack := _packs.found[i]
	_asked = -1
	_want(pack)
	_hint.text = "%s: %s" % [pack["folder"], pack["error"]] if pack.has("error") else Settings.say("HINT_PACK_LINE")


func _say(pack: Dictionary) -> String:
	if pack.has("error"):
		return tr("PACK_LINE_BROKEN") % pack["folder"]
	return tr("PACK_LINE") % [pack["name"], pack["version"], pack["author"], (pack["species"] as PackedStringArray).size(),
			(pack["music"] as PackedStringArray).size(), (pack["fusions"] as Array).size()]


func _move(i: int, way: int) -> void:
	if way != 0 and not busy() and i + way >= 0 and i + way < _packs.found.size():
		_done(ArtPacks.move(_packs.found[i]["folder"], way), i + way)


## Asks, and the second time does it.
func _remove(i: int) -> void:
	if busy():
		return
	var pack := _packs.found[i]
	var name: String = pack.get("name", pack["folder"])
	if _asked != i:
		_asked = i
		_hint.text = tr("PACK_REMOVE") % name
		return
	var gone := ArtPacks.remove(pack["folder"])
	_show(i)
	if not gone and _packs.found.any(func(p: Dictionary) -> bool: return p["folder"] == pack["folder"]):
		_hint.text = tr("PACK_NOT_REMOVED")
		Sound.ui("refuse")
	elif gone and not _buttons.is_empty():
		_hint.text = tr("PACK_REMOVED") % name


func _done(kept: bool, at: int) -> void:
	_show(at)
	if not kept:
		_hint.text = tr("PACK_DISK")
		Sound.ui("refuse")


func _input(event: InputEvent) -> void:
	if visible and not _choosing and event.is_action_pressed("ui_cancel"):
		if _asked >= 0:
			_on_line(_asked)
		else:
			close()
		get_viewport().set_input_as_handled()
