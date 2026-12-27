class_name RomPanel
extends Control
## The first use (docs/desenho-remake-pacote-linux.md): the player's ROM, and what the remake takes out of it. The file is
## the one .nds beside the game, one chosen in the file dialog, or one dropped on the window; a .zip with one inside
## serves too. Then everything is extracted, with a bar; Play now leaves the remaining sprites for when they appear.
## Controller, keyboard and mouse; ui_cancel or Back closes, but not while the file is being checked.

signal closed
## The game can start.
signal done

const REASONS := {"not_found": "ROM_NOT_FOUND", "zip": "ROM_ZIP", "disk": "ROM_DISK", "wrong_rom": "ROM_WRONG",
		"no_extractor": "ROM_NO_EXTRACTOR", "failed": "ROM_FAILED"}
## The sprite sets of one run of the extractor: about a second, so the bar moves and Play now answers.
const BATCH := 8

## The folder searched for a .nds; the tests set it.
static var beside := RomCache.beside("") if RomCache.packaged() else ""

@onready var _title: Label = %Title
@onready var _text: Label = %Text
@onready var _bar: ProgressBar = %Bar
@onready var _choose: Button = %Choose
@onready var _play: Button = %Play
@onready var _back: Button = %Back
@onready var _dialog: FileDialog = %Dialog

var _thread: Thread
var _checking := false  ## the thread runs RomCache.use_rom, else a batch of sprites
var _missing: PackedStringArray = []
var _leave := false  ## Play now was pressed
var _choosing := false  ## the file dialog is open (the system's own is not `visible`)
var _pad := false  ## a controller was the last used: the system's dialog may not know it, Godot's does


func _ready() -> void:
	visible = false
	set_process(false)
	_choose.pressed.connect(func() -> void:
		_choosing = true
		_dialog.use_native_dialog = not _pad
		_dialog.popup_centered_ratio(0.7))
	_play.pressed.connect(func() -> void:
		_leave = true
		if _thread == null:  # the ROM is gone, but the tables are there
			done.emit())
	_back.pressed.connect(close)
	_dialog.file_selected.connect(func(path: String) -> void:
		_choosing = false
		use(path))
	_dialog.canceled.connect(func() -> void:
		_choosing = false
		if visible and _choose.visible:
			_choose.grab_focus())
	get_window().files_dropped.connect(func(files: PackedStringArray) -> void:
		if visible and _thread == null and not files.is_empty():
			use(files[0]))


## Asks for the ROM, or takes `path`, or the only one beside the game, at once.
func open(path := "") -> void:
	_title.text = tr("ROM_TITLE")
	_choose.text = tr("ROM_CHOOSE")
	_play.text = tr("ROM_PLAY")
	_back.text = tr("BACK")
	_dialog.title = tr("ROM_CHOOSE")
	_dialog.filters = PackedStringArray(["*.nds,*.zip;" + tr("ROM_FILES")])
	visible = true
	_ask("")
	if path.is_empty() and not beside.is_empty():
		var near := Array(DirAccess.get_files_at(beside)).filter(
				func(f: String) -> bool: return f.get_extension().to_lower() == "nds")
		if near.size() == 1:
			path = beside.path_join(near[0])
	if not path.is_empty():
		use(path)


func close() -> void:
	if not visible or _checking:
		return
	_choosing = false
	_wait()
	visible = false
	set_process(false)
	closed.emit()


## Checks `path` and, when it is the game, extracts from it.
func use(path: String) -> void:
	if not visible or _thread != null:
		return
	_checking = true
	_leave = false
	_text.text = tr("ROM_CHECKING")
	_choose.visible = false
	_play.visible = false
	_back.visible = false
	_run(func() -> String:
		var why := RomCache.use_rom(path)
		if why.is_empty():
			RomCache.ensure_audio()  # without it the game is silent, and the options say so
		return why)


func shown() -> Dictionary:
	return {"text": _text.text, "bar": _bar.value if _bar.visible else -1.0, "choose": _choose.visible,
		"play": _play.visible, "back": _back.visible}


func _input(event: InputEvent) -> void:
	if event is InputEventJoypadButton or event is InputEventKey or event is InputEventMouseButton:
		_pad = event is InputEventJoypadButton
	if visible and not _choosing and event.is_action_pressed("ui_cancel"):
		close()
		get_viewport().set_input_as_handled()


func _process(_delta: float) -> void:
	if _thread == null or _thread.is_alive():
		return
	var answer: Variant = _wait()
	if _checking:
		_checking = false
		if not String(answer).is_empty():
			push_warning("rom: %s %s" % [answer, RomCache.last_error])
			_ask(tr(REASONS.get(answer, "ROM_FAILED")))
			return
		_missing = RomCache.missing_sets()
		_bar.max_value = maxi(_missing.size(), 1)
		_bar.value = 0
		_bar.visible = true
		_text.text = tr("ROM_EXTRACTING")
		_play.visible = true
		_play.grab_focus()
	elif not answer:
		push_warning("rom: %s" % RomCache.last_error)
		_ask(tr("ROM_FAILED"))
		return
	else:
		_missing = _missing.slice(BATCH)
		_bar.value = _bar.max_value - _missing.size()
	if _missing.is_empty() or _leave:
		set_process(false)
		done.emit()
	else:
		_run(RomCache.ensure.bind(_missing.slice(0, BATCH)))


func _notification(what: int) -> void:
	if what == NOTIFICATION_PREDELETE:
		_wait()  # remake-extract may be writing the cache


## The question, after `why` the last file did not serve.
func _ask(why: String) -> void:
	set_process(false)
	_text.text = (why + "\n\n" if not why.is_empty() else "") + tr("ROM_ASK")
	_bar.visible = false
	_play.visible = RomCache.has_all(PackedStringArray())  # the other Digimon stay silhouettes
	_choose.visible = true
	_back.visible = true
	_choose.grab_focus()


func _run(what: Callable) -> void:
	_thread = Thread.new()
	_thread.start(what)
	set_process(true)


func _wait() -> Variant:
	if _thread == null:
		return null
	var answer: Variant = _thread.wait_to_finish()
	_thread = null
	return answer
