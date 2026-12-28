class_name MatchMenu
extends Control
## The day's battles (docs/desenho-remake-batalha.md, "Menus"; docs/plano-remake-batalha.md, task 17). First page: the
## farm's offers of today (FarmCore.offers), each with its name, format, stages, fee and prize; a title won this year is
## marked, and one the farm cannot enter now says why. Second page: the farm's Digimon, those in the team marked, each
## with its strategy (Normal, Special, Support); the opposing team with its pictures; the field. Fight calls
## FarmCore.begin_battle and hands the battle on (battle_started); it is disabled, with the reason, while the farm would
## refuse the team. Controller, keyboard and mouse: up and down walk the list; A (ui_accept) picks, toggles a Digimon or
## turns its strategy; B (ui_cancel) goes back to the list, then closes. b2 (docs/desenho-remake-ordens.md, "Rever"):
## on the list, "Replay the last battle" while FarmCore has one (FarmCore.last_battle), and Rematch while it can be fought. c2 (docs/desenho-remake-treino.md):
## the practice battle's row ends the list; its page puts each Digimon in Blue, Red or neither (A turns it), with its
## strategy, the two teams' summary and the field (A turns it), each picked Digimon marked ▲ or ▼ when the field
## favors or hinders it; Fight calls FarmCore.begin_practice. The friend's battle (docs/desenho-remake-codigos.md): the
## team page with a field to pick and two buttons, one that copies the team's code to the clipboard and one that reads a
## friend's from it; the kept ones (FriendTeams) have a button that goes round them, where pack_remove twice deletes the one
## on the page, and a field with its name; Fight calls FarmCore.begin_friend.

signal closed
## Fight started a battle: the scene of the battle plays it (FarmCore.finish_battle or abandon_battle ends it).
signal battle_started(battle: BattleCore, offer: Dictionary)
## "Replay the last battle": the battle again (BattleCore.is_replay), for the scene's start_replay.
signal replay_started(battle: BattleCore)
## A friend's team was read from its code (entries as an offer's "rivals"), before its pictures are built: the farm
## extracts the sprite sets the cache lacks.
signal rivals_read(rivals: Array)

const STRATEGIES := ["normal", "special", "support"]
const LAST_STAGE := 6  ## Mega (STAGE_6)
const STRATEGY_KEYS := {"normal": "STRATEGY_NORMAL", "special": "STRATEGY_SPECIAL", "support": "STRATEGY_SUPPORT"}
## FarmCore's entry refusals (core::EntryRefusal); "stage" reads as the offer's stages.
const REFUSALS := {"no_such_offer": "ENTRY_NO_SUCH_OFFER", "not_today": "ENTRY_NOT_TODAY", "closed": "ENTRY_CLOSED",
		"no_team": "ENTRY_NO_TEAM", "too_many": "ENTRY_TOO_MANY", "repeated": "ENTRY_REPEATED",
		"no_such_digimon": "ENTRY_NO_SUCH_DIGIMON", "is_egg": "ENTRY_IS_EGG", "unwell": "ENTRY_UNWELL",
		"resting": "ENTRY_RESTING", "no_battle_data": "ENTRY_NO_DATA", "no_money": "ENTRY_NO_MONEY",
		"no_data": "ENTRY_NO_DATA", "busy": "ENTRY_BUSY", "not_qualified": "ENTRY_NOT_QUALIFIED",
		"no_such_field": "ENTRY_NO_SUCH_FIELD", "no_code": "ENTRY_NO_CODE"}
## FarmCore.read_team_code's refusals.
const CODE_REFUSALS := {"empty": "CODE_EMPTY", "not_a_code": "CODE_NOT_ONE", "newer": "CODE_NEWER",
		"damaged": "CODE_DAMAGED", "unknown_species": "CODE_UNKNOWN_SPECIES"}
const MEMBERS_SEEN := 4  ## rows of the farm's Digimon on the page before it scrolls
const PRACTICE_TEAM := 3  ## core::kPracticeTeam
const MARKS := {1: "▲", -1: "▼"}

@onready var _title: Label = %Title
@onready var _panel: PanelContainer = %Panel
@onready var _offer_scroll: ScrollContainer = %OfferScroll
@onready var _offers: VBoxContainer = %Offers
@onready var _team_page: VBoxContainer = %TeamPage
@onready var _member_scroll: ScrollContainer = %MemberScroll
@onready var _members: VBoxContainer = %Members
@onready var _rivals: HBoxContainer = %Rivals
@onready var _field: Label = %Field
@onready var _rivals_label: Label = $Panel/Column/TeamPage/RivalsLabel
@onready var _teams: Label = %Teams
@onready var _field_row: HBoxContainer = %FieldRow
@onready var _field_button: Button = %FieldButton
@onready var _kept_team: Button = %KeptTeam
@onready var _forget_team: Button = %ForgetTeam
@onready var _team_name: WriteField = %TeamName
@onready var _code_buttons: HBoxContainer = %CodeButtons
@onready var _copy_code: Button = %CopyCode
@onready var _paste_code: Button = %PasteCode
@onready var _hint: Label = %Hint
@onready var _fight: Button = %Fight
@onready var _back: Button = %Back
@onready var _replay: Button = %Replay
@onready var _rematch: Button = %Rematch

var _core: FarmCore
var _page := "offers"
var _challenge := false  ## opened on a letter's battle alone (open_challenge)
var _was_paused := false
var _list: Array = []  ## FarmCore.offers() when the menu opened
var _offer: Dictionary = {}  ## the offer on the team page
var _team: Array[int] = []  ## the Digimon in the team, in farm order
var _strategy := {}  ## Digimon index -> its strategy
var _names: Array[String] = []  ## the farm's Digimon, by index
var _member_buttons: Array[Button] = []
var _strategy_buttons: Array[Button] = []
var _last_offer := ""  ## the one last in focus on the list (docs/desenho-remake-cursor.md)
var _art: ArtPacks  ## read the first time a rival needs a picture
var _blue: Array[int] = []  ## the practice's teams, in farm order
var _red: Array[int] = []
var _practice_field := 0  ## the practice's field, from 0
var _friend_code := ""  ## the friend's team on the page
var _gift := ""  ## whom beating it brings by letter, when it is a famous team (FarmCore.read_team_code)
## The friends' teams pasted before; the tests put their own.
var friends := FriendTeams.new()
var _forgetting := -1  ## when the team on the page was asked to go (ticks); -1: not asked
var _asked := {}  ## the codes whose pictures were asked for (rivals_read)
## The clipboard, for the tests to put another in its place.
var read_clipboard := func() -> String: return DisplayServer.clipboard_get()
var write_clipboard := func(text: String) -> void: DisplayServer.clipboard_set(text)
var _marks := PackedInt32Array()  ## FarmCore.field_marks of the practice's field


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
	_rematch.pressed.connect(rematch)
	_rematch.focus_entered.connect(func() -> void: _hint.text = tr("HINT_REMATCH"))
	_rematch.focus_neighbor_left = _rematch.get_path_to(_replay)
	_rematch.focus_neighbor_right = _rematch.get_path_to(_back)
	_field_button.pressed.connect(cycle_field)
	_field_button.focus_entered.connect(func() -> void: _hint.text = Settings.say("HINT_PRACTICE_FIELD"))
	_field_button.mouse_entered.connect(_on_hover.bind(_field_button))
	# the ends of the rows stay where they are: the farm is behind, with buttons of its own
	for button: Button in [_field_button, _copy_code]:
		button.focus_neighbor_left = button.get_path_to(button)
	for button: Control in [_field_button, _team_name, _paste_code]:
		button.focus_neighbor_right = button.get_path_to(button)
	_kept_team.pressed.connect(next_kept)
	_kept_team.focus_entered.connect(_say_kept)
	_kept_team.focus_exited.connect(func() -> void: _forgetting = -1)
	_kept_team.gui_input.connect(func(event: InputEvent) -> void:
		if event.is_action_pressed("pack_remove"):
			_kept_team.accept_event()
			forget_kept())
	_forget_team.pressed.connect(func() -> void:
		_kept_team.grab_focus()
		if _forgetting < 0 or Time.get_ticks_msec() - _forgetting > 400:  # not a double click
			forget_kept())
	_team_name.focus_entered.connect(func() -> void: _hint.text = Settings.say("HINT_TEAM_NAME"))
	_team_name.editing_toggled.connect(func(writing: bool) -> void:
		if not writing:
			_keep_name())
	_team_name.focus_neighbor_left = _team_name.get_path_to(_kept_team)
	_kept_team.focus_neighbor_right = _kept_team.get_path_to(_team_name)
	_kept_team.mouse_entered.connect(_on_hover.bind(_kept_team))
	_kept_team.focus_neighbor_left = _kept_team.get_path_to(_field_button)
	_copy_code.pressed.connect(copy_code)
	_paste_code.pressed.connect(paste_code)
	_copy_code.focus_entered.connect(func() -> void: _hint.text = tr("HINT_COPY_CODE"))
	_paste_code.focus_entered.connect(func() -> void: _hint.text = tr("HINT_PASTE_CODE"))
	for button: Button in [_copy_code, _paste_code]:
		button.mouse_entered.connect(_on_hover.bind(button))
	_copy_code.focus_neighbor_right = _copy_code.get_path_to(_paste_code)
	_paste_code.focus_neighbor_left = _paste_code.get_path_to(_copy_code)


## The mouse over a button takes the focus there, unless the player is writing.
func _on_hover(control: Control) -> void:
	if not _team_name.is_editing():
		control.grab_focus()


## Opens the list of today's battles of `core`'s farm.
func open(core: FarmCore) -> void:
	_core = core
	_challenge = false
	_list = core.offers()
	_read_farm()
	visible = true
	_show_offers()


## The team page of a letter's battle (docs/desenho-remake-cartas.md): `offer` as in FarmCore.mail. The farm's clock
## waits, for the letter's time runs; going back closes the menu and keeps the letter.
func open_challenge(core: FarmCore, offer: Dictionary) -> void:
	_core = core
	_challenge = true
	_was_paused = core.paused
	core.paused = true
	_list = [offer]
	_read_farm()
	visible = true
	_fight.text = tr("FIGHT")
	_back.text = tr("BACK")
	choose(String(offer["id"]))


func _read_farm() -> void:
	var digimon: Array = _core.snapshot().get("digimon", [])
	_names.clear()
	for d: Dictionary in digimon:
		_names.append(GrowthText.display_name(String(d.get("name", d.get("species", "")))))
	_strategy.clear()
	for i in digimon.size():
		_strategy[i] = "normal"
	_member_buttons.clear()  # the last page's, of the farm as it was
	_strategy_buttons.clear()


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
	var practice := _page == "practice"
	var with_friend := _page == "friend"
	var marks := []
	if practice or with_friend:
		for i in _names.size():
			marks.append(_mark(i))
	return {"page": _page, "title": _title.text, "offers": offers, "offer": String(_offer.get("id", "")),
		"team": Array(_team), "members": Array(_names) if _page == "team" or practice or with_friend else [],
		"strategies": strategies, "rivals": rivals, "field": _field.text if _page == "team" else "",
		"fight_disabled": _fight.disabled, "hint": _hint.text, "replay_last": _replay.visible,
		"rematch": _rematch.text if _rematch.visible else "",
		"blue": Array(_blue) if practice else [], "red": Array(_red) if practice else [],
		"practice_field": _field_button.text if practice else "", "marks": marks,
		"teams": _teams.text if practice else "", "code": _teams.text if with_friend else "",
		"field_button": _field_button.text if practice or with_friend else ""}


## "Replay the last battle": FarmCore.replay_battle to replay_started, and the menu closes.
func replay_last() -> void:
	if _core == null or _page != "offers":
		return
	var again := _core.replay_battle()
	if again == null:
		return
	visible = false
	replay_started.emit(again)


## Rematch: FarmCore.rematch to battle_started, with the offer of today it is of, and the menu closes.
func rematch() -> void:
	var offer := _rematch_offer()
	if _page != "offers" or offer.is_empty():
		return
	var again := _core.rematch()
	if again == null:
		_show_offers()
		_hint.text = tr("NO_REMATCH") % _refusal_text(_core.last_error(), offer)
		return
	visible = false
	battle_started.emit(again, offer)


## The offer on the list the last battle was of, when it can be fought again now; else {}. An event is entered from its
## row, and a letter's challenge is once.
func _rematch_offer() -> Dictionary:
	if _core == null or _core.last_battle().is_empty() or not _core.rematch_refusal().is_empty():
		return {}
	for o: Dictionary in _list:
		if o["id"] == _core.last_battle()["offer"] and not o.get("event", false):
			return o
	return {}


## The team page of the offer `id` (one of today's), with the team FarmCore proposes for it.
func choose(id: String) -> void:
	for o: Dictionary in _list:
		if o["id"] == id:
			_offer = o
	if _offer.get("id", "") != id:
		return
	if not _challenge:
		_last_offer = id
	if _offer.get("practice", false):
		_open_practice()
		return
	_show_practice_nodes(false)
	var with_friend: bool = _offer.get("friend", false)
	_team.clear()
	for i in _offer.get("team", PackedInt32Array()):
		_team.append(i)
	_page = "friend" if with_friend else "team"
	_offer_scroll.visible = false
	_team_page.visible = true
	_fight.visible = true
	_replay.visible = false
	_rematch.visible = false
	_back.focus_neighbor_left = _back.get_path_to(_fight)
	_title.text = tr("MATCH_FRIEND") if with_friend else String(_offer["name"])
	if with_friend:
		_open_friend()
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
	_team_changed()


## Turns Digimon `index`'s strategy: Normal, Special, Support, Normal...
func cycle_strategy(index: int) -> void:
	if not _strategy.has(index):
		return
	_strategy[index] = STRATEGIES[(STRATEGIES.find(_strategy[index]) + 1) % STRATEGIES.size()]
	if index < _strategy_buttons.size():
		_strategy_buttons[index].text = tr(STRATEGY_KEYS[_strategy[index]])
	_team_changed()


## The practice's team button of Digimon `index`: out, Blue, Red, out..., a full team (PRACTICE_TEAM) skipped.
func cycle_team(index: int) -> void:
	if _page != "practice" or index < 0 or index >= _names.size():
		return
	var at := "blue" if _blue.has(index) else ("red" if _red.has(index) else "out")
	_blue.erase(index)
	_red.erase(index)
	var after: Array = {"out": ["blue", "red"], "blue": ["red"], "red": []}[at]
	for team: String in after:
		var members: Array[int] = _blue if team == "blue" else _red
		if members.size() < PRACTICE_TEAM:
			members.append(index)
			members.sort()
			break
	_refresh_practice()


## The practice's field: the next one of the table, round.
func cycle_field() -> void:
	if (_page != "practice" and _page != "friend") or _core == null:
		return
	_practice_field = (_practice_field + 1) % maxi(1, int(_offer.get("fields", 1)))
	_marks = _core.field_marks(_practice_field)
	if _page == "friend":
		_refresh_friend()
	else:
		_refresh_practice()


## "Copy my team's code": the team picked, with its strategies, on the clipboard.
func copy_code() -> void:
	if _core == null or _page != "friend":
		return
	var code := _core.team_code(PackedInt32Array(_team), _strategies(_team))
	if code.is_empty():
		_teams.text = tr("CODE_NO_TEAM")
		return
	write_clipboard.call(code)
	_teams.text = tr("CODE_COPIED")


## "Paste a friend's code": the clipboard's team takes the friend's place; a text that is no good says why and leaves
## the one there.
func paste_code() -> void:
	if _core == null or _page != "friend":
		return
	var code: String = read_clipboard.call()
	var read := _core.read_team_code(code)
	var refusal := String(read["refusal"])
	if refusal.is_empty():
		friends.keep(code)
		_put_friend(code, read)
	else:
		_teams.text = tr(CODE_REFUSALS.get(refusal, "ENTRY_NO_DATA"))
	_refresh_fight()
	_fit_panel.call_deferred()


## `read` is what FarmCore.read_team_code says of `code`.
func _put_friend(code: String, read: Dictionary) -> void:
	var rivals: Array = read["rivals"]
	_friend_code = code
	_gift = read["gift"]
	_offer["rivals"] = rivals
	if not code.is_empty() and not _asked.has(FriendTeams.plain(code)):
		_ask_pictures(code, rivals)
	_build_rivals()
	_teams.text = _friend_line()
	_show_kept()


func _ask_pictures(code: String, rivals: Array) -> void:
	_asked[FriendTeams.plain(code)] = true
	rivals_read.emit(rivals)


## The kept team after the one on the page, round.
func next_kept() -> void:
	var kept := _kept_codes()
	if _core == null or _page != "friend" or kept.is_empty():
		return
	_forgetting = -1
	var code := kept[(kept.find(FriendTeams.plain(_friend_code)) + 1) % kept.size()]
	_put_friend(code, _core.read_team_code(code))
	_refresh_fight()
	_fit_panel.call_deferred()
	if _kept_team.has_focus():
		_say_kept()


func _say_kept() -> void:
	_hint.text = Settings.say("HINT_KEPT_TEAM" if _kept_codes().size() > 1 else "HINT_KEPT_ONE")


## Asks, and the second time the team on the page is no longer kept: the one after it takes its place, or none.
func forget_kept() -> void:
	var at := _kept_codes().find(FriendTeams.plain(_friend_code))
	if _page != "friend" or at < 0:
		return
	if _forgetting < 0:
		_forgetting = Time.get_ticks_msec()
		var name := friends.name_of(_friend_code)
		_hint.text = tr("KEPT_FORGET") % (tr("KEPT_THIS") if name.is_empty() else name)
		return
	friends.forget(_friend_code)
	_forgetting = -1
	var kept := _kept_codes()
	if kept.is_empty():
		_paste_code.grab_focus()
		_put_friend("", {"rivals": [], "gift": ""})
	else:
		var code := kept[at % kept.size()]
		_put_friend(code, _core.read_team_code(code))
	_hint.text = tr("KEPT_FORGOTTEN")
	_refresh_fight()
	_fit_panel.call_deferred()


func _keep_name() -> void:
	if _friend_code.is_empty() or _team_name.text == friends.name_of(_friend_code):
		return
	friends.rename(_friend_code, _team_name.text)
	_team_name.put(friends.name_of(_friend_code))


## Those this game can read now.
func _kept_codes() -> PackedStringArray:
	var out := PackedStringArray()
	for code in friends.codes:
		if String(_core.read_team_code(code)["refusal"]).is_empty():
			out.append(code)
	return out


func _show_kept() -> void:
	var kept := _kept_codes()
	var at := kept.find(FriendTeams.plain(_friend_code))
	for node: Control in [_kept_team, _forget_team, _team_name]:
		node.visible = at >= 0
	_team_name.put(friends.name_of(_friend_code))
	_team_name.placeholder_text = tr("KEPT_NAME")
	_field_button.focus_neighbor_right = _field_button.get_path_to(_kept_team if _kept_team.visible else _field_button)
	_kept_team.text = tr("KEPT_TEAM") % [at + 1, kept.size()]
	_paste_code.focus_neighbor_top = _paste_code.get_path_to(_kept_team if _kept_team.visible else _field_button)


## What the page says of the friend's team: what it is for, that it is there, or that it is a famous one.
func _friend_line() -> String:
	if _friend_code.is_empty():
		return tr("CODE_ABOUT")
	return tr("CODE_PASTED") if _gift.is_empty() else tr("CODE_FAMOUS") % GrowthText.display_name(_gift)


## The code copied is not this team's any more.
func _team_changed() -> void:
	if _page == "friend":
		_teams.text = _friend_line()
	_refresh_fight()


func _strategies(team: Array[int]) -> PackedStringArray:
	var out := PackedStringArray()
	for i in team:
		out.append(_strategy.get(i, "normal"))
	return out


## Fight: FarmCore.begin_battle with the team and its strategies; the battle goes to battle_started and the menu
## closes. A refusal stays on the button.
func fight() -> void:
	if _core == null or not _page in ["team", "practice", "friend"]:
		return
	var strategies := _strategies(_team)
	var battle: BattleCore
	if _page == "practice":
		battle = _core.begin_practice(PackedInt32Array(_blue), PackedInt32Array(_red), _strategies(_blue),
				_strategies(_red), _practice_field)
	elif _page == "friend":
		battle = _core.begin_friend(PackedInt32Array(_team), strategies, _friend_code, _practice_field)
	elif _offer.get("event", false):  # its rounds follow on the battle's scene (docs/desenho-remake-campeonato.md)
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
	if _challenge:
		close()
	elif _page != "offers":
		Sound.ui("back")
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
	if _challenge:
		_core.paused = _was_paused
	closed.emit()


func _input(event: InputEvent) -> void:
	if visible and _team_name.writes(event):
		get_viewport().set_input_as_handled()
	elif visible and event.is_action_pressed("ui_cancel"):
		if _team_name.is_editing():
			_team_name.put(friends.name_of(_friend_code))
			_team_name.unedit()
		else:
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
	var again := _rematch_offer()
	_rematch.visible = not again.is_empty()
	var fee := int(again.get("fee", 0))
	_rematch.text = tr("REMATCH_FEE") % fee if fee > 0 else tr("REMATCH")
	_replay.focus_neighbor_right = _replay.get_path_to(_rematch if _rematch.visible else _back)
	_back.focus_neighbor_left = _back.get_path_to(_rematch if _rematch.visible else _replay if _replay.visible else _fight)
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
			_last_offer = id
			_hint.text = refusal if not refusal.is_empty() else tr("HINT_OFFER"))
		button.mouse_entered.connect(_on_hover.bind(button))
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
		var at := 0
		for i in buttons.size():
			if buttons[i].get_meta("line")["id"] == _last_offer:
				at = i
		buttons[at].grab_focus()
		MenuFocus.show_row(buttons[at])
	else:
		_back.grab_focus()
		_hint.text = tr("HINT_MATCH_BACK")


## "Spring Cup · 3 VS 3 · De Baby II a Mega · Inscrição: 100 bits · Prêmio: 1000 bits", and "★" for a title won this
## year. An event: its rounds in place of the fee ("Qualifiers · 3 VS 3 · De Baby II a Mega · 3 lutas · Prêmio: ...").
func _offer_line(o: Dictionary) -> String:
	if o.get("practice", false):
		return "%s · %s" % [tr("MATCH_PRACTICE"), tr("MATCH_PRACTICE_LINE")]
	if o.get("friend", false):
		return "%s · %s" % [tr("MATCH_FRIEND"), tr("MATCH_FRIEND_LINE")]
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
	if refusal == "no_team" and o.get("practice", false):
		return tr("PRACTICE_NO_TEAM")
	return tr(REFUSALS.get(refusal, refusal))


func _build_members() -> void:
	_clear(_members)
	_member_buttons.clear()
	_strategy_buttons.clear()
	for i in _names.size():
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 16)
		var member := Button.new()
		member.alignment = HORIZONTAL_ALIGNMENT_LEFT
		member.custom_minimum_size = Vector2(340, 0)
		if _page == "practice":  # the team button: out, Blue, Red ("Name ▲ · Vermelho" fits, the strategies in line)
			member.custom_minimum_size = Vector2(440, 0)
			member.pressed.connect(func() -> void: cycle_team(i))
			member.focus_entered.connect(func() -> void: _hint.text = Settings.say("HINT_PRACTICE_TEAM"))
		else:
			member.toggle_mode = true
			member.text = _names[i]
			member.set_pressed_no_signal(_team.has(i))
			member.pressed.connect(func() -> void:
				toggle(i)
				member.set_pressed_no_signal(_team.has(i)))
			member.focus_entered.connect(func() -> void: _hint.text = tr("HINT_MEMBER"))
		member.mouse_entered.connect(_on_hover.bind(member))
		var strategy := Button.new()
		strategy.text = tr(STRATEGY_KEYS[_strategy.get(i, "normal")])
		strategy.custom_minimum_size = Vector2(220, 0)
		strategy.pressed.connect(func() -> void: cycle_strategy(i))
		strategy.focus_entered.connect(func() -> void: _hint.text = tr("HINT_STRATEGY"))
		strategy.mouse_entered.connect(_on_hover.bind(strategy))
		row.add_child(member)
		row.add_child(strategy)
		_members.add_child(row)
		_member_buttons.append(member)
		_strategy_buttons.append(strategy)
	for i in _member_buttons.size():
		_member_buttons[i].focus_neighbor_right = _member_buttons[i].get_path_to(_strategy_buttons[i])
		_strategy_buttons[i].focus_neighbor_left = _strategy_buttons[i].get_path_to(_member_buttons[i])
	var walk: Array[Button] = []
	walk.append_array(_member_buttons)
	if _page == "practice":
		walk.append(_field_button)
	elif _page == "friend":
		walk.append_array([_field_button, _copy_code])
	_ring(walk, _fight)
	if _page == "friend":  # beside Copy: the same way up and down
		_kept_team.focus_neighbor_top = _kept_team.get_path_to(walk[-3]) if walk.size() > 2 else _kept_team.get_path_to(_fight)
		_kept_team.focus_neighbor_bottom = _kept_team.get_path_to(_paste_code)
		_team_name.focus_neighbor_top = _team_name.get_path_to(_kept_team.get_node(_kept_team.focus_neighbor_top))
		_team_name.focus_neighbor_bottom = _team_name.get_path_to(_paste_code)
		_paste_code.focus_neighbor_bottom = _paste_code.get_path_to(_fight)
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
	if _page == "practice":
		_set_fight(_core.can_practice(PackedInt32Array(_blue), PackedInt32Array(_red), _practice_field)
			if _core != null else "no_data")
		return
	var team := PackedInt32Array(_team)
	if _page == "friend":
		_set_fight(_core.can_friend(team, _friend_code, _practice_field) if _core != null else "no_data")
		_refresh_friend_names()
		return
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
	var rows := _members.get_children().slice(0, MEMBERS_SEEN)
	var tall := float(maxi(0, rows.size() - 1) * _members.get_theme_constant("separation"))
	for row: Control in rows:
		tall += row.get_combined_minimum_size().y
	_member_scroll.custom_minimum_size.y = tall
	_panel.reset_size()
	_panel.position = ((size - _panel.size) / 2.0).round()


func _clear(box: Container) -> void:
	for child in box.get_children():
		box.remove_child(child)
		child.queue_free()


## The practice's page: the teams FarmCore proposes (its entry's "blue" and "red"), field 0.
func _open_practice() -> void:
	_blue.assign(Array(_offer.get("blue", PackedInt32Array())))
	_red.assign(Array(_offer.get("red", PackedInt32Array())))
	_practice_field = 0
	_marks = _core.field_marks(_practice_field) if _core != null else PackedInt32Array()
	_page = "practice"
	_offer_scroll.visible = false
	_team_page.visible = true
	_fight.visible = true
	_replay.visible = false
	_rematch.visible = false
	_back.focus_neighbor_left = _back.get_path_to(_fight)
	_title.text = tr("MATCH_PRACTICE")
	_show_practice_nodes(true)
	_build_members()
	_refresh_practice()
	_fit_panel.call_deferred()
	if not _member_buttons.is_empty():
		_member_buttons[0].grab_focus()
	else:
		_back.grab_focus()


## The friend's page: the team page with the friend's team (the one last seen here, or the last kept), a field to pick and the code's buttons.
func _open_friend() -> void:
	var kept := _kept_codes()
	if not kept.has(FriendTeams.plain(_friend_code)):  # none yet, or another window of the game deleted it
		_friend_code = kept[0] if not kept.is_empty() else ""
	var read := _core.read_team_code(_friend_code)
	_offer["rivals"] = read["rivals"]
	if String(read["refusal"]) != "":
		_friend_code = ""
	else:
		_ask_pictures(_friend_code, read["rivals"])
	_practice_field = 0
	_marks = _core.field_marks(_practice_field)
	_field.visible = false
	_field_row.visible = true
	_show_kept()
	_code_buttons.visible = true
	_teams.visible = true
	_gift = read["gift"]
	_teams.text = _friend_line()
	_refresh_friend()


func _refresh_friend() -> void:
	_field_button.text = tr("FIELD_N") % (_practice_field + 1)
	_refresh_fight()


## The team's names, each picked one with the field's mark.
func _refresh_friend_names() -> void:
	for i in _member_buttons.size():
		var mark := _mark(i)
		_member_buttons[i].text = _names[i] if mark.is_empty() else "%s %s" % [_names[i], mark]


## The team page's own nodes (the opponents and the field's line) or the practice's (the teams and the field button).
func _show_practice_nodes(practice: bool) -> void:
	_rivals_label.visible = not practice
	_rivals.visible = not practice
	_field.visible = not practice
	_teams.visible = practice
	_field_row.visible = practice
	for node: Control in [_kept_team, _forget_team, _team_name]:
		node.visible = false
	_field_button.focus_neighbor_right = _field_button.get_path_to(_field_button)
	_code_buttons.visible = false


## The practice's texts: each team button ("Koromon ▲ · Azul"), the summary, the field and Fight.
func _refresh_practice() -> void:
	for i in _member_buttons.size():
		var team := tr("PRACTICE_BLUE") if _blue.has(i) else (tr("PRACTICE_RED") if _red.has(i) else tr("PRACTICE_OUT"))
		var mark := _mark(i)
		_member_buttons[i].text = "%s%s · %s" % [_names[i], "" if mark.is_empty() else " " + mark, team]
	_teams.text = tr("PRACTICE_TEAMS") % [_team_names(_blue), _team_names(_red)]
	_field_button.text = tr("FIELD_N") % (_practice_field + 1)
	_refresh_fight()


## "▲" or "▼" for a picked Digimon the practice's field favors or hinders; "" otherwise.
func _mark(i: int) -> String:
	var picked := _team.has(i) if _page == "friend" else (_blue.has(i) or _red.has(i))
	if not picked or i >= _marks.size():
		return ""
	return MARKS.get(_marks[i], "")


func _team_names(team: Array[int]) -> String:
	if team.is_empty():
		return "—"
	var names := PackedStringArray()
	for i in team:
		names.append(_names[i] if i < _names.size() else "?")
	return ", ".join(names)
