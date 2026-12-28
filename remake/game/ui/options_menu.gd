class_name OptionsMenu
extends Control
## The options, over the title or the farm (docs/desenho-remake-som.md, docs/desenho-remake-conforto.md): the volumes,
## the mute and, when there is no sound, why; the size of the text, the safe colours, the orders in a battle, the controls' page; and, on the
## farm, the way back to the title.
## Controller, keyboard and mouse: up and down walk the lines, left and right change a volume or the text, ui_accept
## turns what turns;
## ui_cancel or Back closes, and what changed is kept.

signal closed
## The player chose to go to the title (farm.gd saves first).
signal leave_asked
## Another language: who opened this writes its texts again.
signal language_changed

const PROBLEMS := {"loading": "SOUND_LOADING", "no_rom": "SOUND_NO_ROM", "failed": "SOUND_FAILED",
		"damaged": "SOUND_DAMAGED", "no_output": "SOUND_NO_OUTPUT"}

@onready var _problem: Label = %Problem
@onready var _hint: Label = %Hint
@onready var _mute: CheckButton = %Mute
@onready var _back: Button = %Back
@onready var _text: Button = %TextSize
@onready var _colors: CheckButton = %Colors
@onready var _orders: CheckButton = %Orders
@onready var _language: Button = %Language
@onready var _controls_button: Button = %ControlsButton
@onready var _controls: ControlsMenu = %Controls
@onready var _packs_button: Button = %PacksButton
@onready var _packs: PacksPanel = %Packs
@onready var _leave: Button = %Leave
@onready var _sliders := {"general": %General, "music": %Music, "effects": %Effects}
@onready var _labels := {"general": %GeneralLabel, "music": %MusicLabel, "effects": %EffectsLabel}
@onready var _values := {"general": %GeneralValue, "music": %MusicValue, "effects": %EffectsValue}


var _core: FarmCore  ## the farm behind it; null over the title
var _was_paused := false
var _ring: Array[Control] = []  ## the lines, from top to bottom


func _ready() -> void:
	visible = false
	%Title.text = tr("OPTIONS_TITLE")
	_mute.text = tr("OPTIONS_MUTE")
	_back.text = tr("BACK")
	var ring: Array[Control] = []
	for bus: String in _sliders:
		var slider: HSlider = _sliders[bus]
		slider.value_changed.connect(_on_volume.bind(bus))
		slider.focus_entered.connect(func() -> void:
			_hint.text = tr("HINT_VOLUME")
			_mark(bus, true))
		slider.focus_exited.connect(_mark.bind(bus, false))
		_mark(bus, false)
		ring.append(slider)
	_mute.toggled.connect(func(on: bool) -> void: Sound.muted = on)
	_mute.focus_entered.connect(func() -> void: _hint.text = Settings.say("HINT_MUTE"))
	_back.pressed.connect(close)
	_back.focus_entered.connect(func() -> void: _hint.text = tr("HINT_BACK"))
	_text.pressed.connect(_step_text.bind(1, true))
	_text.gui_input.connect(_on_text_input)
	_language.pressed.connect(_next_language)
	_colors.text = tr("OPTIONS_COLORS")
	_colors.toggled.connect(func(on: bool) -> void: Settings.safe_colors = on)
	_orders.text = tr("OPTIONS_ORDERS")
	_orders.toggled.connect(func(on: bool) -> void: Settings.orders = on)
	_controls_button.text = tr("OPTIONS_CONTROLS")
	_controls_button.pressed.connect(_controls.open)
	_controls.closed.connect(func() -> void: _controls_button.grab_focus())
	_packs_button.text = tr("OPTIONS_PACKS")
	_packs_button.pressed.connect(_packs.open)
	_packs.closed.connect(func() -> void: _packs_button.grab_focus())
	MenuFocus.cover($Panel, [_controls, _packs])
	_leave.text = tr("OPTIONS_LEAVE")
	_leave.pressed.connect(_on_leave)
	for pair: Array in [[_text, "HINT_TEXT"], [_colors, "HINT_COLORS"], [_orders, "HINT_NO_ORDERS"], [_language, "HINT_LANGUAGE"], [_controls_button, "HINT_CONTROLS"],
			[_packs_button, "HINT_PACKS"],
			[_leave, "HINT_LEAVE"]]:
		(pair[0] as Control).focus_entered.connect(func() -> void: _hint.text = tr(pair[1]))
	ring.append_array([_mute, _text, _colors, _orders, _language, _controls_button, _packs_button, _leave, _back])
	_ring = ring


## The line in focus, by an arrow and its colour: a slider alone hardly shows it.
func _mark(bus: String, on: bool) -> void:
	var label: Label = _labels[bus]
	label.text = ("▶ " if on else "") + tr("OPTIONS_" + bus.to_upper())
	if on:
		label.add_theme_color_override("font_color", Color(1.0, 0.82, 0.35))
	else:
		label.remove_theme_color_override("font_color")


func open(on_language := false) -> void:
	visible = true
	_leave.visible = _core != null
	_language.visible = _core == null  # the farm's screens are already written
	_packs_button.visible = _core == null  # and its Digimon already drawn
	var walked := _ring.filter(func(c: Control) -> bool: return c.visible)
	for i in walked.size():
		walked[i].focus_neighbor_top = walked[i].get_path_to(walked[i - 1])
		walked[i].focus_neighbor_bottom = walked[i].get_path_to(walked[(i + 1) % walked.size()])
	refresh()
	(_language if on_language else _sliders["general"] as Control).grab_focus()


## Over `core`'s farm: its clock waits until close.
func open_over(core: FarmCore) -> void:
	_core = core
	_was_paused = core.paused
	core.paused = true
	open()


func close() -> void:
	if not visible:
		return
	visible = false
	if _core != null:
		_core.paused = _was_paused
	Sound.save_settings()
	Settings.save_settings()
	closed.emit()


## Writes what Sound has now: M mutes over this screen too, and the sounds may become ready meanwhile.
func refresh() -> void:
	for bus: String in _sliders:
		(_sliders[bus] as HSlider).set_value_no_signal(roundf(Sound.volume(bus) * 100.0))
		(_values[bus] as Label).text = "%d %%" % roundi(Sound.volume(bus) * 100.0)
	_mute.set_pressed_no_signal(Sound.muted)
	_text.text = "%s: %s" % [tr("OPTIONS_TEXT"), tr("TEXT_SIZE_%d" % Settings.text_size)]
	_colors.set_pressed_no_signal(Settings.safe_colors)
	_orders.set_pressed_no_signal(Settings.orders)
	_language.text = "%s: %s" % [tr("OPTIONS_LANGUAGE"), tr("LANGUAGE_NAME")]
	_problem.text = tr(PROBLEMS[Sound.problem]) if PROBLEMS.has(Sound.problem) else ""
	_problem.visible = not _problem.text.is_empty()


## The texts on the screen: what the player reads.
func shown() -> Dictionary:
	return {"values": _values.values().map(func(l: Label) -> String: return l.text), "muted": _mute.button_pressed,
		"text": _text.text, "colors": _colors.button_pressed, "orders": _orders.button_pressed, "language": _language.text, "leave": _leave.visible, "problem": _problem.text, "hint": _hint.text}


func _on_volume(value: float, bus: String) -> void:
	Sound.set_volume(bus, value / 100.0)
	Sound.ui("focus")  # how loud it is now
	refresh()


## The next size (`around`: from the last to the first), or the one before.
func _step_text(step: int, around := false) -> void:
	var sizes := GameSettings.TEXT_SCALES.size()
	Settings.text_size = posmod(Settings.text_size + step, sizes) if around else Settings.text_size + step
	refresh()


func _on_text_input(event: InputEvent) -> void:
	var step := Settings.step_of(event, _text)
	if step != 0:
		_step_text(step)
		Sound.ui("focus")


func _next_language() -> void:
	var now := 1 if TranslationServer.get_locale().begins_with("pt") else 0
	Settings.language = GameSettings.LANGUAGES[1 - now]
	Settings.save_settings()
	Sound.save_settings()
	language_changed.emit()


func _on_leave() -> void:
	close()
	leave_asked.emit()


func _process(_delta: float) -> void:
	if visible:
		refresh()


func _input(event: InputEvent) -> void:
	if visible and not _controls.visible and not _packs.visible and event.is_action_pressed("ui_cancel"):
		close()
		get_viewport().set_input_as_handled()
