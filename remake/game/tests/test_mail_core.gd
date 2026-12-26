extends RefCounted
## FarmCore's letters (docs/plano-remake-cartas.md, task 4), on the invented layers of mail_layers.gd.

const Layers := preload("res://tests/mail_layers.gd")
const Hunt := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")


func _dir(name: String) -> String:
	return Files._fresh("mail_" + name)


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("mail core: %s" % [what])
	return ok


func _minutes(core: FarmCore, minutes: int) -> void:
	core.minutes_per_second = 1.0
	for i in minutes:
		core.advance(1.0)


func test_without_a_letters_layer() -> bool:
	var core := Hunt.core_as(_dir("none"), "koromon", 2)
	_minutes(core, 60)
	var ok := _check(core.mail() == [] and core.mail_due() == -1 and core.accept_letter(0) == "no_data", core.mail())
	core.set_letters_json("user://no_such_letters.json")
	_minutes(core, 5)
	ok = _check(core.snapshot()["mail"] == {"count": 0, "unread": 0}, core.snapshot()["mail"]) and ok
	core.free()
	return ok


func test_the_first_letter() -> bool:
	var dir := _dir("first")
	Hunt.core_as(dir, "koromon", 2).free()
	var core := Layers.core_on(dir)
	core.start(dir)
	var from := []
	core.letter.connect(func(sender: String) -> void: from.append(sender))
	_minutes(core, 1)
	var list := core.mail()
	var ok := _check(list.size() >= 1 and list[0]["record"] == 66 and list[0]["sender"] == "Elder" and
		list[0]["text"] == "Letter 66" and list[0]["kind"] == "" and not list[0]["read"] and
		list[0]["minutes"] == 360, list)
	ok = _check(from.size() == list.size() and from[0] == "Elder", from) and ok
	core.read_letter(0)
	ok = _check(core.mail()[0]["read"] and core.snapshot()["mail"]["unread"] == list.size() - 1, core.mail()) and ok
	ok = _check(core.accept_letter(0) == "nothing" and core.drop_letter(0) == "" and
		core.drop_letter(9) == "no_such_letter" and core.drop_letter(-1) == "no_such_letter", "drop") and ok
	ok = _check(core.mail().size() == list.size() - 1, core.mail()) and ok
	core.free()
	return ok


func test_money_and_selling() -> bool:
	var dir := _dir("sell")
	var core := Layers.core_with(dir, 3, [Layers.GIFT, Layers.OFFER])
	var list := core.mail()
	var ok := _check(list.size() == 2 and list[0]["kind"] == "money" and list[0]["amount"] == 10 and
		list[0]["text"] == "Letter 185: [5] found 10" and list[0]["name"] == "KOROMON", list)
	ok = _check(list[1]["kind"] == "buy" and list[1]["amount"] == 900 and list[1]["digimon"] == 1 and
		list[1]["text"] == "Letter 94: [5] for 900" and list[1]["name"] == "KOROMON", list[1]) and ok
	var money := core.money()
	ok = _check(core.accept_letter(0) == "" and core.money() == money + 10, core.money()) and ok
	ok = _check(core.accept_letter(0) == "" and core.money() == money + 910, core.money()) and ok
	ok = _check(core.snapshot()["digimon"].size() == 2 and core.mail() == [], core.mail()) and ok
	core.free()
	var again := Layers.core_on(dir)  # sold is saved
	again.start(dir)
	ok = _check(again.money() == money + 910 and again.snapshot()["digimon"].size() == 2, "saved") and ok
	again.free()
	var alone := Layers.core_with(_dir("alone"), 1, [Layers.OFFER.merged({"digimon": 0}, true)])
	ok = _check(alone.accept_letter(0) == "last_digimon" and alone.snapshot()["digimon"].size() == 1, "alone") and ok
	alone.free()
	return ok


func test_challenge() -> bool:
	var dir := _dir("fight")
	var core := Layers.core_with(dir, 2, [Layers.TIP, Layers.CHALLENGE])
	var letter: Dictionary = core.mail()[1]
	var offer: Dictionary = letter["offer"]
	var ok := _check(letter["kind"] == "battle" and letter["sender"] == "Ann" and letter["amount"] == 300 and
		offer["id"] == "challenge_101" and offer["challenge"] and offer["name"] == "Ann's Three" and
		offer["rivals"].size() == 2 and offer["field"] == 1 and offer["team"] == PackedInt32Array([0, 1]) and
		offer["refusal"] == "", letter)
	ok = _check(core.accept_letter(1) == "battle", "accepted by fighting") and ok
	ok = _check(core.offers().all(func(o: Dictionary) -> bool: return not o.get("challenge", false)), "offers") and ok
	# given up: the letter waits; and nothing is answered meanwhile
	var battle := core.begin_battle("challenge_101", PackedInt32Array([0]), PackedStringArray())
	ok = _check(battle != null and core.drop_letter(1) == "busy" and core.mail_due() == -1, core.last_error()) and ok
	core.abandon_battle(battle)
	battle.free()
	ok = _check(core.mail().size() == 2, "given up") and ok
	battle = core.begin_battle("challenge_101", PackedInt32Array([0, 1]), PackedStringArray())
	var money := core.money()
	var r := core.finish_battle(battle)
	battle.free()
	ok = _check(r["refusal"] == "" and r["title"] == "" and r["prize"] == (300 if r["won"] else 0) and
		core.money() == money + r["prize"], r) and ok
	ok = _check(core.mail().all(func(l: Dictionary) -> bool: return l["kind"] != "battle"), core.mail()) and ok
	ok = _check(core.last_battle()["name"] == "Ann's Three", core.last_battle()) and ok
	ok = _check(core.begin_battle("challenge_101", PackedInt32Array([0]), PackedStringArray()) == null and
		core.last_error() == "no_such_offer", core.last_error()) and ok
	core.free()
	return ok


func test_the_president() -> bool:
	var core := Layers.core_with(_dir("boss"), 1, [], {'"classification": 0': '"classification": 3'})
	_minutes(core, 1)
	var i := core.mail_due()
	var ok := _check(i >= 0 and core.mail()[i]["record"] == 173 and core.mail()[i]["forced"] and
		core.mail()[i]["amount"] == 40000, core.mail())
	core.read_letter(i)
	ok = _check(core.mail_due() == -1, "once") and ok
	core.free()
	return ok
