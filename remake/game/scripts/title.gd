class_name Title
extends Control
## The title screen, the main scene: the project's name, Continue (with the save's day and time), New game and Quit,
## and a line about what happened to the save (docs/desenho-remake-especies-save.md, "Tela de título").
## Controller, keyboard and mouse: up and down walk the buttons (each shows a hint), ui_accept presses one. New game
## over a save asks first, and keeps that save as the backup. There are three saves (SlotsMenu): Continue opens the last
## saved, Load any, and New game asks where once there is one. In the browser there is no Quit. Options opens over it.
## Continue and New game ask for the ROM first (RomPanel) when the farm could not start on the original's data.
## Behind it, a field in the save's season, weather and hour, with its Digimon (TitleBackdrop).
## User arguments: --save-dir DIR (the save's folder instead of user://save, for the tests), --rom FILE (the ROM, without
## asking), --play (straight to the last save's farm, or to a new game), --check-pack DIR (tells what is wrong with the art
## pack in the folder and ends, with exit code 1 when something is), --make-art FRAMES OUT [--scale N] [--replace] (PackMaker:
## the pictures in the folder FRAMES become a species' art in OUT, and it ends the same way).

## Emitted when Continue or New game leads to the farm (before the scene changes).
signal farm_requested

const FARM := "res://scenes/farm.tscn"

## The saves' folder, which is the first save's own: farm.json, farm.bak.json and the copies set aside. The others are
## folders in it (slot_dir).
static var save_dir := "user://save"
## In the browser (OS.has_feature("web")): no Quit. The tests set it.
static var web := false
static var _played := false  ## --play was done: the way back from the farm stays on the title

## False in the tests: the title then only touches the save, and does not open the farm.
var open_farm := true
## FarmCore.peek's answer for the save of Continue; without any, the first slot's.
var summary := {}
## The folder of the save the farm opens.
var farm_dir := ""

var _summaries: Array = []  ## FarmCore.peek's of each slot
var _new_slot := 1  ## where the confirmed new game goes
var _picking_new := false  ## the slots are open for a new game
var _deleting := false  ## the question on the screen is about deleting _new_slot
var _to_farm := false  ## the ROM was asked for on the way to the farm
var _on_language := false  ## opens on the options' language, just changed

@onready var _backdrop: TitleBackdrop = %Backdrop
@onready var _name: Label = %Name
@onready var _warning: Label = %Warning
@onready var _continue: Button = %Continue
@onready var _load: Button = %Load
@onready var _slots: SlotsMenu = %Slots
@onready var _new_game: Button = %NewGame
@onready var _options_button: Button = %OptionsButton
@onready var _options: OptionsMenu = %Options
@onready var _quit: Button = %Quit
@onready var _rom: RomPanel = %Rom
@onready var _hint: Label = %Hint
@onready var _confirm: ConfirmationDialog = %Confirm


func _ready() -> void:
	var args := OS.get_cmdline_user_args()
	var pack_at := args.find("--check-pack")
	if pack_at >= 0 and open_farm:
		get_tree().quit(_check_pack(args[pack_at + 1] if pack_at + 1 < args.size() else ""))
		return
	if "--make-art" in args and open_farm:
		get_tree().quit(_make_art(args))
		return
	var at := args.find("--save-dir")
	if at >= 0 and at + 1 < args.size():
		save_dir = args[at + 1]
	if OS.has_feature("web"):
		web = true
	_name.text = String(ProjectSettings.get_setting("application/config/name", ""))
	_load.text = tr("TITLE_LOAD")
	_new_game.text = tr("TITLE_NEW_GAME")
	_options_button.text = tr("TITLE_OPTIONS")
	_quit.text = tr("TITLE_QUIT")
	for pair in [[_continue, "HINT_CONTINUE"], [_load, "HINT_LOAD"], [_new_game, "HINT_NEW_GAME"],
			[_options_button, "HINT_OPTIONS"], [_quit, "HINT_QUIT"]]:
		var hint: String = pair[1]
		pair[0].focus_entered.connect(func() -> void:
			_hint.text = tr("HINT_FIRST_GAME" if hint == "HINT_NEW_GAME" and not _load.visible else hint))
	_continue.pressed.connect(_open_farm)
	_load.pressed.connect(func() -> void:
		_picking_new = false
		_slots.open(_summaries, true, _slot_of(farm_dir)))
	_slots.copy_asked.connect(_on_copy)
	_slots.delete_asked.connect(_on_delete)
	_slots.recover_asked.connect(_on_recover)
	_options.language_changed.connect(_retell)
	_new_game.pressed.connect(_on_new_game)
	_slots.chosen.connect(_on_slot)
	_slots.closed.connect(func() -> void: (_new_game if _picking_new else _load).grab_focus())
	MenuFocus.cover($Panel, [_options, _slots, _rom])
	MenuFocus.cover(_slots, [_rom])
	_options_button.pressed.connect(_options.open)
	_options.closed.connect(func() -> void: _options_button.grab_focus())
	_rom.closed.connect(func() -> void:
		if _slots.visible:  # it was asked from there
			var slot := _slot_of(farm_dir)
			refresh()  # a new game may be there now
			_slots.open(_summaries, _slots.is_loading(), slot)
		else:
			(_continue if has_save() else _new_game).grab_focus())
	_rom.done.connect(func() -> void:
		Sound.prepare()
		if _to_farm:
			_start_farm()
		else:
			_rom.close())
	_quit.pressed.connect(func() -> void: get_tree().quit())
	_confirm.cancel_button_text = tr("TITLE_CONFIRM_CANCEL")
	_confirm.confirmed.connect(_on_confirmed)
	_confirm.canceled.connect(func() -> void: _slots.open(_summaries, _deleting, _new_slot))
	refresh()
	if _on_language:
		_options.open(true)
	Sound.prepare()
	Sound.music("SEQ_N_01")
	var rom_at := args.find("--rom")
	var rom: String = args[rom_at + 1] if rom_at >= 0 and rom_at + 1 < args.size() else ""
	if "--play" in args and open_farm and not _played:
		_played = true
		_open_farm.call_deferred(rom)
	elif not rom.is_empty() and open_farm and _to_extract():
		_rom.open(rom)


## What ArtPacks.check says of the pack in `dir`, for the terminal; the exit code. The species are known after the ROM was
## read once.
static func _check_pack(dir: String) -> int:
	var known := PackedStringArray()
	var layer := RomCache.layer_path("species.json")
	var species: Variant = JSON.parse_string(FileAccess.get_file_as_string(layer)) if RomCache.has_all(PackedStringArray()) else null
	if species is Dictionary:
		for s: Dictionary in species.get("species", []):
			known.append(String(s.get("id", "")))
	var core: FarmCore = null
	if not known.is_empty():
		core = FarmCore.new()
		core.species_json = layer
		core.set_growth_json(RomCache.layer_path("evolutions.json"), RomCache.layer_path("facilities.json"),
				RomCache.layer_path("rules.json"))
	var said := ArtPacks.check(RomCache.absolute(dir), known, core)
	if core != null:
		core.free()
	for line: String in said["errors"]:
		print("ERROR ", line)
	for line: String in said["notes"]:
		print("note  ", line)
	if known.is_empty():
		print("note  the species' IDs and the fusions were not checked: open this version of the game once with the ROM")
	print("The pack has errors." if not said["errors"].is_empty() else "The pack is good.")
	return 0 if said["errors"].is_empty() else 1


## Makes a species' art of loose pictures, and tells how it went; the exit code.
static func _make_art(args: PackedStringArray) -> int:
	var at := args.find("--make-art")
	if at + 2 >= args.size() or args[at + 1].begins_with("--") or args[at + 2].begins_with("--"):
		print("ERROR --make-art FRAMES OUT: the folder with the pictures and the species' folder in the pack")
		return 1
	var scale := 4
	var i := at + 3
	while i < args.size():
		if args[i] == "--scale" and i + 1 < args.size() and args[i + 1].is_valid_int():
			scale = int(args[i + 1])
			i += 1
		elif args[i] != "--replace":
			print("ERROR %s: only --scale <1 to 16> and --replace go after the folders" % args[i])
			return 1
		i += 1
	var said := PackMaker.make(RomCache.absolute(args[at + 1]), RomCache.absolute(args[at + 2]), scale, "--replace" in args)
	for line: String in said["errors"]:
		print("ERROR ", line)
	if not said["errors"].is_empty():
		return 1
	for file: String in said["kept"]:
		print("note  %s stays, from the sheet before: delete it, or make it again if the cells moved" % file)
	print("Made: %d frames on a sheet of %dx%d. Its species goes in pack.json; --check-pack checks it all." % [said["frames"],
			said["size"].x, said["size"].y])
	return 0


## Reads the save again (peek: nothing is copied or changed) and lays the screen out for it.
func refresh() -> void:
	var core := FarmCore.new()
	_summaries = range(1, SlotsMenu.COUNT + 1).map(func(slot: int) -> Dictionary: return core.peek(slot_dir(slot, save_dir)))
	core.free()
	var last := 1
	for slot in range(2, SlotsMenu.COUNT + 1):  # saved_at is an ISO date: the later one is the greater text
		var s: Dictionary = _summaries[slot - 1]
		var best: Dictionary = _summaries[last - 1]
		if SlotsMenu.holds(s) and (not SlotsMenu.holds(best) or String(s["saved_at"]) > String(best["saved_at"])):
			last = slot
	summary = _summaries[last - 1]
	_backdrop.show_farm(summary if has_save() else {})
	farm_dir = slot_dir(last, save_dir)
	_load.visible = _summaries.any(func(s: Dictionary) -> bool: 
		return String(s.get("outcome", "new_game")) != "new_game" or s.get("replaced", false))
	_continue.visible = has_save()
	if has_save():
		var minute := int(summary.get("minute_of_day", 0))
		_continue.text = tr("TITLE_CONTINUE") % [int(summary.get("day", 1)), minute / 60, minute % 60]
	_quit.visible = not web
	var warning := warning_text(summary)
	_warning.text = warning
	_warning.visible = not warning.is_empty()
	# Up and down walk the shown buttons round.
	var shown: Array[Button] = []
	for button: Button in [_continue, _load, _new_game, _options_button, _quit]:
		if button.visible:
			shown.append(button)
	for i in shown.size():
		shown[i].focus_neighbor_top = shown[i].get_path_to(shown[i - 1])
		shown[i].focus_neighbor_bottom = shown[i].get_path_to(shown[(i + 1) % shown.size()])
	if not _slots.visible:  # it is over this one, and has the focus
		(_continue if has_save() else _new_game).grab_focus()


## True when there is a save to go back to (the main one, migrated or edited, or the backup).
func has_save() -> bool:
	return SlotsMenu.holds(summary)


## The folder of slot 1 to 3 among the saves of `root`: the first is `root` itself, where the only save used to be.
static func slot_dir(slot: int, root: String) -> String:
	return root if slot == 1 else root.path_join("slot_%d" % slot)


func _slot_of(dir: String) -> int:
	for slot in range(1, SlotsMenu.COUNT + 1):
		if slot_dir(slot, save_dir) == dir:
			return slot
	return 1


## The line about the save for a FarmCore.start or peek answer; "" when there is nothing to say.
static func warning_text(answer: Dictionary) -> String:
	match String(answer.get("outcome", "")):
		"restored_backup":
			var minute := int(answer.get("minute_of_day", 0))
			return TranslationServer.translate("SAVE_RESTORED") % [int(answer.get("day", 1)), minute / 60, minute % 60]
		"loaded_edited":
			return TranslationServer.translate("SAVE_EDITED")
		"both_broken":
			return TranslationServer.translate("SAVE_BROKEN")
	return ""


func _on_new_game() -> void:
	if not has_save():
		farm_dir = save_dir
		_open_farm()  # nothing to keep (a broken save is set aside by the farm's start)
		return
	_picking_new = true
	var free := 1
	for slot in range(SlotsMenu.COUNT, 0, -1):
		if not SlotsMenu.holds(_summaries[slot - 1]):
			free = slot
	_slots.open(_summaries, false, free)


## A slot chosen, to load or for the new game: over a save it asks first.
func _on_slot(slot: int) -> void:
	if _slots.is_loading() or not SlotsMenu.holds(_summaries[slot - 1]):
		farm_dir = slot_dir(slot, save_dir)
		_warning.text = warning_text(_summaries[slot - 1])
		_warning.visible = not _warning.text.is_empty()
		_open_farm()
		return
	_ask(slot, false)


## The question before a new game over a save, or before deleting one.
func _ask(slot: int, deleting: bool) -> void:
	_new_slot = slot
	_deleting = deleting
	_confirm.dialog_text = tr("TITLE_CONFIRM_DELETE") % slot if deleting else tr("TITLE_CONFIRM")
	_confirm.ok_button_text = tr("TITLE_CONFIRM_DELETE_OK" if deleting else "TITLE_CONFIRM_OK")
	_confirm.title = _confirm.ok_button_text
	_confirm.popup_centered()
	_confirm.get_cancel_button().grab_focus()


func _on_copy(slot: int) -> void:
	var to := SlotsMenu.free_slot(_summaries)
	if to > 0:
		_care(func(core: FarmCore) -> bool: return core.copy_save(slot_dir(slot, save_dir), slot_dir(to, save_dir)), to)


func _on_delete(slot: int) -> void:
	_ask(slot, true)


func _on_recover(slot: int) -> void:
	_care(func(core: FarmCore) -> bool: return core.recover_save(slot_dir(slot, save_dir)), slot)


## Does `what` to the saves' files and shows the slots as they are now, on `slot`; a failure on the warning's line.
func _care(what: Callable, slot: int) -> void:
	var core := FarmCore.new()
	var done: bool = what.call(core)
	if not done:
		push_warning("title: %s" % core.last_error())
	core.free()
	refresh()
	_slots.open(_summaries, true, slot)
	if not done:
		_slots.say(tr("SLOT_FAILED"))


## The texts are written once, as the screen opens: another language is another title, on the same line of the options.
func _retell() -> void:
	var fresh: Title = load("res://scenes/title.tscn").instantiate()
	fresh.open_farm = open_farm
	fresh._on_language = true
	var tree := get_tree()
	var current := tree.current_scene == self
	get_parent().add_child(fresh)
	if current:
		tree.current_scene = fresh
	queue_free()


## New game over a save: the save becomes the backup, the new game's farm is saved, and the farm loads it.
func _on_confirmed() -> void:
	if _deleting:
		_care(func(core: FarmCore) -> bool: return core.delete_save(slot_dir(_new_slot, save_dir)), _new_slot)
		return
	var core := FarmCore.new()
	farm_dir = slot_dir(_new_slot, save_dir)
	var started := core.start_new_game(farm_dir)
	if not started:
		push_warning("title: %s" % core.last_error())
	core.free()
	if not started:  # the save there could not be kept: it stays as it is
		refresh()
		_slots.open(_summaries, false, _new_slot)
		_slots.say(tr("SLOT_FAILED"))
		return
	_warning.visible = false
	_open_farm()


func _open_farm(rom := "") -> void:
	farm_requested.emit()
	if not open_farm:
		return
	if RomCache.needs_rom() or (not rom.is_empty() and _to_extract()):
		_to_farm = true
		_rom.open(rom)
		return
	_start_farm()


func _to_extract() -> bool:
	return RomCache.needs_rom() or not RomCache.missing_sets().is_empty()


func _start_farm() -> void:
	var farm: Node = load(FARM).instantiate()
	farm.save_dir = farm_dir
	farm.shown_warning = _warning.text if _warning.visible else ""
	var tree := get_tree()
	tree.root.add_child(farm)
	tree.current_scene = farm
	queue_free()
