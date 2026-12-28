class_name GuidePanel
extends Control
## The evolution guide (docs/desenho-remake-ciclo-treino.md, "Guia", in the spirit of Cyber Sleuth): a card per path
## of the species, in the order they are tried. A card shows the target's sprite and name once the farm has seen it
## (else a plain silhouette, which gives nothing away, and "???"; a seen target whose art is not in a pack or the ROM
## cache keeps the silhouette: the guide extracts nothing), each requirement with the Digimon's value and the minimum once the path was walked
## or the requirement met (else "??"), "default" and "Needs rank N". Choosing a seen card shows its own paths; Back
## goes to the previous stage, and from the first one closes.
## Five cards fit across the panel (the most paths a species of the base layer has); more scroll sideways.
## Controller, keyboard and mouse: left and right walk the cards, down goes to Back; ui_accept or a click chooses.

signal closed
## Two Digimon became one: where it is now, and where the other was.
signal fused(index: int, gone: int)

const CARD_WIDTH := 276
## The line under the title by what the deadline brings (FarmCore.guide's "deadline_outcome").
const DEADLINE_TEXT := {"evolve": "GUIDE_DEADLINE", "lose": "GUIDE_DEADLINE_LOSE", "extend": "GUIDE_DEADLINE_EXTEND",
		"blocked": "GUIDE_DEADLINE_BLOCKED"}

@onready var _panel: PanelContainer = %Panel
@onready var _title: Label = %Title
@onready var _deadline: Label = %Deadline
@onready var _cards: HBoxContainer = %Cards
@onready var _empty: Label = %Empty
@onready var _hint: Label = %Hint
@onready var _back: Button = %Back
@onready var _fusions: Button = %Fusions
@onready var _fusion_panel: FusionPanel = %FusionPanel
@onready var _album: Button = %Album
@onready var _album_panel: AlbumPanel = %AlbumPanel

var _core: FarmCore
var _digimon := 0
var _stack: PackedStringArray = []  ## the species walked to, the first one at the bottom
var _view := {}  ## FarmCore.guide of the species on top
var _shown: Array[Dictionary] = []  ## each card as the player reads it
var _art: ArtPacks  ## read the first time a seen card needs its art
var _silhouette_texture: Texture2D


func _ready() -> void:
	visible = false
	_back.pressed.connect(back)
	_fusions.focus_neighbor_right = _fusions.get_path_to(_back)
	_fusions.focus_entered.connect(func() -> void: _hint.text = tr("HINT_FUSIONS"))
	_fusions.pressed.connect(func() -> void:
		_panel.visible = false  # nothing of it shows around the other
		_fusion_panel.open(_core, _digimon))
	_fusion_panel.closed.connect(func() -> void:
		_panel.visible = true
		_fusions.grab_focus())
	_fusion_panel.fused.connect(func(index: int, gone: int) -> void:
		visible = false
		fused.emit(index, gone))
	_album.focus_neighbor_right = _album.get_path_to(_fusions)
	_fusions.focus_neighbor_left = _fusions.get_path_to(_album)
	_album.focus_entered.connect(func() -> void: _hint.text = tr("HINT_ALBUM"))
	_album.pressed.connect(func() -> void:
		_panel.visible = false
		_album_panel.open(_core, _stack[-1]))
	_album_panel.closed.connect(func() -> void:
		_name_album()
		_panel.visible = true
		_album.grab_focus())
	_album_panel.chosen.connect(func(species: String) -> void:
		_panel.visible = true
		_stack.resize(1)  # Back is one step, however many were chosen
		if species != _stack[0]:
			_stack.append(species)
		_show())
	_back.focus_entered.connect(func() -> void: _hint.text = tr("HINT_GUIDE_BACK"))


## The guide of farm.digimon[digimon_index]: its own species, or `species` ("" = its own).
func open(core: FarmCore, digimon_index: int, species := "") -> void:
	_core = core
	_digimon = digimon_index
	_back.text = tr("BACK")
	_fusions.text = tr("FUSIONS")
	_fusions.visible = not core.fusions().is_empty()
	_back.focus_neighbor_left = _back.get_path_to(_fusions if _fusions.visible else _album)
	_album.focus_neighbor_right = _album.get_path_to(_fusions if _fusions.visible else _back)
	_stack = PackedStringArray([species if not species.is_empty() else String(core.guide(digimon_index, "")["species"])])
	_panel.visible = true
	visible = true
	_show()


## The Database's button tells when a prize waits there.
func _name_album() -> void:
	_album.text = tr("ALBUM_WAITS" if _core.album_prize().get("ready", false) else "ALBUM")


## Where the guide's panel is, in the canvas's coordinates.
func panel_rect() -> Rect2:
	return _panel.get_global_rect()


func title_text() -> String:
	return _title.text


func deadline_text() -> String:
	return _deadline.text


func empty_text() -> String:
	return _empty.text if _empty.visible else ""


## The cards as the player reads them (a copy): {"name", "seen", "lines", "chips", "picture" ("sprite" or
## "silhouette")}.
func cards() -> Array[Dictionary]:
	return _shown.duplicate(true)


## Chooses card `index`: a seen target shows its own paths; an unseen one only says so.
func choose(index: int) -> void:
	var paths: Array = _view.get("paths", [])
	if index < 0 or index >= paths.size():
		return
	if not paths[index]["seen"]:
		_hint.text = tr("HINT_CARD_UNSEEN")
		return
	_stack.append(String(paths[index]["to"]))
	_show()


func back() -> void:
	if _stack.size() > 1:
		Sound.ui("back")
		_stack.remove_at(_stack.size() - 1)
		_show()
	else:
		close()


func close() -> void:
	if not visible:
		return
	visible = false
	closed.emit()


func _input(event: InputEvent) -> void:
	if visible and not _fusion_panel.visible and not _album_panel.visible and event.is_action_pressed("ui_cancel"):
		back()
		get_viewport().set_input_as_handled()


func _show() -> void:
	_name_album()
	var species := _stack[-1]
	_view = _core.guide(_digimon, species)
	_title.text = tr("GUIDE_TITLE") % GrowthText.display_name(String(_view.get("name", species)))
	var deadline: Variant = _view.get("deadline")
	_deadline.text = ""
	if deadline is Dictionary:
		var minute := int(deadline["minute_of_day"])
		var key: String = DEADLINE_TEXT.get(String(_view.get("deadline_outcome", "evolve")), "GUIDE_DEADLINE")
		_deadline.text = tr(key) % [int(deadline["day"]), minute / 60, minute % 60]
	_deadline.visible = not _deadline.text.is_empty()
	for child in _cards.get_children():
		_cards.remove_child(child)
		child.queue_free()
	_shown.clear()
	var nodes: Array[Control] = []
	var paths: Array = _view.get("paths", [])
	for i in paths.size():
		var card := _card(paths[i], i)
		_cards.add_child(card)
		nodes.append(card)
	_empty.text = tr("GUIDE_NO_PATHS")
	_empty.visible = paths.is_empty()
	for i in nodes.size():
		nodes[i].focus_neighbor_left = nodes[i].get_path_to(nodes[i - 1])
		nodes[i].focus_neighbor_right = nodes[i].get_path_to(nodes[(i + 1) % nodes.size()])
		nodes[i].focus_neighbor_bottom = nodes[i].get_path_to(_back)
	if not nodes.is_empty():
		_back.focus_neighbor_top = _back.get_path_to(nodes[0])
		_fusions.focus_neighbor_top = _fusions.get_path_to(nodes[0])
		_album.focus_neighbor_top = _album.get_path_to(nodes[0])
		nodes[0].grab_focus()
	else:
		for button: Button in [_back, _fusions, _album]:
			button.focus_neighbor_top = NodePath()
		_back.grab_focus()


func _card(path: Dictionary, index: int) -> PanelContainer:
	var seen: bool = path["seen"]
	var name := GrowthText.display_name(String(path["name"])) if seen else tr("UNKNOWN_NAME")
	var lines := PackedStringArray()
	for line in path["requirements"]:
		lines.append(GrowthText.requirement_line(line))
	var chips := PackedStringArray()
	if path["is_default"]:
		chips.append(tr("DEFAULT_PATH"))
	if path["taken"]:
		chips.append(tr("TAKEN_PATH"))
	if path.get("pulled", false):
		chips.append(tr("PULLED_PATH"))
	if path["needs_rank"] != null:
		chips.append(tr("NEEDS_RANK") % int(path["needs_rank"]))
	_shown.append({"name": name, "seen": seen, "lines": Array(lines), "chips": Array(chips)})

	var card := PanelContainer.new()
	card.theme_type_variation = &"StatRow"
	card.focus_mode = Control.FOCUS_ALL
	card.mouse_filter = Control.MOUSE_FILTER_STOP
	card.custom_minimum_size = Vector2(CARD_WIDTH, 0)
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 6)
	card.add_child(column)
	var picture := TextureRect.new()
	picture.custom_minimum_size = Vector2(0, 120)
	picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	picture.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	picture.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	picture.texture = _picture(String(path["to"]), String(path["sprite_base"])) if seen else null
	_shown[-1]["picture"] = "sprite" if picture.texture != null else "silhouette"
	if picture.texture == null:
		picture.texture = _silhouette()
	column.add_child(picture)
	var title := Label.new()
	title.text = name
	title.theme_type_variation = &"Title"
	title.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	title.custom_minimum_size.x = CARD_WIDTH - 24
	column.add_child(title)
	for chip in chips:
		var c := Label.new()
		c.text = chip
		c.theme_type_variation = &"Chip"
		column.add_child(c)
	for line in lines:
		var l := Label.new()
		l.text = line
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		l.custom_minimum_size.x = CARD_WIDTH - 24
		column.add_child(l)
	card.focus_entered.connect(func() -> void:
		card.theme_type_variation = &"StatRowFocused"
		_hint.text = tr("HINT_CARD_SEEN") if seen else tr("HINT_CARD_UNSEEN"))
	card.focus_exited.connect(func() -> void: card.theme_type_variation = &"StatRow")
	card.mouse_entered.connect(card.grab_focus)
	card.gui_input.connect(func(event: InputEvent) -> void:
		var click: bool = event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT
		if click or event.is_action_pressed("ui_accept"):
			choose(index)
			card.accept_event())
	return card


func _silhouette() -> Texture2D:
	if _silhouette_texture == null:
		_silhouette_texture = ImageTexture.create_from_image(DigimonSprite.silhouette_image(Color(0.3, 0.34, 0.44)))
	return _silhouette_texture


## The first frame of the species' art from a pack or the ROM cache (never extracted here); null without one.
func _picture(id: String, sprite_base: String) -> Texture2D:
	if _art == null:
		_art = ArtPacks.new()
		_art.scan()
	return _art.first_frame(id, sprite_base, RomCache.cache_dir)
