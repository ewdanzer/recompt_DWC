class_name Finale
extends Control
## The championship's end (docs/desenho-remake-campeonato.md, "O final"; docs/plano-remake-campeonato.md, task 8):
## "Congratulations!" over the champions on their podium (BattleScene._begin_party) for CONGRATULATIONS_SECONDS, then the remake's credits (credits.txt, the
## half of the game's language) rolling up from the bottom. A or B skips each page; finished once the credits are over.

signal finished

const CONGRATULATIONS_SECONDS := 6.0
const CREDITS_SPEED := 90.0  ## pixels a second
const CREDITS_PATH := "res://credits.txt"

@onready var _congratulations: VBoxContainer = %Congratulations
@onready var _title: Label = %Title
@onready var _champions: Label = %Champions
@onready var _dark: ColorRect = $Dark
@onready var _team: Label = %Team
@onready var _hint: Label = %Hint
@onready var _roll: Control = %Roll
@onready var _credits: VBoxContainer = %Credits

var _page := ""  ## "congratulations", "credits"; "" before start and once over
var _names: Array = []
var _lines: Array = []
var _time := 0.0


## `team`: the champion team, [{"name", "species"}].
func start(team: Array) -> void:
	_names.clear()
	for m: Dictionary in team:
		var name := GrowthText.display_name(String(m.get("name", m.get("species", ""))))
		_names.append(name)
	_team.text = " · ".join(_names)
	_title.text = tr("FINALE_CONGRATULATIONS")
	_champions.text = tr("FINALE_CHAMPIONS")
	_hint.text = Settings.say("FINALE_SKIP")
	_lines = credit_lines(FileAccess.get_file_as_string(CREDITS_PATH), TranslationServer.get_locale())
	_build_credits()
	_show("congratulations")


## The next page: from the congratulations to the credits, from the credits to the end.
func skip() -> void:
	if _page == "congratulations":
		_show("credits")
	elif _page == "credits":
		_page = ""
		visible = false
		finished.emit()


## Plays `delta` seconds: the congratulations' time, the credits' roll.
func advance(delta: float) -> void:
	_time += delta
	if _page == "congratulations" and _time >= CONGRATULATIONS_SECONDS:
		_show("credits")
	elif _page == "credits":
		_credits.position.y -= CREDITS_SPEED * delta
		if _credits.position.y + _credits.size.y < 0.0:
			skip()


func _process(delta: float) -> void:
	advance(delta)


## What the screen shows.
func shown() -> Dictionary:
	return {"page": _page, "names": _names.duplicate(), "credits_lines": _lines.duplicate()}


## The credits' half for `locale` ("[pt]" for Portuguese, "[en]" for the rest), one entry a line ("#" starts a
## section's title).
static func credit_lines(text: String, locale: String) -> Array:
	var want := "[pt]" if locale.begins_with("pt") else "[en]"
	var out := []
	var inside := false
	for raw in text.split("\n"):
		var line := raw.strip_edges()
		if line.begins_with("[") and line.ends_with("]"):
			inside = line == want
		elif inside and not line.is_empty():
			out.append(line)
	return out


func _show(page: String) -> void:
	_page = page
	_time = 0.0
	visible = true
	Sound.music("SEQ_N_16" if page == "congratulations" else "SEQ_N_13")  # arm9:0x020BE7F4
	_congratulations.visible = page == "congratulations"
	_roll.visible = page == "credits"
	$Band.visible = page == "congratulations"
	_dark.visible = page == "credits"  # the champions are behind the congratulations
	if page == "credits":
		_credits.position.y = _roll.size.y  # it rises from the bottom


func _build_credits() -> void:
	for child in _credits.get_children():
		_credits.remove_child(child)
		child.queue_free()
	for line: String in _lines:
		var label := Label.new()
		label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		if line.begins_with("#"):
			label.text = line.trim_prefix("#").strip_edges()
			label.theme_type_variation = &"Title"
		else:
			label.text = line
		_credits.add_child(label)


func _input(event: InputEvent) -> void:
	if _page != "" and (event.is_action_pressed("ui_accept") or event.is_action_pressed("ui_cancel")):
		skip()
		get_viewport().set_input_as_handled()
