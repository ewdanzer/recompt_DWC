extends "res://tests/health_acceptance.gd"
## The growing farm end to end (docs/plano-remake-fazenda.md, task 6), driven by remake/tests/cage_acceptance.py as the
## health's (whose title, layers and pack these are, with cage_layers.gd's cages), with the controller only:
##   --run first: two Koromon in the Waiting Room, the second sick. Continue; Start, L1 (the shop's Farm tab), the Beach
##     is bought: no space, it is stored. R1 (the cages): the Empty Lot is stored and the Beach put in its place. The
##     clock runs beside the sick one until the first falls sick too; the sheet says why. R1: the second moves to the
##     Beach. The window is closed.
##   --run second: Continue; the farm is read again.

const Cages := preload("res://tests/cage_layers.gd")


func _prepare(dir: String) -> Dictionary:
	Cages.add_to(String(_layers["hunt"]).get_base_dir().get_base_dir())
	var prep := dir.path_join("../prep").simplify_path()
	DirAccess.make_dir_recursive_absolute(prep)
	var maker := Mail.core_with(prep, 2, [], {'"satiety": 4': '"satiety": 6'})
	maker.save()
	maker.free()
	var text := FileAccess.get_file_as_string(prep.path_join("farm.json"))
	var second := text.rfind('"sick": false')
	text = text.substr(0, second) + '"sick": true' + text.substr(second + '"sick": false'.length())
	_write(dir.path_join("farm.json"), text)
	return {}


func _hunt(farm: Node, core: FarmCore) -> Dictionary:
	var m := {}
	var shop: ShopMenu = farm.shop_menu
	await _tap(JOY_BUTTON_START)
	await _tap(JOY_BUTTON_LEFT_SHOULDER)
	await _tap(JOY_BUTTON_DPAD_DOWN)
	await _tap(JOY_BUTTON_A)
	m["bought"] = [shop.shown()["tab"], shop.shown()["selected"], shop.shown()["refusal"], core.money()]
	await _tap(JOY_BUTTON_B)
	var menu: CageMenu = farm.cage_menu
	await _tap(JOY_BUTTON_RIGHT_SHOULDER)
	await _tap(JOY_BUTTON_DPAD_DOWN)  # the Empty Lot
	await _tap(JOY_BUTTON_DPAD_RIGHT)
	await _tap(JOY_BUTTON_DPAD_DOWN)  # past the two Digimon: Store it
	await _tap(JOY_BUTTON_A)
	m["stored"] = menu.shown()["told"]
	await _tap(JOY_BUTTON_DPAD_LEFT)
	for i in 3:
		await _tap(JOY_BUTTON_DPAD_DOWN)
	m["chosen"] = menu.shown()["selected"]
	await _tap(JOY_BUTTON_DPAD_RIGHT)  # no Digimon on a stored cage: the button
	await _tap(JOY_BUTTON_A)
	m["placed"] = menu.shown()["told"]
	await _tap(JOY_BUTTON_B)
	m["closed"] = not menu.visible and not shop.visible
	var sheet: StatusMenu = farm.get_node("Hud/StatusMenu")
	await _tap(JOY_BUTTON_Y)
	m["beside"] = sheet.shown()["home"]
	await _tap(JOY_BUTTON_B)
	await _until(func() -> bool: return core.snapshot()["digimon"][0]["sick"], core)
	m["caught"] = [core.snapshot()["digimon"][0]["sick"], farm.get_node("FarmDirector").status_label.text]
	core.paused = true
	await _tap(JOY_BUTTON_RIGHT_SHOULDER)
	await _tap(JOY_BUTTON_DPAD_UP)  # round to the last: the Beach
	m["last"] = menu.shown()["selected"]
	await _tap(JOY_BUTTON_DPAD_RIGHT)
	await _tap(JOY_BUTTON_DPAD_RIGHT)  # the second Digimon
	await _tap(JOY_BUTTON_A)
	m["moved"] = menu.shown()["told"]
	await _tap(JOY_BUTTON_B)
	await process_frame
	var plots: FarmPlots = farm.get_node("Plots")
	m["in_field"] = not plots.outside("beach", [farm.director.pen_sprites()[1].position])
	return m


func _farm_of(s: Dictionary) -> Dictionary:
	var out := super._farm_of(s)
	out["homes"] = s["digimon"].map(func(d: Dictionary) -> String: return d["home"])
	out["cages"] = s["cages"].map(func(c: Dictionary) -> String: return c["id"])
	return out
