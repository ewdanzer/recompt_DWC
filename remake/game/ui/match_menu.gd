class_name MatchMenu
extends Control
## The day's battles (docs/desenho-remake-batalha.md, "Menus"; docs/plano-remake-batalha.md, task 17). First page: the
## farm's offers of today (FarmCore.offers), each with its name, format, stages, fee and prize; a title won this year is
## marked, and one the farm cannot enter now says why. Second page: the farm's Digimon, those in the team marked, each
## with its strategy (Normal, Special, Support); the opposing team with its pictures; the field. Fight calls
## FarmCore.begin_battle and hands the battle on (battle_started); it is disabled, with the reason, while the farm would
## refuse the team. Controller, keyboard and mouse: up and down walk the list; A (ui_accept) picks, toggles a Digimon or
## turns its strategy; B (ui_cancel) goes back to the list, then closes. b2 (docs/desenho-remake-ordens.md, "Rever"):
## on the list, "Replay the last battle" while FarmCore has one (FarmCore.last_battle).

signal closed
## Fight started a battle: the scene of the battle plays it (FarmCore.finish_battle or abandon_battle ends it).
signal battle_started(battle: BattleCore, offer: Dictionary)
## "Replay the last battle": the battle again (BattleCore.is_replay), for the scene's start_replay.
signal replay_started(battle: BattleCore)

const STRATEGIES := ["normal", "special", "support"]
const LAST_STAGE := 6  ## Mega (STAGE_6)
const STRATEGY_KEYS := {"normal": "STRATEGY_NORMAL", "special": "STRATEGY_SPECIAL", "support": "STRATEGY_SUPPORT"}
## FarmCore's entry refusals (core::EntryRefusal); "stage" reads as the offer's stages.
const REFUSALS := {"no_such_offer": "ENTRY_NO_SUCH_OFFER", "not_today": "ENTRY_NOT_TODAY", "closed": "ENTRY_CLOSED",
		"no_team": "ENTRY_NO_TEAM", "too_many": "ENTRY_TOO_MANY", "repeated": "ENTRY_REPEATED",
		"no_such_digimon": "ENTRY_NO_SUCH_DIGIMON", "is_egg": "ENTRY_IS_EGG", "unwell": "ENTRY_UNWELL",
		"resting": "ENTRY_RESTING", "no_battle_data": "ENTRY_NO_DATA", "no_money": "ENTRY_NO_MONEY",
		"no_data": "ENTRY_NO_DATA", "busy": "ENTRY_BUSY", "not_qualified": "ENTRY_NOT_QUALIFIED"}

@onready var _title: Label = %Title
@onready var _panel: PanelContainer = %Panel
@onready var _offer_scroll: ScrollContainer = %OfferScroll
@onready var _offers: VBoxContainer = %Offers
@onready var _team_page: VBoxContainer = %TeamPage
@onready var _members: VBoxContainer = %Members
@onready var _rivals: HBoxContainer = %Rivals
@onready var _field: Label = %Field
@onready var _hint: Label = %Hint
@onready var _fight: Button = %Fight
@onready var _back: Button = %Back
@onready var _replay: Button = %Replay

var _core: FarmCore
var _page := "offers"
var _list: Array = []  ## FarmCore.offers() when the menu opened
var _offer: Dictionary = {}  ## the offer on the team page
var _team: Array[int] = []  ## the Digimon in the team, in farm order
var _strategy := {}  ## Digimon index -> its strategy
var _names: Array[String] = []  ## the farm's Digimon, by index
var _member_buttons: Array[Button] = []
var _strategy_buttons: Array[Button] = []
var _art: ArtPacks  ## read the first time a rival needs a picture


func _ready() -> void:
	visible = false
	_fight.pressed.connect(fight)
	_back.pressed.connect(back)
	_back.focus_entered.connect(func() -> void: _hint.text = tr("HINT_MATCH_BACK"))
	_fight.focus_entered.connect(func() -> void: _hint.text = _fight.tooltip_text)
	_fight.focus_neighbor_right = _fight.get_path_to(_back)
	_back.focus_neighbor_left = _back.get_path_to(_fight)
	_replay.pressed.connect(replay_last)
	_replay.focus_entered.connect(func() -> void: _hint.text = tr("HINT_REPLAY_LAST"))
	_replay.focus_neighbor_right = _replay.get_path_to(_back)


## Opens the list of today's battles of `core`'s farm.
func open(core: FarmCore) -> void:
	_core = core
	_list = core.offers()
	var digimon: Array = core.snapshot().get("digimon", [])
	_names.clear()
	for d: Dictionary in digimon:
		_names.append(GrowthText.display_name(String(d.get("name", d.get("species", "")))))
	_strategy.clear()
	for i in digimon.size():
		_strategy[i] = "normal"
	visible = true
	_show_offers()


## The texts on the menu: what the player reads.
func shown() -> Dictionary:
	var offers := []
	for child in _offers.get_children():
		if child is Button and not child.is_queued_for_deletion():
			offers.append(child.get_meta("line"))
	var strategies := []
	for i in _strategy_buttons.size():
		strategies.append(_strategy_buttons[i].text)
	var rivals := []
	for child in _rivals.get_children():
		if not child.is_queued_for_deletion():
			rivals.append(child.get_meta("name"))
	return {"page": _page, "title": _title.text, "offers": offers, "offer": String(_offer.get("id", "")),
		"team": Array(_team), "members": Array(_names) if _page == "team" else [], "strategies": strategies,
		"rivals": rivals, "field": _field.text if _page == "team" else "", "fight_disabled": _fight.disabled,
		"hint": _hint.text, "replay_last": _replay.visible}


## "Replay the last battle": FarmCore.replay_battle to replay_started, and the menu closes.
func replay_last() -> void:
	if _core == null or _page != "offers":
		return
	var again := _core.replay_battle()
	if again == null:
		return
	visible = false
	replay_started.emit(again)


## The team page of the offer `id` (one of today's), with the team FarmCore proposes for it.
func choose(id: String) -> void:
	for o: Dictionary in _list:
		if o["id"] == id:
			_offer = o
	if _offer.get("id", "") != id:
		return
	_team.clear()
	for i in _offer.get("team", PackedInt32Array()):
		_team.append(i)
	_page = "team"
	_offer_scroll.visible = false
	_team_page.visible = true
	_fight.visible = true
	_replay.visible = false
	_back.focus_neighbor_left = _back.get_path_to(_fight)
	_title.text = String(_offer["name"])
	_build_members()
	_build_rivals()
	_field.text = tr("FIELD_N") % (int(_offer.get("field", 0)) + 1)  # the field's index, from 0
	_refresh_fight()
	_fit_panel.call_deferred()
	if not _member_buttons.is_empty():
		_member_buttons[0].grab_focus()
	else:
		_back.grab_focus()


## Puts Digimon `index` in the team or takes it out.
func toggle(index: int) -> void:
	if index < 0 or index >= _names.size():
		return
	if _team.has(index):
		_team.erase(index)
	else:
		_team.append(index)
		_team.sort()
	if index < _member_buttons.size():
		_member_buttons[index].set_pressed_no_signal(_team.has(index))
	_refresh_fight()


## Turns Digimon `index`'s strategy: Normal, Special, Support, Normal...
func cycle_strategy(index: int) -> void:
	if not _strategy.has(index):
		return
	_strategy[index] = STRATEGIES[(STRATEGIES.find(_strategy[index]) + 1) % STRATEGIES.size()]
	if index < _strategy_buttons.size():
		_strategy_buttons[index].text = tr(STRATEGY_KEYS[_strategy[index]])
	_refresh_fight()


## Fight: FarmCore.begin_battle with the team and its strategies; the battle goes to battle_started and the menu
## closes. A refusal stays on the button.
func fight() -> void:
	if _core == null or _page != "team":
		return
	var strategies := PackedStringArray()
	for i in _team:
		strategies.append(_strategy.get(i, "normal"))
	var battle: BattleCore
	if _offer.get("event", false):  # its rounds follow on the battle's scene (docs/desenho-remake-campeonato.md)
		battle = _core.begin_event(String(_offer["id"]), PackedInt32Array(_team), strategies)
	else:
		battle = _core.begin_battle(String(_offer["id"]), PackedInt32Array(_team), strategies)
	if battle == null:
		_set_fight(_core.last_error())
		return
	visible = false
	battle_started.emit(battle, _offer)


## B: from the team back to the list, from the list out.
func back() -> void:
	if _page == "team":
		var id := String(_offer.get("id", ""))
		_show_offers()
		for child in _offers.get_children():
			if child is Button and child.get_meta("line")["id"] == id:
				child.grab_focus()
	else:
		close()


func close() -> void:
	if not visible:
		return
	visible = false
	closed.emit()


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		back()
		get_viewport().set_input_as_handled()


func _show_offers() -> void:
	_page = "offers"
	_offer = {}
	_team.clear()
	_title.text = tr("MATCH_TITLE")
	_offer_scroll.visible = true
	_team_page.visible = false
	_fight.visible = false
	_replay.visible = not _core.last_battle().is_empty()
	_replay.text = tr("REPLAY_LAST")
	_back.focus_neighbor_left = _back.get_path_to(_replay if _replay.visible else _fight)
	_back.text = tr("BACK")
	_fight.text = tr("FIGHT")
	_clear(_offers)
	var buttons: Array[Button] = []
	for o: Dictionary in _list:
		var button := Button.new()
		var refusal := _refusal_text(String(o.get("refusal", "")), o)
		var line := _offer_line(o)
		button.text = line if refusal.is_empty() else "%s\n%s" % [line, refusal]
		button.alignment = HORIZONTAL_ALIGNMENT_LEFT
		button.set_meta("line", {"id": o["id"], "text": button.text, "refusal": refusal,
			"won": bool(o.get("won_this_year", false))})
		var id := String(o["id"])
		button.focus_entered.connect(func() -> void:
			_hint.text = refusal if not refusal.is_empty() else tr("HINT_OFFER"))
		button.mouse_entered.connect(button.grab_focus)
		button.pressed.connect(func() -> void: choose(id))
		_offers.add_child(button)
		buttons.append(button)
	if buttons.is_empty():
		var none := Label.new()
		none.text = tr("MATCH_NONE") if _core.last_error().is_empty() else tr("ENTRY_NO_DATA")
		_offers.add_child(none)
	_ring(buttons, _back)
	_fit_panel.call_deferred()
	if not buttons.is_empty():
		buttons[0].grab_focus()
	else:
		_back.grab_focus()
		_hint.text = tr("HINT_MATCH_BACK")


## "Spring Cup · 3 VS 3 · De Baby II a Mega · Inscrição: 100 bits · Prêmio: 1000 bits", and "★" for a title won this
## year. An event: its rounds in place of the fee ("Qualifiers · 3 VS 3 · De Baby II a Mega · 3 lutas · Prêmio: ...").
func _offer_line(o: Dictionary) -> String:
	var parts := PackedStringArray([String(o["name"]), tr("OFFER_FORMAT") % [int(o["team_size"]), int(o["opponents"])],
		_stages(o)])
	if o.get("event", false):
		parts.append(tr("OFFER_ROUNDS") % int(o.get("rounds", 1)))
	else:
		parts.append(tr("OFFER_FEE") % int(o["fee"]))
	parts.append(tr("OFFER_PRIZE") % int(o["prize"]))
	if o.get("won_this_year", false):
		parts.append(tr("OFFER_WON"))
	return " · ".join(parts)


func _stages(o: Dictionary) -> String:
	var low := int(o["min_stage"])
	var high := int(o["max_stage"])
	if low == high:
		return tr("OFFER_STAGE_ONLY") % tr("STAGE_%d" % low)
	if high > LAST_STAGE:  # core::Offer's max_stage 7: no top (the free battle)
		return tr("OFFER_STAGE_FROM") % tr("STAGE_%d" % low)
	return tr("OFFER_STAGES") % [tr("STAGE_%d" % low), tr("STAGE_%d" % high)]


func _refusal_text(refusal: String, o: Dictionary) -> String:
	if refusal.is_empty():
		return ""
	if refusal == "stage":
		return _stages(o)
	return tr(REFUSALS.get(refusal, refusal))


func _build_members() -> void:
	_clear(_members)
	_member_buttons.clear()
	_strategy_buttons.clear()
	for i in _names.size():
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 16)
		var member := Button.new()
		member.toggle_mode = true
		member.text = _names[i]
		member.alignment = HORIZONTAL_ALIGNMENT_LEFT
		member.custom_minimum_size = Vector2(340, 0)
		member.set_pressed_no_signal(_team.has(i))
		member.pressed.connect(func() -> void:
			toggle(i)
			member.set_pressed_no_signal(_team.has(i)))
		member.focus_entered.connect(func() -> void: _hint.text = tr("HINT_MEMBER"))
		member.mouse_entered.connect(member.grab_focus)
		var strategy := Button.new()
		strategy.text = tr(STRATEGY_KEYS[_strategy.get(i, "normal")])
		strategy.custom_minimum_size = Vector2(220, 0)
		strategy.pressed.connect(func() -> void: cycle_strategy(i))
		strategy.focus_entered.connect(func() -> void: _hint.text = tr("HINT_STRATEGY"))
		strategy.mouse_entered.connect(strategy.grab_focus)
		row.add_child(member)
		row.add_child(strategy)
		_members.add_child(row)
		_member_buttons.append(member)
		_strategy_buttons.append(strategy)
	for i in _member_buttons.size():
		_member_buttons[i].focus_neighbor_right = _member_buttons[i].get_path_to(_strategy_buttons[i])
		_strategy_buttons[i].focus_neighbor_left = _strategy_buttons[i].get_path_to(_member_buttons[i])
	_ring(_member_buttons, _fight)
	# the strategy column walks with its row
	for i in _strategy_buttons.size():
		var n := _strategy_buttons.size()
		_strategy_buttons[i].focus_neighbor_top = _strategy_buttons[i].get_path_to(
				_strategy_buttons[i - 1] if i > 0 else _fight)
		_strategy_buttons[i].focus_neighbor_bottom = _strategy_buttons[i].get_path_to(
				_strategy_buttons[i + 1] if i + 1 < n else _fight)


func _build_rivals() -> void:
	_clear(_rivals)
	for r: Dictionary in _offer.get("rivals", []):
		var card := VBoxContainer.new()
		var picture := TextureRect.new()
		picture.custom_minimum_size = Vector2(128, 128)
		picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		picture.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		picture.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
		picture.texture = _picture(String(r["species"]), String(r["sprite_base"]))
		var name := Label.new()
		name.text = GrowthText.display_name(String(r["name"]))
		name.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		card.add_child(picture)
		card.add_child(name)
		card.set_meta("name", name.text)
		_rivals.add_child(card)


func _picture(id: String, sprite_base: String) -> Texture2D:
	if _art == null:
		_art = ArtPacks.new()
		_art.scan()
	var found := _art.first_frame(id, sprite_base, RomCache.cache_dir)
	if found != null:
		return found
	return ImageTexture.create_from_image(DigimonSprite.silhouette_image(Color(0.3, 0.34, 0.44)))


func _refresh_fight() -> void:
	var team := PackedInt32Array(_team)
	_set_fight(_core.can_enter(String(_offer.get("id", "")), team) if _core != null else "no_data")


func _set_fight(refusal: String) -> void:
	_fight.disabled = not refusal.is_empty()
	_fight.tooltip_text = _refusal_text(refusal, _offer) if not refusal.is_empty() else tr("HINT_FIGHT")
	if _fight.has_focus():
		_hint.text = _fight.tooltip_text


## Up and down walk `buttons` and then `last` round; Back sits beside `last`.
func _ring(buttons: Array[Button], last: Button) -> void:
	var ring: Array[Control] = []
	ring.append_array(buttons)
	ring.append(last)
	for i in ring.size():
		ring[i].focus_neighbor_top = ring[i].get_path_to(ring[i - 1])
		ring[i].focus_neighbor_bottom = ring[i].get_path_to(ring[(i + 1) % ring.size()])
	_back.focus_neighbor_top = _back.get_path_to(buttons[-1] if not buttons.is_empty() else last)


## The panel at its content's size (each page has its own), in the middle of the screen.
func _fit_panel() -> void:
	_panel.reset_size()
	_panel.position = ((size - _panel.size) / 2.0).round()


func _clear(box: Container) -> void:
	for child in box.get_children():
		box.remove_child(child)
		child.queue_free()
