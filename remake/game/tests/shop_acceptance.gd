extends "res://tests/hunt_acceptance.gd"
## The shop and the hunt's items end to end (docs/plano-remake-loja.md, task 9), driven by
## remake/tests/shop_acceptance.py as the hunt's (whose title, save, field and end these are): on the farm, the
## controller's Start opens the shop; it buys 2 food (right, A) and, on the Hunt tab (R1), 10 of the last shot (down to
## it, right, A) and one meat, which joins the kit (docs/plano-remake-itens-chao.md, task 4); B closes it. The gates show the kit with both shots and the meat. In the field, given as input_override: walk to the
## nearest wild one that does not run, the meat put down in front of it and eaten, Y to the bought shot, X until it is down, A to scan it; no fight. Then the hunt's
## end as the hunt's acceptance does it.

const SHOT := "stunshot_b"
const SHOT_ROW := 11  ## its row on the Hunt tab
const USE_FROM_M := 8.0
const MEAT := "normal_meat"
const MEAT_ROW := 22
const MEAT_FROM_M := 5.0


func _hunt(farm: Node, core: FarmCore) -> Dictionary:
	var shop := {}
	var menu: ShopMenu = farm.shop_menu
	await _tap(JOY_BUTTON_START)
	shop["opened"] = menu.visible
	await _tap(JOY_BUTTON_DPAD_RIGHT)
	shop["food"] = _brief(menu)
	await _tap(JOY_BUTTON_A)
	shop["food_bought"] = _brief(menu)
	await _tap(JOY_BUTTON_RIGHT_SHOULDER)
	for i in SHOT_ROW:
		await _tap(JOY_BUTTON_DPAD_DOWN)
	for i in 9:
		await _tap(JOY_BUTTON_DPAD_RIGHT)
	shop["shot"] = _brief(menu)
	await _tap(JOY_BUTTON_A)
	shop["shot_bought"] = _brief(menu)
	for i in MEAT_ROW - SHOT_ROW:
		await _tap(JOY_BUTTON_DPAD_DOWN)
	await _tap(JOY_BUTTON_A)
	shop["meat_bought"] = _brief(menu)
	await _tap(JOY_BUTTON_B)
	shop["closed"] = not menu.visible
	shop["money"] = core.money()
	shop["kit"] = core.kit().map(func(i: Dictionary) -> Array: return [i["id"], i["held"]])
	var h: Dictionary = await super._hunt(farm, core)
	h["shop"] = shop
	return h


func _tap(button: JoyButton) -> void:
	_press(button)
	await process_frame


func _brief(menu: ShopMenu) -> Dictionary:
	var s := menu.shown()
	return {"tab": s["tab"], "selected": s["selected"], "quantity": s["quantity"], "money": s["money"],
		"note": s["refusal"]}


## The player's moves until a wild one brought down by the items alone is on the card.
func _catch_one(scene: HuntScene) -> Dictionary:
	var out := {"steps": 0, "fights": 0, "uses": 0, "downed": -1, "card": [], "meat": 0, "eaten": false}
	var was := {"act": false, "next_target": false, "use": false, "next_item": false}
	for step in MAX_STEPS:
		await physics_frame
		out["steps"] = step + 1
		var s := scene.shown()
		var card: Array = scene.hunt.snapshot()["card"]
		if not card.is_empty() and not bool(s["scanning"]):
			out["card"] = card
			break
		if bool(s["fight_open"]):
			out["fights"] += 1
			break
		var input := {"move": Vector2.ZERO, "act": false, "next_target": false, "use": false, "next_item": false}
		var goal := _goal(scene) if not bool(s["scanning"]) else -1
		if goal >= 0:
			var to := _place(scene, goal) - Vector2(s["tamer"])
			var aimed: bool = int(s["target"]) == goal
			if scene.hunt.snapshot()["wild"][goal]["down"]:
				out["downed"] = goal
				if aimed and s["action"] == "scan" and to.length() <= ACT_FROM_M:
					input["act"] = not was["act"]
				elif not aimed and int(s["target"]) >= 0 and to.length() <= ACT_FROM_M:
					input["next_target"] = not was["next_target"]
				else:
					input["move"] = to.normalized()
			elif out["meat"] == 0:  # the bait first
				if to.length() > MEAT_FROM_M or not aimed:
					input["move"] = to.normalized()
				elif String(s["kit"][s["kit_slot"]]["id"]) != MEAT:
					input["next_item"] = not was["next_item"]
				elif (s["ground"] as Array).is_empty():
					input["use"] = not was["use"]
				else:
					out["meat"] = 1
			elif not out["eaten"]:
				for item: Dictionary in scene._ground.items:
					out["eaten"] = item["eaten"]
				if (s["ground"] as Array).is_empty():
					break
			elif String(s["kit"][s["kit_slot"]]["id"]) != SHOT:
				input["next_item"] = not was["next_item"]
			elif aimed and to.length() <= USE_FROM_M:
				input["use"] = not was["use"]
			elif not aimed and int(s["target"]) >= 0 and to.length() <= USE_FROM_M:
				input["next_target"] = not was["next_target"]
			else:
				input["move"] = to.normalized()
		scene.input_override = input
		was = input
	for k: Dictionary in scene.shown()["kit"]:
		if k["id"] == SHOT:
			out["uses"] = 10 - int(k["held"])
	scene.input_override = {}
	return out


## The save's farm: also its money, food, items and kit.
func _saved() -> Dictionary:
	var out := super._saved()
	var dir := _arg(OS.get_cmdline_user_args(), "--save-dir")
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(dir.path_join("farm.json")))
	if not parsed is Dictionary:
		return out
	var farm: Dictionary = parsed["farm"]
	out["version"] = parsed["version"]
	out["money"] = farm["money"]
	out["food"] = farm["stock"]["food"]
	out["kit"] = farm["kit"]
	out["items"] = {}
	for i: Dictionary in farm["items"]:
		out["items"][i["id"]] = i["count"]
	return out


func _on_node_added(node: Node) -> void:
	super._on_node_added(node)
	if node is FarmCore:
		node.set_shop_json(String(_layers["hunt"]).get_base_dir().path_join("shop.json"))
