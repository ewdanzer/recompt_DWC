class_name WriteField
extends LineEdit
## A field to write in, among a menu's buttons: with the focus alone it does not write yet. Confirm begins, and so does a
## letter, which it then takes. Its grab_focus begins too, so no hover for it.
## The menu's _input asks `writes` before it takes Cancel.


func _ready() -> void:
	gui_input.connect(_on_input)


func _on_input(event: InputEvent) -> void:
	if is_editing() or not event.is_pressed():
		return
	if event.is_action("ui_accept") and not event.is_echo():  # not the Enter, still held, that ended it
		edit()
		accept_event()
	elif event is InputEventKey and event.unicode >= 32 and not (event.ctrl_pressed or event.alt_pressed or event.meta_pressed):
		edit()


## `now` in the field, with the caret after it.
func put(now: String) -> void:
	text = now
	caret_column = text.length()


## A key that is Cancel (the player may choose it) and also writes: in the field it writes, and with Ctrl it
## copies or pastes as in any other (LineEdit itself would stop writing). True when it is the field's.
func writes(event: InputEvent) -> bool:
	if not (event is InputEventKey and event.pressed and is_editing() and event.is_action("ui_cancel")) \
			or event.keycode == KEY_ESCAPE:
		return false
	if event.is_command_or_control_pressed():
		var does := {KEY_C: MENU_COPY, KEY_X: MENU_CUT, KEY_V: MENU_PASTE, KEY_A: MENU_SELECT_ALL, KEY_Z: MENU_UNDO}
		if does.has(event.keycode):
			menu_option(does[event.keycode])
	elif event.keycode == KEY_BACKSPACE:
		if has_selection():
			delete_text(get_selection_from_column(), get_selection_to_column())
			deselect()
		else:
			delete_char_at_caret()
	elif event.unicode >= 32 and event.unicode != 127:
		insert_text_at_caret(char(event.unicode))
	else:
		return false
	return true
