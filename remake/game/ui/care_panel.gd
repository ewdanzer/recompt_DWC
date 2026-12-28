class_name CarePanel
extends Control
## What cures and pleases the Digimon, over the sheet (docs/desenho-remake-cuidado-completo.md, "Tela"): bandage,
## medicine, protein and petting. Each line has the button with what is left and, beside it, what it does or why it
## cannot be done now. Controller, keyboard and mouse: up and down walk the buttons and Back; ui_cancel closes.

signal closed

const KINDS := ["bandage", "medicine", "protein", "pet"]
const NOT_NEEDED := {"bandage": "REFUSAL_NOT_INJURED", "medicine": "REFUSAL_NOT_SICK"}
const NONE_LEFT := {"bandage": "REFUSAL_NO_BANDAGE", "medicine": "REFUSAL_NO_MEDICINE", "protein": "REFUSAL_NO_PROTEIN"}
const REFUSALS := {"full": "REFUSAL_FULL", "rotten": "REFUSAL_ROTTEN", "resting": "ENTRY_RESTING",
		"is_egg": "REFUSAL_IS_EGG"}
const HINTS := {"bandage": "HINT_CARE_BANDAGE", "medicine": "HINT_CARE_BANDAGE", "protein": "HINT_CARE_PROTEIN",
		"pet": "HINT_CARE_PET"}

@onready var _title: Label = %Title
@onready var _status: Label = %Status
@onready var _result: Label = %Result
@onready var _hint: Label = %Hint
@onready var _back: Button = %Back
@onready var _buttons := {"bandage": %Bandage, "medicine": %Medicine, "protein": %Protein, "pet": %Pet}
@onready var _does := {"bandage": %BandageDoes, "medicine": %MedicineDoes, "protein": %ProteinDoes, "pet": %PetDoes}

var _core: FarmCore
var _digimon := 0
var _last := "bandage"  ## the button of the last time (docs/desenho-remake-cursor.md)


func _ready() -> void:
	visible = false
	_back.pressed.connect(close)
	_back.focus_entered.connect(func() -> void: _hint.text = tr("HINT_BACK"))
	var ring: Array[Button] = []
	for kind: String in KINDS:
		var button: Button = _buttons[kind]
		button.pressed.connect(_use.bind(kind))
		button.focus_entered.connect(func() -> void:
			_last = kind
			_hint.text = tr(HINTS[kind]))
		button.mouse_entered.connect(button.grab_focus)
		ring.append(button)
	ring.append(_back)
	for i in ring.size():
		ring[i].focus_neighbor_top = ring[i].get_path_to(ring[i - 1])
		ring[i].focus_neighbor_bottom = ring[i].get_path_to(ring[(i + 1) % ring.size()])


func open(core: FarmCore, digimon_index: int) -> void:
	for kind: String in KINDS:
		RomCache.put_icon(_buttons[kind], core.item_record(kind), 44)
	_core = core
	_digimon = digimon_index
	_tell("")
	_back.text = tr("BACK")
	visible = true
	refresh()
	if visible:
		_buttons[_last].grab_focus()


## The texts on the panel, each kind as [button, what it does or why not, disabled]: what the player reads.
func shown() -> Dictionary:
	var out := {"title": _title.text, "status": _status.text, "result": _result.text, "hint": _hint.text}
	for kind: String in KINDS:
		out[kind] = [_buttons[kind].text, _does[kind].text, _buttons[kind].disabled]
	return out


## The farm as it is now; closes when the Digimon is gone or is an egg again.
func refresh() -> void:
	var list: Array = _core.snapshot().get("digimon", [])
	if _digimon >= list.size() or list[_digimon].get("is_egg", false):
		close()
		return
	var d: Dictionary = list[_digimon]
	_title.text = tr("CARE_TITLE") % _name(d)
	_status.text = tr("CARE_STATUS") % [_condition(d), int(d["stress"]), int(d["fatigue"]), int(d["bond"])]
	var options: Dictionary = _core.care_options(_digimon)
	for kind: String in KINDS:
		var o: Dictionary = options[kind]
		var button: Button = _buttons[kind]
		var refusal := String(o["refusal"])
		button.text = tr("CARE_PET") if kind == "pet" else tr("CARE_" + kind.to_upper()) % int(o["count"])
		button.disabled = not refusal.is_empty()
		_does[kind].text = _why(kind, refusal, d) if button.disabled else _what(kind, o, d)
		_does[kind].theme_type_variation = &"Muted" if button.disabled else &""


func close() -> void:
	if not visible:
		return
	visible = false
	closed.emit()


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		close()
		get_viewport().set_input_as_handled()


static func _name(d: Dictionary) -> String:
	return GrowthText.display_name(String(d.get("name", d.get("species", ""))))


func _tell(text: String) -> void:
	_result.text = text
	_result.visible = not text.is_empty()


## Everything it has, not only the worst: each one has its own cure.
static func _condition(d: Dictionary) -> String:
	var parts := PackedStringArray()
	for flag: String in ["near_death", "injured", "sick"]:
		if d.get(flag, false):
			parts.append(TranslationServer.translate("STATE_" + flag.to_upper()))
	return " · ".join(parts) if not parts.is_empty() else String(TranslationServer.translate("STATE_HEALTHY"))


func _what(kind: String, option: Dictionary, d: Dictionary) -> String:
	match kind:
		"protein":
			return tr("CARE_PROTEIN_DOES") % int(d["boost"])
		"pet":
			return tr("CARE_PET_DOES")
	return tr("CARE_%s_DOES" % kind.to_upper()) % int(option["chance"])


func _why(kind: String, refusal: String, d: Dictionary) -> String:
	match refusal:
		"not_needed":
			return tr(NOT_NEEDED[kind])
		"no_item":
			return tr(NONE_LEFT[kind])
		"busy":
			return tr("REFUSAL_BUSY_PETTING" if d["petting"] else "REFUSAL_BUSY_EATING")
	return tr(REFUSALS.get(refusal, refusal))


func _use(kind: String) -> void:
	if _core == null or not visible:
		return
	var list: Array = _core.snapshot().get("digimon", [])
	var before: Dictionary = list[_digimon] if _digimon < list.size() else {}
	var refusal := ""
	var done := ""
	match kind:
		"protein":
			refusal = _core.feed_protein(_digimon)
			done = tr("CARE_PROTEIN_DONE")
		"pet":
			refusal = _core.pet(_digimon)
			done = tr("CARE_PET_DONE") % _name(before)
		_:
			var r: Dictionary = _core.cure(_digimon, kind)
			refusal = String(r["refusal"])
			done = tr("CARE_WORKED" if r["worked"] else "CARE_FAILED")
	if refusal == "no_such_digimon":
		close()
		return
	if not refusal.is_empty():
		Sound.ui("refuse")
	_tell(done if refusal.is_empty() else _why(kind, refusal, before))
	refresh()
