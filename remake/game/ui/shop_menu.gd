class_name ShopMenu
extends Control
## The shop (docs/desenho-remake-loja.md, "A loja"; docs/plano-remake-loja.md, task 5): four tabs (Care, Hunt,
## Upgrades, Farm) with the goods of FarmCore.shop by shelf, FarmCore.cages and FarmCore.routine, to buy or upgrade, the chosen one's text and quantity on the right, and Buy
## (FarmCore.buy). A thing not on sale yet is dim and says what opens it. The farm's clock waits while the shop is open.
## Controller and keyboard: up and down walk the list, left and right change the quantity (held, it runs), A (ui_accept)
## buys, L1/R1 (sheet_prev, sheet_next) change the tab, B (ui_cancel) closes. With the mouse, a row is chosen as the
## pointer passes; the buttons on the right change the quantity and buy.

signal closed

const TABS := {"care": ["care"], "hunt": ["shots", "bombs", "wires", "baits", "mines", "traps", "cards"], "upgrades": ["analyzers", "radars"],
		"farm": ["cages", "cage_upgrades", "routine"]}
const LEVELLED := ["cage_upgrades", "routine"]  ## shelves of what is bought level by level
const TOP_CAGE_LEVEL := 2  ## as the core's kTopCageLevel
const ICON_WIDTH := {"care": 44, "hunt": 44, "upgrades": 84, "farm": 64}
const RUN_AFTER := 0.4  ## seconds a direction is held before the quantity runs
const RUN_EVERY := 0.05
const REFUSALS := {"no_data": "SHOP_NONE", "busy": "HUNT_BUSY", "no_such_item": "SHOP_NONE", "full": "SHOP_FULL",
		"no_money": "HUNT_NO_MONEY"}

@onready var _panel: PanelContainer = %Panel
@onready var _money: Label = %Money
@onready var _tabs: HBoxContainer = %Tabs
@onready var _goods: VBoxContainer = %Goods
@onready var _icon: TextureRect = %Icon
@onready var _name: Label = %Name
@onready var _held: Label = %Held
@onready var _description: Label = %Description
@onready var _total: Label = %Total
@onready var _refusal: Label = %Refusal
@onready var _less: Button = %Less
@onready var _more: Button = %More
@onready var _buy: Button = %Buy
@onready var _back: Button = %Back

var _core: FarmCore
var _was_paused := false
var _tab := "care"
var _list: Array = []  ## FarmCore.shop() now, and the cages as goods (_cage_good)
var _selected := ""
var _last := {}  ## tab -> the item last chosen in it, for the next time (docs/desenho-remake-cursor.md)
var _quantity := 0
var _buttons: Array[Button] = []
var _groups: Array[String] = []
var _held_way := 0  ## the direction held, -1 or 1
var _held_for := 0.0


func _ready() -> void:
	visible = false
	for tab: String in TABS:
		var button := Button.new()
		button.text = tr("SHOP_TAB_" + tab.to_upper())
		button.toggle_mode = true
		button.focus_mode = Control.FOCUS_NONE
		button.set_meta("tab", tab)
		button.pressed.connect(func() -> void: show_tab(tab))
		_tabs.add_child(button)
	_less.pressed.connect(func() -> void: change_quantity(-1))
	_more.pressed.connect(func() -> void: change_quantity(1))
	_buy.pressed.connect(buy)
	_back.pressed.connect(close)


## Opens the shop on `core`'s farm where it was the last time, else at the first tab; its clock waits until close.
func open(core: FarmCore) -> void:
	_core = core
	_was_paused = core.paused
	core.paused = true
	visible = true
	show_tab(_tab)


func close() -> void:
	if not visible:
		return
	visible = false
	_held_way = 0
	_core.paused = _was_paused
	closed.emit()


## The texts on the menu: what the player reads.
func shown() -> Dictionary:
	var rows := []
	for button in _buttons:
		rows.append(button.get_meta("row"))
	return {"visible": visible, "tab": _tab, "groups": _groups, "rows": rows, "selected": _selected,
		"quantity": _quantity, "total": _total.text, "money": _money.text, "buy_disabled": _buy.disabled,
		"refusal": _refusal.text, "description": _description.text}


func show_tab(tab: String) -> void:
	_tab = tab
	_selected = ""  # so that select shows the first one again, with the numbers of now
	for button: Button in _tabs.get_children():
		button.set_pressed_no_signal(button.get_meta("tab") == tab)
	_read()
	for child in _goods.get_children():
		_goods.remove_child(child)
		child.queue_free()
	_buttons.clear()
	_groups.clear()
	for shelf: String in TABS[tab]:
		var goods := _list.filter(func(g: Dictionary) -> bool: return g["shelf"] == shelf)
		if goods.is_empty():
			continue
		_groups.append(tr("SHOP_" + shelf.to_upper()))
		var title := Label.new()
		title.text = _groups[-1]
		title.theme_type_variation = &"Muted"
		_goods.add_child(title)
		for g: Dictionary in goods:
			_goods.add_child(_row_button(g))
	for i in _buttons.size():
		var b := _buttons[i]
		b.focus_neighbor_top = b.get_path_to(_buttons[i - 1])
		b.focus_neighbor_bottom = b.get_path_to(_buttons[(i + 1) % _buttons.size()])
	_fit_panel.call_deferred()
	if _buttons.is_empty():
		_selected = ""
		_show({})
		_back.grab_focus()
	else:
		var ids := _buttons.map(func(b: Button) -> String: return b.get_meta("row")["id"])
		select(_last[tab] if ids.has(_last.get(tab)) else ids[0])
		MenuFocus.show_row(_buttons[ids.find(_selected)])


## Chooses item `id` of the tab: its text on the right, one of it to buy.
func select(id: String) -> void:
	for button in _buttons:
		if button.get_meta("row")["id"] != id:
			continue
		if _selected != id:
			_selected = id
			_last[_tab] = id
			_quantity = 1
			_show(_good(id))
		if not button.has_focus():
			button.grab_focus()


func change_quantity(by: int) -> void:
	var g := _good(_selected)
	if _owned_machine(g):  # nothing to count: left turns it off and right on
		_turn(g, by > 0)
		return
	if g.is_empty() or not bool(g["on_sale"]):
		return
	_quantity = clampi(_quantity + by, mini(1, int(g["most"])), int(g["most"]))
	_show(g)


static func _owned_machine(g: Dictionary) -> bool:
	return g.has("machine") and int(g["held"]) > 0


## The stick to a side on a machine, once both its axes are told: one that goes more up or down is walking the list.
func _turn_by_stick(way: int) -> void:
	if not visible or _held_way != way:
		return
	if absf(Input.get_axis("ui_left", "ui_right")) <= absf(Input.get_axis("ui_up", "ui_down")):
		_held_way = 0
	else:
		change_quantity(way)


func _turn(g: Dictionary, on: bool) -> void:
	if g["machine"]["on"] == on:
		return
	var refusal := _core.turn_routine(String(g["machine"]["id"]), on)
	if not refusal.is_empty():
		_refusal.text = tr(REFUSALS.get(refusal, refusal))
		Sound.ui("refuse")
		return
	_read()
	for button in _buttons:
		_write_row(button, _good(String(button.get_meta("row")["id"])))
	_show(_good(_selected))


func buy() -> void:
	var g := _good(_selected)
	if g.is_empty():
		return
	if _buy.disabled:
		_refusal.text = _why_not(g)
		Sound.ui("refuse")
		return
	var bought := _quantity
	var refusal := ""
	var cage: Dictionary = g.get("cage", {})
	if g.has("machine"):
		refusal = _core.improve_routine(String(g["machine"]["id"]))
	elif cage.is_empty():
		refusal = _core.buy(_selected, bought)
	elif cage["owned"]:
		refusal = _core.upgrade_cage(String(cage["id"]))
	else:
		refusal = _core.buy_cage(String(cage["id"]))
	if refusal.is_empty():
		Sound.effect("MENU_SE_078")  # ov017:0x02115F4C
	else:
		Sound.ui("refuse")
	if refusal.is_empty() and not cage.is_empty():
		_cage_done(cage)
		return
	_read()
	for button in _buttons:
		_write_row(button, _good(String(button.get_meta("row")["id"])))
	_quantity = 1
	_show(_good(_selected))
	if refusal.is_empty() and g.has("machine"):
		_refusal.text = tr("SHOP_CAGE_UPGRADED") % [String(g["name"]), int(g["held"]) + 1]
	elif refusal.is_empty():
		_refusal.text = tr("SHOP_BOUGHT") % [bought, String(g["name"])]
	else:
		_refusal.text = tr(REFUSALS.get(refusal, refusal))


## A cage bought moves to the owned ones' shelf: the tab is built again, on the same cage.
func _cage_done(before: Dictionary) -> void:
	show_tab(_tab)
	select(_selected_id(before))
	var now: Dictionary = _good(_selected_id(before)).get("cage", {})
	if before["owned"]:
		_refusal.text = tr("SHOP_CAGE_UPGRADED") % [String(before["name"]), int(now.get("level", 0))]
	else:
		_refusal.text = tr("SHOP_CAGE_PLACED" if now.get("placed", false) else "SHOP_CAGE_STORED") % String(before["name"])


static func _selected_id(cage: Dictionary) -> String:
	return "cage:" + String(cage["id"])


## A row of FarmCore.cages() as a good: to buy, or its next level; {} for one the shop does not sell.
static func _cage_good(c: Dictionary) -> Dictionary:
	var owned: bool = c["owned"]
	var refusal := String(c["upgrade_refusal"] if owned else c["buy_refusal"])
	if refusal in ["fixed", "no_such_cage", "no_data"]:
		return {}
	var locked := refusal == "rank_too_low" or refusal == "not_on_sale"
	return {"id": _selected_id(c), "name": c["name"], "shelf": "cage_upgrades" if owned else "cages",
		"price": c["upgrade"] if owned else c["price"], "held": c["level"], "max": TOP_CAGE_LEVEL if owned else 1,
		"most": 1 if refusal.is_empty() else 0, "on_sale": not locked, "unlock": "rank" if owned else c["unlock"],
		"value": c["upgrade_rank"] if owned else c["value"], "title_name": c["title_name"], "cage": c}


## A row of FarmCore.routine() as a good: its next level.
func _machine_good(m: Dictionary) -> Dictionary:
	return {"id": "routine:" + String(m["id"]), "name": tr("ROUTINE_" + String(m["id"]).to_upper()), "shelf": "routine",
		"price": m["price"], "held": m["level"], "max": m["max"], "most": 1 if String(m["refusal"]).is_empty() else 0,
		"on_sale": m["refusal"] != "rank_too_low", "unlock": "rank", "value": m["rank"], "title_name": "", "machine": m}


func _input(event: InputEvent) -> void:
	if not visible:
		return
	var way := int(event.is_action_pressed("ui_right", true)) - int(event.is_action_pressed("ui_left", true))
	if event.is_action_pressed("ui_cancel"):
		close()
	elif event.is_action_pressed("sheet_next") or event.is_action_pressed("sheet_prev"):
		var ids := TABS.keys()
		var step := 1 if event.is_action_pressed("sheet_next") else -1
		show_tab(ids[posmod(ids.find(_tab) + step, ids.size())])
	elif event.is_action("ui_right") or event.is_action("ui_left"):  # a stick's: both, whatever its way
		# the stick sends an event for each move past the dead zone, and a key held its echoes: one step a press
		if way == 0:
			_held_way = 0
		elif _held_way != way:
			_held_way = way
			_held_for = 0.0
			if event is InputEventJoypadMotion and _owned_machine(_good(_selected)):
				_turn_by_stick.call_deferred(way)
			else:
				change_quantity(way)
	else:
		return
	get_viewport().set_input_as_handled()


func _process(delta: float) -> void:
	if not visible or _held_way == 0:
		return
	if not Input.is_action_pressed("ui_right" if _held_way > 0 else "ui_left"):
		_held_way = 0  # let go
		return
	if _owned_machine(_good(_selected)):  # one press, one machine
		return
	_held_for += delta
	while _held_for >= RUN_AFTER + RUN_EVERY:
		_held_for -= RUN_EVERY
		change_quantity(_held_way)


func _read() -> void:
	_list = _core.shop()
	for c: Dictionary in _core.cages()["list"]:
		var good := _cage_good(c)
		if not good.is_empty():
			_list.append(good)
	for m: Dictionary in _core.routine():
		_list.append(_machine_good(m))
	_money.text = tr("SHOP_MONEY") % _core.money()


## Its record in the original's shop, whose icon it wears; -1 for the machines.
func _record(g: Dictionary) -> int:
	return int(g["cage"]["record"]) if g.has("cage") else _core.item_record(String(g["id"]))


func _good(id: String) -> Dictionary:
	for g: Dictionary in _list:
		if g["id"] == id:
			return g
	return {}


func _row_button(g: Dictionary) -> Button:
	var button := Button.new()
	button.alignment = HORIZONTAL_ALIGNMENT_LEFT
	button.button_mask = 0  # the mouse chooses by passing over; it buys with Buy
	RomCache.put_icon(button, _record(g), ICON_WIDTH[_tab])
	_write_row(button, g)
	var id := String(g["id"])
	button.focus_entered.connect(func() -> void: select(id))
	button.mouse_entered.connect(button.grab_focus)
	button.pressed.connect(buy)
	_buttons.append(button)
	return button


func _write_row(button: Button, g: Dictionary) -> void:
	var reason := _reason(g)
	var one := int(g["max"]) == 1
	var tail := "%d/%d" % [int(g["held"]), int(g["max"])]
	if one:
		tail = tr("SHOP_OWNED") if int(g["held"]) > 0 else ""
	var line := "%s · %s" % [String(g["name"]), tr("SHOP_PRICE") % int(g["price"])]
	if one and int(g["held"]) > 0:
		line = String(g["name"])
	button.text = line + ("" if tail.is_empty() else " · " + tail)
	if g["shelf"] in LEVELLED:
		line = String(g["name"]) if _top_level(g) else line
		button.text = "%s · %s" % [line, tr("CAGE_LEVEL") % [int(g["held"]), int(g["max"])]]
	var below := PackedStringArray()  # a line of its own: the panel would grow with a longer one
	if _owned_machine(g) and not g["machine"]["on"]:
		below.append(tr("ROUTINE_OFF"))
	if not reason.is_empty():
		below.append(reason)
	if not below.is_empty():
		button.text = "%s\n%s" % [button.text, " · ".join(below)]
	button.modulate.a = 1.0 if reason.is_empty() else 0.55
	button.set_meta("row", {"id": g["id"], "text": button.text, "reason": reason, "disabled": not reason.is_empty()})


## The chosen good on the right; {} with no goods at all.
func _show(g: Dictionary) -> void:
	%Hint.text = Settings.say("HINT_SHOP_MACHINE" if _owned_machine(g) else "HINT_SHOP")
	for control: Control in [_held, _description, _total, _less, _more]:
		control.visible = not g.is_empty()
	_icon.texture = null if g.is_empty() else RomCache.icon(_record(g))
	_icon.visible = _icon.texture != null
	if g.is_empty():
		_quantity = 0
		_name.text = ""
		_total.text = ""
		_description.text = ""
		_refusal.text = tr("SHOP_NONE")
		_buy.disabled = true
		return
	_name.text = String(g["name"])
	_held.text = tr("SHOP_HELD") % [int(g["held"]), int(g["max"])]
	if g.has("cage"):
		_held.text = tr("CAGE_LEVEL") % [int(g["held"]), int(g["max"])] if g["cage"]["owned"] else tr("SHOP_CAGE_NEW")
		_description.text = GrowthText.cage(g["cage"])
	elif g.has("machine"):
		_held.text = tr("CAGE_LEVEL") % [int(g["held"]), int(g["max"])]
		var hours := PackedStringArray()
		for minute: int in g["machine"]["rounds"]:
			hours.append("%02d:%02d" % [minute / 60, minute % 60])
		_description.text = "%s\n%s" % [tr("ROUTINE_%s_DOES" % String(g["machine"]["id"]).to_upper()),
			tr("ROUTINE_NOW" if _top_level(g) else "ROUTINE_NEXT") % ", ".join(hours)]
	else:
		_description.text = tr("ITEM_" + String(g["id"]).to_upper())
	var most := int(g["most"]) if bool(g["on_sale"]) else 0
	_quantity = clampi(_quantity, mini(1, most), most)
	_total.text = tr("SHOP_TOTAL") % [int(g["price"]), _quantity, int(g["price"]) * _quantity] if most > 0 \
			else ("" if _top_level(g) else tr("SHOP_PRICE") % int(g["price"]))
	_less.disabled = _quantity <= 1
	_more.disabled = _quantity >= most
	if _owned_machine(g):
		_total.text = tr("ROUTINE_ON" if g["machine"]["on"] else "ROUTINE_OFF")
		_less.disabled = not g["machine"]["on"]
		_more.disabled = g["machine"]["on"]
	_buy.disabled = most == 0
	_refusal.text = _why_not(g)


## Why none can be bought now; "" when some can.
func _why_not(g: Dictionary) -> String:
	var reason := _reason(g)
	if not reason.is_empty():
		return reason
	if int(g["most"]) > 0:
		return ""
	if _top_level(g):
		return tr("SHOP_CAGE_TOP")
	if int(g["held"]) >= int(g["max"]):
		return tr("SHOP_ALREADY") if int(g["max"]) == 1 else tr("SHOP_FULL")
	return tr("HUNT_NO_MONEY")


static func _top_level(g: Dictionary) -> bool:
	return g["shelf"] in LEVELLED and int(g["held"]) >= int(g["max"])


## What puts it on sale ("Rank 2 needed", "Win: Bloom Cup"), as the closed gates say; "" when it is.
func _reason(g: Dictionary) -> String:
	if bool(g["on_sale"]):
		return ""
	match String(g["unlock"]):
		"rank":
			return tr("GATE_NEEDS_RANK") % int(g["value"])
		"title":
			return tr("GATE_NEEDS_TITLE") % String(g["title_name"])
	return tr("GATE_NEEDS_PASSWORD")


## The panel at its content's size, in the middle of the screen.
func _fit_panel() -> void:
	_panel.reset_size()
	_panel.position = ((size - _panel.size) / 2.0).round()
