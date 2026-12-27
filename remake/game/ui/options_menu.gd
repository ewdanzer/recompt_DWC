class_name OptionsMenu
extends Control
## The options, over the title (docs/desenho-remake-som.md): the volumes, the mute and, when there is no sound, why.
## Controller, keyboard and mouse: up and down walk the lines, left and right change a volume, ui_accept turns the mute;
## ui_cancel or Back closes, and what changed is kept.

signal closed

const PROBLEMS := {"loading": "SOUND_LOADING", "no_rom": "SOUND_NO_ROM", "failed": "SOUND_FAILED",
		"damaged": "SOUND_DAMAGED", "no_output": "SOUND_NO_OUTPUT"}

@onready var _problem: Label = %Problem
@onready var _hint: Label = %Hint
@onready var _mute: CheckButton = %Mute
@onready var _back: Button = %Back
@onready var _sliders := {"general": %General, "music": %Music, "effects": %Effects}
@onready var _labels := {"general": %GeneralLabel, "music": %MusicLabel, "effects": %EffectsLabel}
@onready var _values := {"general": %GeneralValue, "music": %MusicValue, "effects": %EffectsValue}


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
	_mute.focus_entered.connect(func() -> void: _hint.text = tr("HINT_MUTE"))
	_back.pressed.connect(close)
	_back.focus_entered.connect(func() -> void: _hint.text = tr("HINT_BACK"))
	ring.append_array([_mute, _back])
	for i in ring.size():
		ring[i].focus_neighbor_top = ring[i].get_path_to(ring[i - 1])
		ring[i].focus_neighbor_bottom = ring[i].get_path_to(ring[(i + 1) % ring.size()])


## The line in focus, by an arrow and its colour: a slider alone hardly shows it.
func _mark(bus: String, on: bool) -> void:
	var label: Label = _labels[bus]
	label.text = ("▶ " if on else "") + tr("OPTIONS_" + bus.to_upper())
	if on:
		label.add_theme_color_override("font_color", Color(1.0, 0.82, 0.35))
	else:
		label.remove_theme_color_override("font_color")


func open() -> void:
	visible = true
	refresh()
	(_sliders["general"] as Control).grab_focus()


func close() -> void:
	if not visible:
		return
	visible = false
	Sound.save_settings()
	closed.emit()


## Writes what Sound has now: M mutes over this screen too, and the sounds may become ready meanwhile.
func refresh() -> void:
	for bus: String in _sliders:
		(_sliders[bus] as HSlider).set_value_no_signal(roundf(Sound.volume(bus) * 100.0))
		(_values[bus] as Label).text = "%d %%" % roundi(Sound.volume(bus) * 100.0)
	_mute.set_pressed_no_signal(Sound.muted)
	_problem.text = tr(PROBLEMS[Sound.problem]) if PROBLEMS.has(Sound.problem) else ""
	_problem.visible = not _problem.text.is_empty()


## The texts on the screen: what the player reads.
func shown() -> Dictionary:
	return {"values": _values.values().map(func(l: Label) -> String: return l.text), "muted": _mute.button_pressed,
		"problem": _problem.text, "hint": _hint.text}


func _on_volume(value: float, bus: String) -> void:
	Sound.set_volume(bus, value / 100.0)
	Sound.ui("focus")  # how loud it is now
	refresh()


func _process(_delta: float) -> void:
	if visible:
		refresh()


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		close()
		get_viewport().set_input_as_handled()
