extends RefCounted
## The player's comfort settings (GameSettings, the autoload Settings; docs/desenho-remake-conforto.md): what is kept,
## a strange file, and the controls. The file is this test's own; the autoload is left as it was.

const PATH := "user://test_settings.cfg"


func _fresh(text := "") -> GameSettings:
	if FileAccess.file_exists(PATH):
		DirAccess.remove_absolute(PATH)
	if not text.is_empty():
		var f := FileAccess.open(PATH, FileAccess.WRITE)
		f.store_string(text)
		f.close()
	Settings.settings_path = PATH
	Settings.load_settings()
	return Settings


func _done(ok: bool) -> bool:
	if FileAccess.file_exists(PATH):
		DirAccess.remove_absolute(PATH)
	Settings.settings_path = ""
	Settings.load_settings()
	Settings.uses_pad = false
	return ok


static func key(code: Key) -> InputEventKey:
	var e := InputEventKey.new()
	e.keycode = code
	e.pressed = true
	return e


static func button(index: JoyButton) -> InputEventJoypadButton:
	var e := InputEventJoypadButton.new()
	e.button_index = index
	e.pressed = true
	return e


func test_the_tests_do_not_read_the_players_file() -> bool:
	return Settings.settings_path == "" and GameSettings.default_path() == ""


func test_the_defaults_share_no_key() -> bool:
	var s := _fresh()
	if not s.conflicts().is_empty():
		print(s.conflicts())
	return _done(s.conflicts().is_empty() and s.clock_speed == 1.0 and s.text_size == 0 and not s.safe_colors)


func test_a_key_goes_to_an_action() -> bool:
	var s := _fresh()
	var ok := s.assign("open_shop", key(KEY_B)) == "" and s.shown("open_shop", false) == "B" \
			and s.shown("open_shop", true) == "Start"
	ok = ok and key(KEY_B).is_action("open_shop") and not key(KEY_L).is_action("open_shop")
	ok = ok and s.assign("ui_cancel", key(KEY_BACKSPACE)) == "" and key(KEY_ESCAPE).is_action("ui_cancel")
	ok = ok and s.assign("hunt_left", key(KEY_J)) == "" and key(KEY_LEFT).is_action("hunt_left")
	s.restore_controls()
	return _done(ok and s.shown("open_shop", false) == "L" and not key(KEY_J).is_action("hunt_left"))


func test_a_key_in_use_is_swapped_on_the_same_screen_only() -> bool:
	var s := _fresh()
	var ok := s.assign("open_shop", key(KEY_F)) == ""  # open_match's
	ok = ok and s.shown("open_shop", false) == "F" and s.shown("open_match", false) == "L"
	ok = ok and s.shown("hunt_use", false) == "F"  # another screen
	ok = ok and s.assign("hunt_kit", key(KEY_Q)) == "" and s.shown("hunt_target", false) == "R / E"
	ok = ok and s.assign("ui_accept", button(JOY_BUTTON_B)) == "" and s.shown("ui_cancel", true) == "A" \
			and s.shown("hunt_act", true) == "B / R2"  # going back works in the hunt too
	return _done(ok and s.conflicts().is_empty())


func test_what_walks_and_goes_back_is_fixed() -> bool:
	var s := _fresh()
	var ok := s.assign("open_shop", key(KEY_ESCAPE)) == "fixed" and s.assign("sheet_next", key(KEY_LEFT)) == "fixed" \
			and s.assign("hunt_use", button(JOY_BUTTON_DPAD_UP)) == "fixed" \
			and s.assign("hunt_left", button(JOY_BUTTON_X)) == "fixed"
	ok = ok and s.assign("clock_skip", button(JOY_BUTTON_RIGHT_STICK)) == "" \
			and s.assign("clock_skip", button(JOY_BUTTON_DPAD_UP)) == ""  # the farm does not walk
	return _done(ok and s.conflicts().is_empty())


## Every key on every action, one after the other: never two on a screen, never an action with none.
func test_no_order_of_changes_leaves_an_action_without_a_key() -> bool:
	var s := _fresh()
	var had := {}
	for action: String in GameSettings.ACTIONS:
		had[action] = s.shown(action, true) != "—"
	var ok := true
	for action: String in GameSettings.ACTIONS:
		for code in [KEY_E, KEY_Q, KEY_SPACE, KEY_F, KEY_TAB, KEY_R, KEY_M]:
			s.assign(action, key(code))
		for index in [JOY_BUTTON_A, JOY_BUTTON_B, JOY_BUTTON_Y, JOY_BUTTON_LEFT_SHOULDER]:
			s.assign(action, button(index))
		ok = ok and s.conflicts().is_empty()
	for action: String in GameSettings.ACTIONS:
		ok = ok and s.shown(action, false) != "—" and (s.shown(action, true) != "—" or not had[action])
	return _done(ok)


func test_it_is_kept_beside_the_sound() -> bool:
	var s := _fresh("[sound]\ngeneral=0.4\n")
	s.clock_speed = 4.0
	s.text_size = 2
	s.safe_colors = true
	s.orders = false
	s.assign("open_shop", key(KEY_B))
	s.assign("hunt_act", button(JOY_BUTTON_X))
	s.save_settings()
	var sound := SoundPlayer.new()
	sound.settings_path = PATH
	(Engine.get_main_loop() as SceneTree).root.add_child(sound)
	sound.set_volume("music", 0.5)
	sound.save_settings()
	var ok := is_equal_approx(sound.volume("general"), 0.4)
	sound.free()
	Sound.load_settings()
	s.restore_controls()
	s.load_settings()
	ok = ok and s.clock_speed == 4.0 and s.text_size == 2 and s.safe_colors and not s.orders and s.shown("open_shop", false) == "B" \
			and s.shown("hunt_act", true) == "X" and s.shown("hunt_use", true) != "X"
	return _done(ok)


func test_a_strange_file_is_the_default() -> bool:
	var ok := true
	for text in ["[comfort]\nclock_speed=\"x\"\ntext_size=99\nsafe_colors=3\norders=0\n", "[comfort]\nclock_speed=1e9\ntext_size=-4\n",
			"[controls]\nui_accept_key=[]\nui_accept_pad=[\"b99\", \"a77\", 5]\nui_cancel_pad=\"b1\"\nopen_shop_key=[-1, \"b2\", null]\n",
			"[controls]\nopen_shop_key=[70]\n", "[controls]\nui_cancel_pad=[\"b0\"]\n"]:
		var s := _fresh(text)
		ok = ok and s.orders and s.clock_speed == 1.0 and s.text_size in [0, 2] and s.shown("ui_accept", true) == "A" \
				and s.shown("ui_cancel", true) == "B" and s.shown("open_shop", false) == "L" and s.conflicts().is_empty()
	return _done(ok)


## An action newer than the player's file, whose button the player already uses, takes another: the rest stays.
func test_a_new_action_does_not_undo_the_players_buttons() -> bool:
	var s := _fresh("[controls]\nui_accept_pad=[\"b2\"]\nsheet_next_key=[%d]\nopen_shop_key=[%d]\n" % [KEY_DELETE, KEY_B])
	var ok := s.shown("ui_accept", true) == "X" and s.shown("open_shop", false) == "B" and s.conflicts().is_empty()
	ok = ok and s.shown("pack_remove", true) not in ["X", "—"] and s.shown("pack_remove", false) not in ["Delete", "—"]
	s = _fresh()
	return _done(ok and s.shown("pack_remove", true) == "X" and s.shown("pack_remove", false) == "Delete")


func test_the_hints_name_the_button_of_now() -> bool:
	var s := _fresh()
	var locale := TranslationServer.get_locale()
	TranslationServer.set_locale("en")
	var ok := s.say("HINT_KIT") == "Enter: put in or take out of the kit. Esc: back."
	s._input(button(JOY_BUTTON_X))
	ok = ok and s.say("HINT_KIT") == "A: put in or take out of the kit. B: back."
	s.assign("ui_accept", button(JOY_BUTTON_X))
	ok = ok and s.say("HINT_KIT") == "X: put in or take out of the kit. B: back."
	s._input(key(KEY_A))
	ok = ok and s.say("HINT_KIT").begins_with("Enter:")
	TranslationServer.set_locale(locale)
	return _done(ok)


static func trigger(axis: JoyAxis) -> InputEventJoypadMotion:
	var e := InputEventJoypadMotion.new()
	e.axis = axis
	e.axis_value = 1.0
	return e


## A trigger says "pressed" again at every bit it moves: only what the hunt reads as held may have it.
func test_a_trigger_only_goes_to_what_is_held() -> bool:
	var s := _fresh()
	var ok := true
	for action: String in GameSettings.ACTIONS:
		var held: bool = action in ["hunt_act", "hunt_target", "hunt_use", "hunt_kit"]
		ok = ok and s.assign(action, trigger(JOY_AXIS_TRIGGER_LEFT)) == ("" if held else "trigger")
	s.restore_controls()
	ok = ok and s.assign("hunt_act", trigger(JOY_AXIS_TRIGGER_RIGHT)) == ""
	s.assign("hunt_act", button(JOY_BUTTON_B))  # ui_cancel's: it must not get the trigger in exchange
	ok = ok and not s.shown("ui_cancel", true).contains("R2") and s.shown("ui_cancel", true) != "—"
	_fresh("[controls]\nui_cancel_pad=[\"a5\"]\n")
	ok = ok and s.shown("ui_cancel", true) == "B"
	return _done(ok)


func test_confirm_never_shares_a_button_in_a_battle() -> bool:
	var s := _fresh()
	var ok := s.assign("battle_speed", button(JOY_BUTTON_A)) == "" and s.shown("ui_accept", true) != "A"
	return _done(ok and s.conflicts().is_empty())


func test_the_language_is_kept_only_when_chosen() -> bool:
	var before := Settings.settings_path
	var locale := TranslationServer.get_locale()
	var path := "user://test_settings_language.cfg"
	DirAccess.remove_absolute(path)
	Settings.settings_path = path
	TranslationServer.set_locale("pt")
	Settings.load_settings()
	Settings.text_size = 1
	Settings.save_settings()
	var ok := Settings.language == "" and TranslationServer.get_locale() == "pt" \
			and not FileAccess.get_file_as_string(path).contains("language")
	Settings.language = "en"
	Settings.save_settings()
	TranslationServer.set_locale("pt")
	Settings.load_settings()
	ok = ok and Settings.language == "en" and TranslationServer.get_locale() == "en"
	var file := ConfigFile.new()
	file.set_value("comfort", "language", "xx")
	file.save(path)
	Settings.load_settings()
	ok = ok and Settings.language == ""
	DirAccess.remove_absolute(path)
	Settings.settings_path = before
	Settings.load_settings()
	TranslationServer.set_locale(locale)
	return ok


## A hint already on the screen names the other device's button as soon as that one is used.
func test_an_open_hint_follows_the_device() -> bool:
	var was := Settings.uses_pad
	Settings.uses_pad = false
	var label := Label.new()
	label.text = Settings.say("HINT_SHOP")
	label.tooltip_text = label.text
	(Engine.get_main_loop() as SceneTree).root.add_child(label)
	var keys := label.text
	Settings.uses_pad = true
	var ok := label.text != keys and label.text == Settings.say("HINT_SHOP") and label.tooltip_text == label.text
	Settings.uses_pad = false
	ok = ok and label.text == keys
	label.free()
	Settings.uses_pad = was
	return ok


static func stick(axis: JoyAxis, way: float) -> InputEventJoypadMotion:
	var e := InputEventJoypadMotion.new()
	e.axis = axis
	e.axis_value = way
	return e


## Which stick walks, on a hunt and in the menus; the directional always does.
func test_the_stick_that_walks() -> bool:
	var s := _fresh()
	var ok := true
	for step: Array in [["left", true, false], ["right", false, true], ["both", true, true], ["strange", true, false]]:
		s.stick = step[0]
		for prefix: String in ["hunt_", "ui_"]:
			for way: Array in [["left", 0, -1.0], ["right", 0, 1.0], ["up", 1, -1.0], ["down", 1, 1.0]]:
				var action: String = prefix + way[0]
				ok = ok and stick(way[1], way[2]).is_action(action, true) == step[1] \
						and stick(way[1] + 2, way[2]).is_action(action, true) == step[2]
			ok = ok and button(JOY_BUTTON_DPAD_LEFT).is_action(prefix + "left")
	s.stick = "right"
	ok = ok and s.shown("hunt_left", true) == tr("KEY_NAME_STICK_RIGHT") + " / ←"
	s.stick = "both"
	ok = ok and s.shown("hunt_left", true) == tr("KEY_NAME_STICKS") + " / ←"
	return _done(ok and s.conflicts().is_empty())


func test_the_sticks_slack() -> bool:
	var s := _fresh()
	var ok := is_equal_approx(InputMap.action_get_deadzone("hunt_left"), 0.2)
	s.stick_slack = 2
	ok = ok and is_equal_approx(InputMap.action_get_deadzone("hunt_left"), 0.5) \
			and is_equal_approx(InputMap.action_get_deadzone("ui_left"), 0.5)
	s.stick_slack = 9
	return _done(ok and s.stick_slack == 2)


func test_the_stick_is_kept_and_restored() -> bool:
	var s := _fresh()
	s.stick = "right"
	s.stick_slack = 1
	s.save_settings()
	var text := FileAccess.get_file_as_string(PATH)
	s.restore_controls()
	var ok := s.stick == "left" and s.stick_slack == 0 and stick(JOY_AXIS_LEFT_X, -1.0).is_action("ui_left", true)
	s.load_settings()
	ok = ok and s.stick == "right" and s.stick_slack == 1 and not "hunt_left_pad" in text \
			and stick(JOY_AXIS_RIGHT_X, -1.0).is_action("hunt_left", true) \
			and not stick(JOY_AXIS_LEFT_X, -1.0).is_action("hunt_left", true)
	for strange in ["stick=3\nstick_slack=\"x\"", "stick=\"middle\"\nstick_slack=-4"]:
		s = _fresh("[controls]\n" + strange + "\n")
		ok = ok and s.stick == "left" and s.stick_slack == 0
	return _done(ok)


## A worn stick at rest, off its centre, is forgotten when it no longer walks.
func test_a_stick_switched_off_does_not_push() -> bool:
	var s := _fresh()
	s.stick_slack = 1
	Input.parse_input_event(stick(JOY_AXIS_LEFT_X, -0.3))
	Input.flush_buffered_events()
	s.stick = "right"
	s.stick_slack = 0
	var ok := Input.get_vector("hunt_left", "hunt_right", "hunt_up", "hunt_down") == Vector2.ZERO
	Input.parse_input_event(stick(JOY_AXIS_LEFT_X, 0.0))
	Input.flush_buffered_events()
	return _done(ok)
