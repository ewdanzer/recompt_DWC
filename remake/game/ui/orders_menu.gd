class_name OrdersMenu
extends Control
## The orders of a battle (docs/desenho-remake-ordens.md, "A interface"; docs/plano-remake-ordens.md, task 7): the
## four orders with their cost, each disabled with the reason while no Digimon of the player would take it; then, for
## Strong, Retreat and Cheer, which Digimon (asked only when more than one stands), and for Focus, which rival (asked
## only when more than one stands). While it is open the scene does not play the battle. Controller, keyboard and
## mouse: up and down walk the list, A (ui_accept) picks, B (ui_cancel) goes back a step and, on the first, closes.

## The order chosen: the scene gives it (BattleScene.give_order). Focus goes to every Digimon standing; `fighter` is
## the first of them.
signal order_chosen(kind: String, fighter: int, target: int)
signal closed

const KINDS := ["focus", "strong", "retreat", "cheer"]
const NAMES := {"focus": "ORDER_FOCUS", "strong": "ORDER_STRONG", "retreat": "ORDER_RETREAT", "cheer": "ORDER_CHEER"}
## BattleCore's refusals (core: Battle::refusal) as the menu writes them.
const REFUSALS := {"meter": "ORDER_REFUSED_METER", "pending": "ORDER_REFUSED_PENDING",
		"no_special": "ORDER_REFUSED_NO_SPECIAL", "target": "ORDER_REFUSED_TARGET", "over": "ORDER_REFUSED_OVER",
		"fighter": "ORDER_REFUSED_OVER"}

@onready var _title: Label = %Title
@onready var _list: VBoxContainer = %List
@onready var _hint: Label = %Hint

var _battle: BattleCore
var _names: Array[String] = []  ## by fighter
var _step := "order"
var _kind := ""
var _orders: Array = []  ## [{"kind", "cost", "enabled", "reason"}]
var _choices: Array = []  ## the step's [{"fighter", "name", "enabled", "reason"}]


func _ready() -> void:
	visible = false


## Opens on the order list of `battle`; `names` are the fighters' names, in its order.
func open(battle: BattleCore, names: Array[String]) -> void:
	_battle = battle
	_names = names
	visible = true
	_show_orders()


func close() -> void:
	if not visible:
		return
	visible = false
	_clear()
	closed.emit()


## {"visible", "step": "order" | "digimon" | "target", "orders": [{"kind", "cost", "enabled", "reason"}], "choices":
## [the names of the step's list]}.
func shown() -> Dictionary:
	return {"visible": visible, "step": _step, "orders": _orders.duplicate(true),
		"choices": _choices.map(func(c: Dictionary) -> String: return c["name"])}


## Picks entry `index` of the step's list, as its button does (a disabled one does nothing).
func pick(index: int) -> void:
	if not visible:
		return
	if _step == "order":
		if index < 0 or index >= _orders.size() or not _orders[index]["enabled"]:
			return
		_kind = _orders[index]["kind"]
		if _kind == "focus":
			var foes := _standing(1)
			if foes.size() == 1:
				_choose(_standing(0)[0], foes[0])
			else:
				_show_choices("target", foes)
			return
		var mine := _standing(0)
		if mine.size() == 1:
			_choose(mine[0], -1)
		else:
			_show_choices("digimon", mine)
		return
	if index < 0 or index >= _choices.size() or not _choices[index]["enabled"]:
		return
	var c: Dictionary = _choices[index]
	if _step == "target":
		_choose(_standing(0)[0], int(c["fighter"]))
	else:
		_choose(int(c["fighter"]), -1)


func back() -> void:
	if _step == "order":
		close()
	else:
		Sound.ui("back")
		_show_orders()


func _input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		back()
		get_viewport().set_input_as_handled()


func _choose(fighter: int, target: int) -> void:
	var kind := _kind
	close()
	order_chosen.emit(kind, fighter, target)


## The fighters of `side` still standing, in the battle's order.
func _standing(side: int) -> Array[int]:
	var out: Array[int] = []
	var fighters: Array = _battle.snapshot().get("fighters", [])
	for i in fighters.size():
		if int(fighters[i]["side"]) == side and not fighters[i].get("down", false):
			out.append(i)
	return out


## The refusal for `kind` as the menu shows it: "" when some Digimon standing takes it (on the first rival standing,
## for Focus), else the first one's reason.
func _reason(kind: String) -> String:
	var mine := _standing(0)
	var foes := _standing(1)
	var first := ""
	for fighter in mine:
		var refusal := _battle.order_refusal(kind, fighter, foes[0] if kind == "focus" and not foes.is_empty() else -1)
		if refusal.is_empty():
			return ""
		if first.is_empty():
			first = refusal
	if mine.is_empty():
		first = "over"
	return tr(REFUSALS.get(first, first))


func _show_orders() -> void:
	_step = "order"
	_kind = ""
	_choices = []
	_orders = []
	var costs := _battle.costs()
	for kind in KINDS:
		var reason := _reason(kind)
		_orders.append({"kind": kind, "cost": int(costs.get(kind, 0)), "enabled": reason.is_empty(), "reason": reason})
	_title.text = tr("ORDERS")
	var lines: Array = []
	for o: Dictionary in _orders:
		var line := "%s   %s" % [tr(NAMES[o["kind"]]), tr("ORDER_COST_N") % o["cost"]]
		lines.append({"text": line if o["enabled"] else "%s\n%s" % [line, o["reason"]], "enabled": o["enabled"],
			"hint": o["reason"]})
	_fill(lines)


func _show_choices(step: String, fighters: Array[int]) -> void:
	_step = step
	_choices = []
	var foes := _standing(1)
	for fighter in fighters:
		var refusal := ""
		if step == "digimon":
			refusal = _battle.order_refusal(_kind, fighter, -1)
		var reason: String = "" if refusal.is_empty() else tr(REFUSALS.get(refusal, refusal))
		_choices.append({"fighter": fighter, "name": _names[fighter] if fighter < _names.size() else "?",
			"enabled": reason.is_empty(), "reason": reason})
	_title.text = tr("ORDER_PICK_DIGIMON") if step == "digimon" else tr("ORDER_PICK_TARGET")
	var lines: Array = []
	for c: Dictionary in _choices:
		lines.append({"text": c["name"] if c["enabled"] else "%s\n%s" % [c["name"], c["reason"]],
			"enabled": c["enabled"], "hint": c["reason"]})
	_fill(lines)
	if foes.is_empty() and step == "target":
		close()


## The step's buttons: one a line, the first enabled one focused.
func _fill(lines: Array) -> void:
	_clear()
	var first: Button = null
	for k in lines.size():
		var line: Dictionary = lines[k]
		var button := Button.new()
		button.text = line["text"]
		button.alignment = HORIZONTAL_ALIGNMENT_LEFT
		button.disabled = not line["enabled"]
		button.focus_mode = Control.FOCUS_ALL  # a disabled order still takes the focus, to show why
		var index := k
		var hint: String = line["hint"]
		button.pressed.connect(func() -> void: pick(index))
		button.mouse_entered.connect(button.grab_focus)
		button.focus_entered.connect(func() -> void: _hint.text = hint if not hint.is_empty() else tr("HINT_ORDERS"))
		_list.add_child(button)
		if first == null and line["enabled"]:
			first = button
	if first == null and _list.get_child_count() > 0:
		first = _list.get_child(0)
	if first != null and is_inside_tree():
		first.grab_focus()


func _clear() -> void:
	for child in _list.get_children():
		_list.remove_child(child)
		child.queue_free()
