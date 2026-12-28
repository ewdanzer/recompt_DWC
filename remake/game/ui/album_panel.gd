class_name AlbumPanel
extends Control
## The Database (docs/desenho-remake-database.md), over the guide: every species a farm can have, a page per stage, with
## the picture and the name of those this farm has seen; under the grid, what is known of the chosen one. Choosing a seen
## one shows its paths on the guide. The farm waits meanwhile.
## Controller, keyboard and mouse: left and right on the top line turn the page; below, the four directions walk the
## grid; above, which ones are shown, and a search by name; ui_cancel or Back closes, and beside Back is the next prize.

signal closed
signal chosen(species: String)

const COLUMNS := 8
const FILTERS := ["ALL", "SEEN", "LEFT"]

@onready var _title: Label = %Title
@onready var _stage: Button = %Stage
@onready var _filter: Button = %Filter
@onready var _search: LineEdit = %Search
@onready var _grid: GridContainer = %Grid
@onready var _detail: Label = %Detail
@onready var _hint: Label = %Hint
@onready var _prize: Button = %Prize
@onready var _back: Button = %Back

var _core: FarmCore
var _was_paused := false
var _list: Array = []  ## FarmCore.album()
var _stages: Array[int] = []  ## those the list has
var _show_only := 0  ## in FILTERS
var _at := 0  ## the page, in _stages
var _stage_chosen := 0  ## the last one the player was on: a search or a selection may hide it meanwhile
var _page: Array = []  ## the entries of the page
var _art: ArtPacks
var _pictures := {}  ## species id -> Texture2D or null, those read so far
var _waiting: Array = []  ## [entry, TextureRect] still without a picture: one is read each frame
var _silhouette: Texture2D


func _ready() -> void:
	visible = false
	set_process(false)
	_grid.columns = COLUMNS
	_silhouette = ImageTexture.create_from_image(DigimonSprite.silhouette_image(Color(0.3, 0.34, 0.44)))
	_back.pressed.connect(close)
	_back.focus_entered.connect(_say.bind("HINT_BACK_TO_GUIDE"))
	_prize.focus_entered.connect(_say.bind("HINT_ALBUM_PRIZE"))
	_prize.pressed.connect(_take_prize)
	# left and right stay here: the Digimon's sheet is behind, with buttons of its own
	_prize.focus_neighbor_left = _prize.get_path_to(_prize)
	_prize.focus_neighbor_right = _prize.get_path_to(_back)
	_back.focus_neighbor_right = _back.get_path_to(_back)
	_prize.focus_neighbor_bottom = _prize.get_path_to(_filter)
	_stage.focus_entered.connect(_say.bind("HINT_ALBUM_STAGE"))
	_stage.pressed.connect(turn.bind(1))
	_stage.gui_input.connect(func(event: InputEvent) -> void:
		var step := Settings.step_of(event, _stage)
		if step != 0:
			Sound.ui("focus")
			turn(step))
	_filter.pressed.connect(func() -> void:
		_show_only = (_show_only + 1) % FILTERS.size()
		_sift())
	_filter.focus_entered.connect(_say.bind("HINT_ALBUM_FILTER"))
	_search.focus_entered.connect(_say.bind("HINT_ALBUM_SEARCH"))
	_search.gui_input.connect(_on_search_input)
	_search.text_changed.connect(func(_text: String) -> void: _sift())
	_search.text_submitted.connect(func(_text: String) -> void:
		if not _page.is_empty():
			(_grid.get_child(0) as Button).grab_focus())
	for top: Control in [_filter, _search]:
		top.focus_neighbor_top = top.get_path_to(_back)
		top.focus_neighbor_bottom = top.get_path_to(_stage)
		top.focus_neighbor_left = top.get_path_to(_search if top == _filter else _filter)
		top.focus_neighbor_right = top.focus_neighbor_left
	_stage.focus_neighbor_top = _stage.get_path_to(_filter)
	_back.focus_neighbor_bottom = _back.get_path_to(_filter)


## The album of `core`'s farm, on the page and the cell of `species` when it is there.
func open(core: FarmCore, species := "") -> void:
	_core = core
	_was_paused = core.paused
	core.paused = true
	_list = core.album()
	for id: String in _pictures.keys():
		if _pictures[id] == null:  # it may have been extracted since
			_pictures.erase(id)
	_detail.custom_minimum_size.y = 3 * _detail.get_line_height() + 2 * _detail.get_theme_constant("line_spacing")  # or the panel would move as the text wraps
	_back.text = tr("BACK")
	var seen := _list.filter(func(e: Dictionary) -> bool: return e["seen"]).size()
	_title.text = tr("ALBUM_TITLE") % [seen, _list.size()]
	_show_prize()
	_search.placeholder_text = tr("ALBUM_SEARCH")
	_search.text = ""
	_show_only = 0
	_stage_chosen = 0
	_sift()
	for e: Dictionary in _list:
		if e["species"] == species:
			_stage_chosen = int(e["stage"])
			_at = _stages.find(_stage_chosen)
	visible = true
	set_process(true)
	_show()
	_stage.grab_focus()
	for i in _page.size():
		if _page[i]["species"] == species:
			var cell: Button = _grid.get_child(i)
			cell.grab_focus()
			MenuFocus.show_row(cell)


func close() -> void:
	if _leave():
		closed.emit()


## The pages of what the selection and the search let through, on the stage that was open when it still has any.
func _sift() -> void:
	_filter.text = tr("ALBUM_FILTER_" + FILTERS[_show_only])
	_stages.clear()
	for e in _through():
		if not _stages.has(int(e["stage"])):
			_stages.append(int(e["stage"]))
	_stages.sort()
	_at = maxi(_stages.find(_stage_chosen), 0)
	_show()


func _through() -> Array:
	var name := _search.text.strip_edges().to_lower()
	return _list.filter(func(e: Dictionary) -> bool:
		if not e["seen"]:
			return _show_only == 0 and name.is_empty()
		return (_show_only < 2 or int(e["taken"]) < int(e["paths"])) \
				and (name.is_empty() or name in GrowthText.display_name(String(e["name"])).to_lower()))


func turn(step: int) -> void:
	if _stage.disabled:
		return
	_at = posmod(_at + step, _stages.size())
	_stage_chosen = _stages[_at]
	_show()


## What the player reads: a cell is {"name", "picture": "sprite", "silhouette"}.
func shown() -> Dictionary:
	return {"title": _title.text, "stage": _stage.text, "detail": _detail.text, "hint": _hint.text,
		"cells": _grid.get_children().map(func(b: Button) -> Dictionary:
			return {"name": (b.get_node("Column/Name") as Label).text,
				"picture": "silhouette" if (b.get_node("Column/Picture") as TextureRect).texture == _silhouette else "sprite"})}


func _input(event: InputEvent) -> void:
	if visible and _writes(event):
		get_viewport().set_input_as_handled()
	elif visible and event.is_action_pressed("ui_cancel"):
		if _search.text.is_empty():
			close()
		else:
			_search.text = ""
			_sift()
			_search.grab_focus()
		get_viewport().set_input_as_handled()


## The field has the focus but does not write yet: Confirm begins, and so does a letter, which it then takes.
func _on_search_input(event: InputEvent) -> void:
	if _search.is_editing() or not event.is_pressed():
		return
	if event.is_action("ui_accept"):
		_search.edit()
		_search.accept_event()
	elif event is InputEventKey and event.unicode >= 32 and not (event.ctrl_pressed or event.alt_pressed or event.meta_pressed):
		_search.edit()


## A key that is Cancel (the player may choose it) and also writes: in the field it writes. True when it did.
func _writes(event: InputEvent) -> bool:
	if not (event is InputEventKey and event.pressed and _search.is_editing() and event.is_action("ui_cancel")) \
			or event.keycode == KEY_ESCAPE:
		return false
	if event.keycode == KEY_BACKSPACE:
		if _search.has_selection():
			_search.delete_text(_search.get_selection_from_column(), _search.get_selection_to_column())
			_search.deselect()
		else:
			_search.delete_char_at_caret()
	elif event.unicode >= 32 and event.unicode != 127:
		_search.insert_text_at_caret(char(event.unicode))
	else:
		return false
	_sift()
	return true


func _process(_delta: float) -> void:
	if _waiting.is_empty():
		return
	var next: Array = _waiting.pop_front()
	var e: Dictionary = next[0]
	if _art == null:
		_art = ArtPacks.new()
		_art.scan()
	_pictures[e["species"]] = _art.portrait(e["species"], e["sprite_base"], RomCache.cache_dir)
	if _pictures[e["species"]] != null:
		(next[1] as TextureRect).texture = _pictures[e["species"]]


func _leave() -> bool:
	if not visible:
		return false
	visible = false
	set_process(false)
	_core.paused = _was_paused
	return true


## The next prize, for how many species seen; none left, no button.
func _show_prize() -> void:
	var next := _core.album_prize()
	_prize.visible = not next.is_empty()
	_back.focus_neighbor_left = _back.get_path_to(_prize if _prize.visible else _back)
	if _prize.visible:
		_prize.text = tr("ALBUM_PRIZE_READY") % int(next["money"]) if next["ready"] \
				else tr("ALBUM_PRIZE") % [int(next["seen"]), int(next["money"])]


func _take_prize() -> void:
	var money := _core.claim_album_prize()
	if money == 0:
		Sound.ui("refuse")
		return
	_show_prize()
	if not _prize.visible:
		_back.grab_focus()
	_hint.text = tr("MAIL_TAKEN") % money


func _say(key: String) -> void:
	_hint.text = tr(key)
	_detail.text = ""


func _show() -> void:
	for child in _grid.get_children():
		_grid.remove_child(child)
		child.queue_free()
	_waiting.clear()
	_page.clear()
	_detail.text = ""
	(_grid.get_parent() as ScrollContainer).scroll_vertical = 0
	var searched := not _search.text.strip_edges().is_empty()
	_stage.disabled = searched or _stages.is_empty()
	_page = _through()
	if searched:
		_stage.text = tr("ALBUM_FOUND") % _page.size()
	elif _stages.is_empty():
		_stage.text = "—"
	else:
		_page = _page.filter(func(e: Dictionary) -> bool: return int(e["stage"]) == _stages[_at])
		var seen := _page.filter(func(e: Dictionary) -> bool: return e["seen"]).size()
		_stage.text = tr("ALBUM_STAGE") % [tr("STAGE_%d" % _stages[_at]), seen, _page.size()]
	if _page.is_empty():
		_stage.focus_neighbor_bottom = _stage.get_path_to(_back)
		_back.focus_neighbor_top = _back.get_path_to(_stage)
		_prize.focus_neighbor_top = _prize.get_path_to(_stage)
		return
	var cells: Array[Button] = []
	for e: Dictionary in _page:
		var cell := _cell(e)
		_grid.add_child(cell)
		cells.append(cell)
	for i in cells.size():
		var row := i / COLUMNS
		var c := cells[i]
		c.focus_neighbor_left = c.get_path_to(cells[maxi(i - 1, row * COLUMNS)])
		c.focus_neighbor_right = c.get_path_to(cells[mini(i + 1, mini(cells.size() - 1, row * COLUMNS + COLUMNS - 1))])
		c.focus_neighbor_top = c.get_path_to(cells[i - COLUMNS] if row > 0 else _stage)
		# from the row before a short last one, down goes to its end
		var last := row == (cells.size() - 1) / COLUMNS
		c.focus_neighbor_bottom = c.get_path_to(_back if last else cells[mini(i + COLUMNS, cells.size() - 1)])
	_stage.focus_neighbor_bottom = _stage.get_path_to(cells[0])
	_back.focus_neighbor_top = _back.get_path_to(cells[(cells.size() - 1) / COLUMNS * COLUMNS])
	_prize.focus_neighbor_top = _prize.get_path_to(cells[(cells.size() - 1) / COLUMNS * COLUMNS])


func _cell(e: Dictionary) -> Button:
	var cell := Button.new()
	cell.custom_minimum_size = Vector2(170, 150)
	cell.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var column := VBoxContainer.new()
	column.name = "Column"
	column.mouse_filter = Control.MOUSE_FILTER_IGNORE
	column.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 6)
	cell.add_child(column)
	var picture := TextureRect.new()
	picture.name = "Picture"
	picture.mouse_filter = Control.MOUSE_FILTER_IGNORE
	picture.size_flags_vertical = Control.SIZE_EXPAND_FILL
	picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	picture.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	picture.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	picture.texture = _silhouette
	column.add_child(picture)
	var name := Label.new()
	name.name = "Name"
	name.text = GrowthText.display_name(String(e["name"])) if e["seen"] else tr("UNKNOWN_NAME")
	name.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	name.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	name.theme_type_variation = &"Hint"
	column.add_child(name)
	if e["seen"]:
		if not _pictures.has(e["species"]):
			_waiting.append([e, picture])
		elif _pictures[e["species"]] != null:
			picture.texture = _pictures[e["species"]]
	cell.focus_entered.connect(func() -> void:
		_hint.text = tr("HINT_CARD_SEEN" if e["seen"] else "HINT_CARD_UNSEEN")
		_detail.text = _about(e))
	cell.mouse_entered.connect(func() -> void:
		if not _search.is_editing():  # one is writing, with the grid below
			cell.grab_focus())
	cell.pressed.connect(func() -> void:
		if e["seen"] and _leave():
			chosen.emit(String(e["species"])))
	return cell


## "Koromon · Atributo: Livre · Família: Besta · Caminhos percorridos: 1 de 3".
func _about(e: Dictionary) -> String:
	if not e["seen"]:
		return tr("UNKNOWN_NAME")
	var parts := PackedStringArray([GrowthText.display_name(String(e["name"]))])
	var attribute := String(e["attribute"])
	if not attribute.is_empty():
		parts.append(tr("INFO_ATTRIBUTE") % (tr("ATTRIBUTE_FREE") if attribute == "free" else GrowthText.category(attribute)))
	var families: Array = e["families"].map(func(f: String) -> String: return GrowthText.category(f))
	if not families.is_empty():
		parts.append(tr("INFO_FAMILY") % ", ".join(families))
	parts.append(tr("ALBUM_PATHS") % [int(e["taken"]), int(e["paths"])] if int(e["paths"]) > 0 else tr("ALBUM_NO_PATHS"))
	return " · ".join(parts) + "\n" + lives_text(e["lives"])


## "Vive em: Meadow (dia; primavera), Hills". The time and the seasons are told only when it is not there in all of them.
static func lives_text(lives: Array) -> String:
	if lives.is_empty():
		return TranslationServer.translate("ALBUM_NOT_WILD")
	var out := PackedStringArray()
	for at: Dictionary in lives:
		var times: Array = [["GATE_DAY", int(at["day"])], ["GATE_NIGHT", int(at["night"])]].filter(func(t: Array) -> bool: return t[1] != 0)
		var notes := PackedStringArray()
		if times.size() == 2 and times[0][1] == times[1][1]:
			notes.append(_seasons(times[0][1]))
		else:
			for t: Array in times:
				var when := String(TranslationServer.translate(t[0])).to_lower()
				var seasons := _seasons(t[1])
				notes.append(when if seasons.is_empty() else "%s: %s" % [when, seasons])
		var note := "; ".join(notes)
		out.append(String(at["gate"]) + (" (%s)" % note if not note.is_empty() else ""))
	return TranslationServer.translate("ALBUM_LIVES") % ", ".join(out)


## The seasons of a mask, "" for all four.
static func _seasons(mask: int) -> String:
	if mask == 15:
		return ""
	return ", ".join(PackedStringArray(range(4).filter(func(i: int) -> bool: return mask >> i & 1).map(
			func(i: int) -> String: return TranslationServer.translate("SEASON_%d" % i))))
