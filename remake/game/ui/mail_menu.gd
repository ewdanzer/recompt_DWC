class_name MailMenu
extends Control
## The letters (docs/desenho-remake-cartas.md, "Na tela"; docs/plano-remake-cartas.md, task 5): on the left who wrote
## and how long each letter waits, on the right the chosen one, what it brings and its answers. Showing a letter is
## reading it. The farm's clock waits while the box is open, and closing it takes away the plain letters already read.
## Controller and keyboard: up and down walk the letters, A (ui_accept) goes to the letter's button and A again answers,
## B (ui_cancel) closes. With the mouse, a click on a row shows it and the buttons answer.

signal closed
## "Choose the team": the letter's battle, for the match menu; the letter stays until it is fought.
signal challenge_accepted(offer: Dictionary)
signal sold(index: int)  ## the Digimon that left, by its place in the farm before that

const REFUSALS := {"no_data": "MAIL_GONE", "busy": "HUNT_BUSY", "no_such_letter": "MAIL_GONE", "nothing": "MAIL_GONE",
		"last_digimon": "MAIL_LAST_DIGIMON"}
const NO_ROOM := "no_room"  ## a gift that does not fit: the letter waits

@onready var _panel: PanelContainer = %Panel
@onready var _rows: VBoxContainer = %Rows
@onready var _sender: Label = %Sender
@onready var _time: Label = %Time
@onready var _text: Label = %Text
@onready var _brings: Label = %Brings
@onready var _message: Label = %Message
@onready var _accept: Button = %Accept
@onready var _refuse: Button = %Refuse
@onready var _back: Button = %Back

var _core: FarmCore
var _was_paused := false
var _list: Array = []  ## FarmCore.mail() now
var _selected := -1
var _buttons: Array[Button] = []


func _ready() -> void:
	visible = false
	_accept.pressed.connect(accept)
	_refuse.pressed.connect(refuse)
	_back.pressed.connect(close)


## Opens the box of `core`'s farm at letter `index` (-1: the first unread one); its clock waits until close.
func open(core: FarmCore, index := -1) -> void:
	_core = core
	_was_paused = core.paused
	core.paused = true
	visible = true
	%Hint.text = Settings.say("HINT_MAIL")
	_message.text = ""
	_list = core.mail()
	var at := index
	for i in _list.size():
		if at < 0 and not _list[i]["read"]:
			at = i
	_rebuild(maxi(at, 0))


func close() -> void:
	if not visible:
		return
	visible = false
	var letters := _core.mail()
	letters.reverse()  # from the last, so that the others keep their places
	for l: Dictionary in letters:
		if l["read"] and l["kind"] == "":
			_core.drop_letter(l["index"])
	_core.paused = _was_paused
	closed.emit()


## The texts on the menu: what the player reads.
func shown() -> Dictionary:
	return {"visible": visible, "rows": _buttons.map(func(b: Button) -> String: return b.text), "selected": _selected,
		"sender": _sender.text, "text": _text.text, "brings": _brings.text, "time": _time.text,
		"accept": _accept.text if _accept.visible else "", "refuse": tr(_refuse.text) if _refuse.visible else "",
		"message": _message.text}


## Shows letter `i` of the list, which reads it.
func select(i: int) -> void:
	if i < 0 or i >= _list.size():
		return
	_selected = i
	_message.text = ""
	if not _list[i]["read"]:
		_core.read_letter(_list[i]["index"])
		_list[i]["read"] = true
	for k in _buttons.size():
		_buttons[k].text = _row_text(_list[k])
		_buttons[k].set_pressed_no_signal(k == i)
	_show(_list[i])
	if not _buttons[i].has_focus():
		_buttons[i].grab_focus()


## The first button: done with it, take the money, sell, or choose the team.
func accept() -> void:
	if _selected < 0:
		return
	var l: Dictionary = _list[_selected]
	var refusal := ""
	match String(l["kind"]):
		"":
			refusal = _core.drop_letter(l["index"])
		"battle":
			if (l["offer"] as Dictionary).is_empty():
				_message.text = tr("MAIL_GONE")
				return
			close()
			challenge_accepted.emit(l["offer"])
			return
		_:
			refusal = _core.accept_letter(l["index"])
	if not refusal.is_empty():
		_message.text = tr("MAIL_NO_ROOM") % GrowthText.display_name(l["name"]) if refusal == NO_ROOM \
				else tr(REFUSALS.get(refusal, refusal))
		Sound.ui("refuse")
		return
	var said := ""
	if l["kind"] == "money":
		said = tr("MAIL_TAKEN") % int(l["amount"])
	elif l["kind"] == "buy":
		sold.emit(int(l["digimon"]))
		said = tr("MAIL_SOLD") % [GrowthText.display_name(l["name"]), int(l["amount"])]
	elif l["kind"] == "gift":
		said = tr("MAIL_JOINED") % GrowthText.display_name(l["name"])
	_answered(said)


func refuse() -> void:
	if _selected < 0 or not _refuse.visible:
		return
	_core.drop_letter(_list[_selected]["index"])
	_answered("")


func _answered(said: String) -> void:
	_list = _core.mail()
	_rebuild(mini(_selected, _list.size() - 1))
	_message.text = said


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		close()
		get_viewport().set_input_as_handled()


func _rebuild(at: int) -> void:
	for child in _rows.get_children():
		_rows.remove_child(child)
		child.queue_free()
	_buttons.clear()
	for i in _list.size():
		var button := Button.new()
		button.alignment = HORIZONTAL_ALIGNMENT_LEFT
		button.toggle_mode = true
		button.focus_entered.connect(func() -> void:
			if _selected != i:
				select(i))
		button.pressed.connect(func() -> void:
			select(i)
			_accept.grab_focus())
		_rows.add_child(button)
		_buttons.append(button)
	for i in _buttons.size():
		var b := _buttons[i]
		b.focus_neighbor_top = b.get_path_to(_buttons[i - 1])
		b.focus_neighbor_bottom = b.get_path_to(_buttons[(i + 1) % _buttons.size()])
		b.focus_neighbor_right = b.get_path_to(_accept)
	_selected = -1
	if _list.is_empty():
		_show({})
		_back.grab_focus()
	else:
		select(at)
	_fit_panel.call_deferred()


func _row_text(l: Dictionary) -> String:
	var line := _sender_of(l)
	if not l["read"]:
		line = "%s · %s" % [line, tr("MAIL_NEW")]
	return "%s\n%s" % [line, _time_of(l)]


func _sender_of(l: Dictionary) -> String:
	return tr("MAIL_NOTICE") if String(l["sender"]).is_empty() else String(l["sender"])


func _time_of(l: Dictionary) -> String:
	if l["forced"]:
		return tr("MAIL_WAITS")
	return tr("MAIL_LEFT") % [int(l["minutes"]) / 60, int(l["minutes"]) % 60]


## The letter on the right; {} with none.
func _show(l: Dictionary) -> void:
	_accept.visible = not l.is_empty()
	_refuse.visible = not l.is_empty() and l["kind"] in ["buy", "battle", "gift"]
	_brings.text = ""
	if l.is_empty():
		_sender.text = ""
		_time.text = ""
		_text.text = tr("MAIL_NONE")
		return
	_sender.text = _sender_of(l)
	_time.text = _time_of(l)
	var own := "LETTER_%d" % int(l["record"])  # ours, where the original's speaks of what the remake lacks
	_text.text = tr(own) if tr(own) != own else String(l["text"]).replace("[5]",
			GrowthText.display_name(l["name"]))
	match String(l["kind"]):
		"money":
			_brings.text = tr("MAIL_BRINGS_MONEY") % int(l["amount"])
			_accept.text = tr("MAIL_TAKE")
		"buy":
			_brings.text = tr("MAIL_BRINGS_BUY") % [GrowthText.display_name(l["name"]), int(l["digimon"]) + 1]
			_accept.text = tr("MAIL_SELL") % int(l["amount"])
		"gift":
			_brings.text = tr("MAIL_BRINGS_GIFT") % GrowthText.display_name(l["name"])
			_accept.text = tr("MAIL_TAKE")
		"battle":
			var o: Dictionary = l["offer"]
			if not o.is_empty():
				_brings.text = " · ".join([String(o["name"]), tr("OFFER_FORMAT") % [int(o["team_size"]),
					int(o["opponents"])], tr("OFFER_PRIZE") % int(o["prize"])])
			_accept.text = tr("MAIL_CHOOSE_TEAM")
		_:
			_accept.text = tr("MAIL_OK")
	_brings.visible = not _brings.text.is_empty()
	for pair: Array in [[_accept, _refuse if _refuse.visible else _back], [_refuse, _back], [_back, _accept]]:
		pair[0].focus_neighbor_right = pair[0].get_path_to(pair[1])
		pair[1].focus_neighbor_left = pair[1].get_path_to(pair[0])
	for b: Button in [_accept, _refuse, _back]:
		b.focus_neighbor_top = b.get_path_to(_buttons[_selected])


## The panel at its content's size, in the middle of the screen.
func _fit_panel() -> void:
	_panel.reset_size()
	_panel.position = ((size - _panel.size) / 2.0).round()
