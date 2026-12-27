extends "res://tests/mail_acceptance.gd"
## Sickness and its cure end to end (docs/plano-remake-cuidado-completo.md, task 5), driven by
## remake/tests/health_acceptance.py as the letters' (whose title, layers and pack these are), with the controller:
##   --run first: the save has a hurt, stressed Koromon beside spoiled food, and no medicine left. Continue; the clock
##     runs until it falls sick, then until it is near death. Y opens the sheet and left walks to Care: the medicine
##     says that none is left. Start opens the shop: 10 medicines. In Care again, A on the bandage and on the medicine
##     until it works, and petting; Clean takes the spoiled food. The window is closed.
##   --run second: Continue; the farm is read again.

## Nature 0: a lazy one (3) lets stress go by itself, and would fall sick only after it is near death.
const EDITS := {'"nature": 3': '"nature": 0',
	'"injured": false': '"injured": true', '"stress": 0': '"stress": 99', '"fatigue": 0': '"fatigue": 35',
	'"untreated": 0': '"untreated": 1050', '"satiety": 4': '"satiety": 6', '"food_on_floor": 0': '"food_on_floor": 4',
	'"food_age": 0': '"food_age": 1440', '"medicine": 10': '"medicine": 0'}
## The sheet's footer from Close leftwards (status_menu.tscn): presses of left to each button.
const STEPS_FROM_CLOSE := {"Clean": 2, "Care": 4}


func _prepare(dir: String) -> Dictionary:
	var prep := dir.path_join("../prep").simplify_path()
	DirAccess.make_dir_recursive_absolute(prep)
	var maker := Mail.core_with(prep, 1, [], EDITS)
	maker.save()
	var s := _farm_of(maker.snapshot())
	maker.free()
	DirAccess.copy_absolute(prep.path_join("farm.json"), dir.path_join("farm.json"))
	return s


func _hunt(farm: Node, core: FarmCore) -> Dictionary:
	var m := {}
	var sheet: StatusMenu = farm.get_node("Hud/StatusMenu")
	var panel: CarePanel = sheet.get_node("%CarePanel")
	var status: Label = farm.get_node("FarmDirector").status_label
	await _until(func() -> bool: return core.snapshot()["digimon"][0]["sick"], core)
	m["sick"] = [status.text, core.snapshot()["digimon"][0]["stress"]]
	await _until(func() -> bool: return core.snapshot()["digimon"][0]["near_death"], core)
	m["near_death"] = status.text
	await _walk(sheet, "Care")
	m["none_left"] = panel.shown()
	await _tap(JOY_BUTTON_B)
	await _tap(JOY_BUTTON_B)
	m["closed"] = not panel.visible and not sheet.visible
	m["bought"] = await _buy_medicine(farm.shop_menu, core)
	await _walk(sheet, "Care")
	await _tap(JOY_BUTTON_A)
	m["bandage"] = panel.shown()
	await _tap(JOY_BUTTON_DPAD_DOWN)
	var used := 0
	while core.snapshot()["digimon"][0]["sick"] and used < 10:
		await _tap(JOY_BUTTON_A)
		used += 1
	m["medicine"] = [used, panel.shown()]
	await _tap(JOY_BUTTON_DPAD_DOWN)
	await _tap(JOY_BUTTON_DPAD_DOWN)
	await _tap(JOY_BUTTON_A)
	m["pet"] = panel.shown()
	await _tap(JOY_BUTTON_B)
	await _tap(JOY_BUTTON_B)
	await _walk(sheet, "Clean")
	m["sheet"] = sheet.shown()
	await _tap(JOY_BUTTON_B)
	return m


## The farm's minutes run, sixty a second, until `done` (or twenty seconds), then stop.
func _until(done: Callable, core: FarmCore) -> void:
	core.minutes_per_second = 60.0
	core.paused = false
	var deadline := Time.get_ticks_msec() + 20000
	while Time.get_ticks_msec() < deadline and not done.call():
		await process_frame
	core.minutes_per_second = 0.0


## Y, left to the button, A.
func _walk(sheet: StatusMenu, button: String) -> void:
	await _tap(JOY_BUTTON_Y)
	for i in STEPS_FROM_CLOSE[button]:
		await _tap(JOY_BUTTON_DPAD_LEFT)
	var focused := root.gui_get_focus_owner()
	if not sheet.visible or focused == null or focused.name != button:
		push_error("health acceptance: walked to %s, not %s" % [focused.name if focused else &"nothing", button])
	await _tap(JOY_BUTTON_A)


func _buy_medicine(menu: ShopMenu, core: FarmCore) -> Dictionary:
	await _tap(JOY_BUTTON_START)
	for i in 3:
		await _tap(JOY_BUTTON_DPAD_DOWN)
	for i in 9:
		await _tap(JOY_BUTTON_DPAD_RIGHT)
	var selected: String = menu.shown()["selected"]
	await _tap(JOY_BUTTON_A)
	await _tap(JOY_BUTTON_B)
	return {"selected": selected, "closed": not menu.visible, "medicine": core.snapshot()["stock"]["medicine"]}


func _farm_of(s: Dictionary) -> Dictionary:
	var out := super._farm_of(s)
	var d: Dictionary = s["digimon"][0]
	for key in ["sick", "injured", "near_death", "stress", "fatigue", "bond", "rotten"]:
		out[key] = d[key]
	out["stock"] = s["stock"]
	return out


func _on_node_added(node: Node) -> void:
	super._on_node_added(node)
	if node is FarmCore:
		node.set_shop_json(String(_layers["hunt"]).get_base_dir().path_join("shop.json"))
