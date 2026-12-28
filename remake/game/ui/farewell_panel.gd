class_name FarewellPanel
extends Control
## The question before a Digimon leaves the farm for good (docs/desenho-remake-fazenda.md, "Despedir-se"), over the
## sheet. It opens on Stay, so a button pressed twice loses nobody; ui_cancel stays too.

signal closed
signal left(index: int, digimon_name: String)  ## it went: its place in the farm before that

@onready var _title: Label = %Title
@onready var _text: Label = %Text
@onready var _go: Button = %Go
@onready var _stay: Button = %Stay

var _core: FarmCore
var _digimon := 0
var _digimon_name := ""  ## kept: when it goes, the sheet behind already shows another


func _ready() -> void:
	visible = false
	_stay.pressed.connect(close)
	_go.pressed.connect(_let_go)
	for button: Button in [_go, _stay]:
		var other := _stay if button == _go else _go
		for side in ["left", "right"]:
			button.set("focus_neighbor_" + side, button.get_path_to(other))
		for side in ["top", "bottom"]:
			button.set("focus_neighbor_" + side, button.get_path_to(button))


func open(core: FarmCore, digimon_index: int, name: String) -> void:
	_core = core
	_digimon = digimon_index
	_digimon_name = name
	_title.text = tr("FAREWELL_TITLE") % name
	_text.text = tr("FAREWELL_TEXT") % name
	_go.text = tr("FAREWELL")
	_stay.text = tr("FAREWELL_STAY")
	visible = true
	_stay.grab_focus()


func shown() -> Dictionary:
	return {"title": _title.text, "text": _text.text, "go": _go.text, "stay": _stay.text,
		"stay_focused": _stay.has_focus()}


func close() -> void:
	if not visible:
		return
	visible = false
	closed.emit()


func _let_go() -> void:
	if not String(_core.let_go(_digimon)).is_empty():  # the farm changed under the question: the sheet says why
		Sound.ui("refuse")
		close()
		return
	visible = false
	left.emit(_digimon, _digimon_name)


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		close()
		get_viewport().set_input_as_handled()
