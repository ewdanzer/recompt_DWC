class_name HuntEnd
extends Control
## The end of the hunt (docs/desenho-remake-caca.md, "A volta" and "O cartão"; docs/plano-remake-caca.md, task 13): why
## it ended, the minutes it took, the card's Digimon (a small picture, the name, the size in G and Keep / Let go), the
## farm's room with what is kept (the bar turns to the warning colour past it) and Back, which calls
## FarmCore.finish_hunt with the ones kept. While they do not fit, Back is disabled and the hint says to let some go;
## one let go goes back to the field, lost to the player. Controller: up and down walk the rows, A switches one,
## Back (or B) goes home.

## FarmCore.finish_hunt's result ({refusal, events, arrived}) once the farm took the ones kept.
signal finished(result: Dictionary)

const WARNING := Color(1.0, 0.45, 0.3)
const ROW_ICON := Vector2(64, 64)

@onready var _panel: PanelContainer = %Panel
@onready var _title: Label = %Title
@onready var _minutes: Label = %Minutes
@onready var _rows_box: VBoxContainer = %Rows
@onready var _empty: Label = %Empty
@onready var _capacity: ProgressBar = %Capacity
@onready var _capacity_text: Label = %CapacityText
@onready var _hint: Label = %Hint
@onready var _back: Button = %Back

var _core: FarmCore
var _hunt: HuntCore
## One per Digimon on the card, in its order: {name, size, keep, species, sprite_base, toggle}
var _rows: Array[Dictionary] = []
var _farm_used := 0
var _room := 0
var _art: ArtPacks


func _ready() -> void:
	visible = false
	_back.pressed.connect(back)


## Opens the end of `hunt` on `core`'s farm: `reason` is "time" (the hunt's minutes ran out) or "left" (the menu).
func open(core: FarmCore, hunt: HuntCore, reason: String) -> void:
	_core = core
	_hunt = hunt
	var snap := hunt.snapshot()
	_title.text = tr("HUNT_TIME_UP") if reason == "time" else tr("HUNT_LEFT")
	_minutes.text = tr("HUNT_END_MINUTES") % (int(snap.get("minutes_total", 0)) - int(snap.get("minutes_left", 0)))
	_farm_used = int(snap.get("capacity_used", 0))
	_room = int(snap.get("capacity", 0))
	for child in _rows_box.get_children():
		_rows_box.remove_child(child)
		child.queue_free()
	_rows.clear()
	var wild: Array = snap.get("wild", [])
	for i: int in snap.get("card", []):
		var w: Dictionary = wild[i]
		var row := {"name": GrowthText.display_name(String(w.get("name", ""))), "size": int(w.get("size", 0)),
			"keep": true, "species": String(w.get("species", "")), "sprite_base": String(w.get("sprite_base", ""))}
		_rows.append(row)
		_rows_box.add_child(_row_node(row, _rows.size() - 1))
	_empty.text = tr("HUNT_END_EMPTY") if _rows.is_empty() else ""
	_empty.visible = _rows.is_empty()
	var ring: Array[Control] = []
	for r in _rows:
		ring.append(r["toggle"])
	ring.append(_back)
	for i in ring.size():
		ring[i].focus_neighbor_top = ring[i].get_path_to(ring[i - 1])
		ring[i].focus_neighbor_bottom = ring[i].get_path_to(ring[(i + 1) % ring.size()])
	visible = true
	_refresh()
	ring[0].grab_focus()
	_fit_panel.call_deferred()


## What the player sees, for the tests.
func shown() -> Dictionary:
	var rows := []
	for r in _rows:
		rows.append({"name": r["name"], "size": r["size"], "keep": r["keep"]})
	return {"visible": visible, "rows": rows, "used": _used(), "capacity": _room, "fits": _fits(),
		"back_disabled": _back.disabled, "title": _title.text, "hint": _hint.text, "empty": _empty.text,
		"minutes": _minutes.text}


## Keep or let go the card's Digimon `row`.
func toggle(row: int) -> void:
	if row < 0 or row >= _rows.size():
		return
	var toggle_button: CheckButton = _rows[row]["toggle"]
	toggle_button.button_pressed = not toggle_button.button_pressed  # _on_toggled refreshes


## Back: the farm takes the ones kept (FarmCore.finish_hunt) and the screen closes; refused while they do not fit.
func back() -> void:
	if not visible or _back.disabled or _core == null:
		return
	var keep := PackedInt32Array()
	for i in _rows.size():
		if _rows[i]["keep"]:
			keep.append(i)
	var result := _core.finish_hunt(_hunt, keep)
	if String(result.get("refusal", "")) == "over_capacity":
		_hint.text = tr("HUNT_END_TOO_MANY")
		_back.disabled = true
		return
	visible = false
	finished.emit(result)


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		back()
		get_viewport().set_input_as_handled()


func _row_node(row: Dictionary, index: int) -> HBoxContainer:
	var box := HBoxContainer.new()
	box.add_theme_constant_override("separation", 16)
	var icon := TextureRect.new()
	icon.custom_minimum_size = ROW_ICON
	icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	icon.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	icon.texture = _icon(String(row["species"]), String(row["sprite_base"]))
	box.add_child(icon)
	var name_label := Label.new()
	name_label.text = String(row["name"])
	name_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.add_child(name_label)
	var size_label := Label.new()
	size_label.text = tr("HUNT_END_SIZE") % int(row["size"])
	size_label.theme_type_variation = &"Chip"
	box.add_child(size_label)
	var toggle_button := CheckButton.new()
	toggle_button.button_pressed = true
	toggle_button.text = tr("HUNT_END_KEEP")
	toggle_button.custom_minimum_size = Vector2(200, 0)
	toggle_button.toggled.connect(func(on: bool) -> void: _on_toggled(index, on))
	box.add_child(toggle_button)
	row["toggle"] = toggle_button
	return box


func _on_toggled(index: int, on: bool) -> void:
	_rows[index]["keep"] = on
	(_rows[index]["toggle"] as CheckButton).text = tr("HUNT_END_KEEP") if on else tr("HUNT_END_RELEASE")
	_refresh()


func _used() -> int:
	var used := _farm_used
	for r in _rows:
		if r["keep"]:
			used += int(r["size"])
	return used


func _fits() -> bool:
	return _used() <= _room


func _refresh() -> void:
	var used := _used()
	_capacity.max_value = maxi(1, _room)
	_capacity.value = mini(used, _room)
	_capacity.modulate = WARNING if not _fits() else Color.WHITE
	_capacity_text.text = tr("HUNT_END_CAPACITY") % [used, _room]
	_capacity_text.modulate = WARNING if not _fits() else Color.WHITE
	_back.disabled = not _fits()
	_hint.text = "" if _fits() else tr("HUNT_END_TOO_MANY")
	_back.tooltip_text = Settings.say("HINT_HUNT_END")


## The species' first cell, as a small picture: a pack, else the ROM cache; none without either.
func _icon(id: String, sprite_base: String) -> Texture2D:
	if _art == null:
		_art = ArtPacks.new()
		_art.scan()
	var art := _art.from_packs(id, false)
	if art.is_empty() and not sprite_base.is_empty():
		art = ArtPacks.from_cache(sprite_base, RomCache.cache_dir)
	if art.is_empty() or art.has("error"):
		return null
	var anim: Dictionary = art["anim"]
	var cells: Array = anim.get("cells", [])
	if cells.is_empty():
		return null
	var c: Dictionary = cells[0]
	var scale := int(anim.get("scale", 1))
	var atlas := AtlasTexture.new()
	atlas.atlas = ImageTexture.create_from_image(art["image"])
	atlas.region = Rect2(int(c["x"]) * scale, int(c["y"]) * scale, int(c["w"]) * scale, int(c["h"]) * scale)
	return atlas


## The panel at its content's size, in the middle of the screen.
func _fit_panel() -> void:
	_panel.reset_size()
	_panel.position = ((size - _panel.size) / 2.0).round()
