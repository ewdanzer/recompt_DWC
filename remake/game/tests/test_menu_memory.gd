extends RefCounted
## The farm's menus open again where they were (docs/desenho-remake-cursor.md), on the invented layers of hunt_layers.gd.

const Layers := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const Pen := preload("res://tests/test_farm_pen.gd")


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _core(name: String) -> FarmCore:
	TranslationServer.set_locale("pt")
	return Layers.core_with(Files._fresh("memory_" + name), 3)


func _menu(name: String) -> Control:
	var menu: Control = load("res://ui/%s.tscn" % name).instantiate()
	_tree().root.add_child(menu)
	await _tree().process_frame
	return menu


func _done(ok: bool, menu: Control, core: FarmCore, told: Variant) -> bool:
	if not ok:
		print("memory: %s" % [told])
	menu.free()
	core.free()
	return ok


func _focus() -> Control:
	return _tree().root.gui_get_focus_owner()


func test_shop() -> bool:
	var core := _core("shop")
	var menu: ShopMenu = await _menu("shop_menu")
	menu.open(core)
	var ok: bool = menu.shown()["tab"] == "care"
	var care: String = menu.shown()["rows"][1]["id"]
	menu.select(care)
	menu.change_quantity(1)
	var tabs: Array = menu.TABS.keys()
	var other := ""
	for tab: String in tabs:
		if tab == "care":
			continue
		menu.show_tab(tab)
		if menu.shown()["rows"].size() > 1:
			other = tab
			break
	var there: String = menu.shown()["rows"][-1]["id"]
	menu.select(there)
	menu.close()
	menu.open(core)
	var s := menu.shown()
	ok = ok and other != "" and s["tab"] == other and s["selected"] == there and _focus().get_meta("row")["id"] == there
	menu.show_tab("care")
	s = menu.shown()
	ok = ok and s["selected"] == care and s["quantity"] == 1
	return _done(ok, menu, core, [other, there, care, s])


func test_cages() -> bool:
	var core := _core("cages")
	var menu: Control = await _menu("cage_menu")
	menu.open(core)
	var ok: bool = menu.shown()["selected"] == "waiting_room"
	menu.select("empty_lot")
	menu.close()
	menu.open(core)
	ok = ok and menu.shown()["selected"] == "empty_lot" and _focus().get_meta("id") == "empty_lot"
	menu._selected = "volcano"  # one the farm no longer has
	menu.close()
	menu.open(core)
	ok = ok and menu.shown()["selected"] == "waiting_room"
	return _done(ok, menu, core, menu.shown())


func test_gates() -> bool:
	var core := _core("gates")
	var menu: GateMenu = await _menu("gate_menu")
	menu.open(core)
	var last: String = menu.shown()["rows"][-1]["id"]
	var ok: bool = menu.shown()["selected"] == menu.shown()["rows"][0]["id"] and menu.shown()["rows"].size() > 1
	menu.select(last)
	menu.next_partner()
	menu.next_partner()
	menu.close()
	menu.open(core)
	var s := menu.shown()
	ok = ok and s["selected"] == last and s["partner_index"] == 2 and _focus().get_meta("row")["id"] == last
	core.rest(2)  # the partner cannot go now: the first one again
	menu.close()
	menu.open(core)
	ok = ok and menu.shown()["partner_index"] == (0 if core.partners().size() == 2 else 2)
	return _done(ok, menu, core, s)


func test_battles() -> bool:
	var core := _core("battles")
	var menu: MatchMenu = await _menu("match_menu")
	menu.open(core)
	var offers: Array = menu.shown()["offers"]
	var ok: bool = offers.size() > 1 and _focus().get_meta("line")["id"] == offers[0]["id"]
	menu.choose(offers[-1]["id"])
	menu.back()
	ok = ok and menu.shown()["page"] == "offers" and _focus().get_meta("line")["id"] == offers[-1]["id"]
	menu.back()
	menu.open(core)
	ok = ok and _focus().get_meta("line")["id"] == offers[-1]["id"]
	menu._last_offer = "gone"
	menu.back()
	menu.open(core)
	ok = ok and _focus().get_meta("line")["id"] == offers[0]["id"]
	return _done(ok, menu, core, [offers, _focus()])


func test_training_and_care() -> bool:
	_core("panels").free()
	var dir := "user://test_save_memory_panels"
	var file := dir.path_join("layers/facilities.json")  # the playground trains too, as the Empty Lot
	var layer: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(file))
	var second: Dictionary = layer["facilities"][0].duplicate(true)
	second.merge({"id": "playground", "index": 1, "name": "Playground"}, true)
	layer["facilities"].append(second)
	var f := FileAccess.open(file, FileAccess.WRITE)
	f.store_string(RegEx.create_from_string("(\\d)\\.0\\b").sub(JSON.stringify(layer), "$1", true))  # whole numbers again
	f.close()
	var core := Layers.core_on(dir)
	core.start(dir)
	var menu: StatusMenu = await _menu("status_menu")
	menu.core = core
	menu.show_digimon(core.snapshot()["digimon"][0], 540, 0)
	menu.open_care()
	var ok: bool = _focus() == menu.get_node("%CarePanel").get_node("%Bandage")
	var pet: Button = menu.get_node("%CarePanel").get_node("%Pet")
	pet.grab_focus()
	menu.get_node("%CarePanel").close()
	menu.show_index(1)
	menu.open_care()
	ok = ok and _focus() == pet
	menu.get_node("%CarePanel").close()
	var panel: TrainingPanel = menu.get_node("%TrainingPanel")
	menu.open_training()
	var list := panel._list
	ok = ok and _focus() == list.get_child(0) and list.get_child_count() > 1
	(list.get_child(-1) as Button).grab_focus()
	var facility := panel._facility
	panel.close()
	menu.show_index(0)
	menu.open_training()
	ok = ok and panel._facility == facility and _focus() == list.get_child(-1)
	return _done(ok, menu, core, [facility, list.get_child_count(), _focus()])


func test_sheet() -> bool:
	TranslationServer.set_locale("pt")
	var farm: Node = await Pen.new()._farm("memory", ["koromon", "tokomon", "pagumon"])
	var menu: StatusMenu = farm.get_node("Hud/StatusMenu")
	farm.open_status()
	var seen := [menu.digimon_index]
	menu.show_index(2)
	menu.close()
	farm.open_status()
	seen.append(menu.digimon_index)
	menu.close()
	farm.open_status(1)  # a click on a Digimon opens its own
	seen.append(menu.digimon_index)
	menu.close()
	menu.digimon_index = 7  # the farm has fewer now
	farm.open_status()
	seen.append(menu.digimon_index)
	var ok := seen == [0, 2, 1, 0] and menu.visible
	if not ok:
		print("memory: sheet %s" % [seen])
	farm.free()
	return ok


## `menu`'s list, too low for its rows, scrolled so that the focused row is whole inside it.
func _in_view(menu: Control, scroll: ScrollContainer) -> bool:
	for i in 4:
		await _tree().process_frame
	var row := _focus()
	var ok := scroll.is_ancestor_of(row) and scroll.get_global_rect().grow(1.0).encloses(row.get_global_rect())
	if not ok:
		print("memory: %s out of view: %s in %s" % [menu.name, row.get_global_rect(), scroll.get_global_rect()])
	return ok


func test_the_remembered_row_is_in_view() -> bool:
	var core := _core("view")
	var ok := true
	for name: String in ["shop_menu", "cage_menu", "gate_menu", "match_menu"]:
		var menu: Control = await _menu(name)
		var scroll: ScrollContainer = menu.find_child("*Scroll", true, false)
		scroll.custom_minimum_size.y = 120
		scroll.size_flags_vertical = Control.SIZE_SHRINK_BEGIN  # not as high as its neighbour
		menu.open(core)
		if name == "shop_menu":
			menu.show_tab("hunt")
		for i in 4:
			await _tree().process_frame
		var rows: Array = scroll.get_child(0).get_children().filter(func(n: Node) -> bool: return n is Button)
		rows[-1].grab_focus()
		await _tree().process_frame
		scroll.scroll_vertical = 0  # the wheel leaves the row behind
		if name == "match_menu":
			menu.back()
		else:
			menu.close()
		menu.open(core)
		var there: bool = await _in_view(menu, scroll)
		ok = ok and rows.size() > 1 and there
		if name == "shop_menu":  # a short tab in between
			menu.show_tab("care")
			for i in 4:
				await _tree().process_frame
			menu.show_tab("hunt")
			there = await _in_view(menu, scroll)
			ok = ok and there
		menu.free()
	core.free()
	return ok


## A Digimon sold moves the ones after it: the sheet and the gates keep the same one, not the same place.
func test_a_sale_keeps_the_same_digimon() -> bool:
	var farm: Node = await Pen.new()._farm("memory_sale", ["koromon", "tokomon", "pagumon"])
	var sheet: StatusMenu = farm.get_node("Hud/StatusMenu")
	var gates: GateMenu = farm.gate_menu
	farm.open_status(2)
	sheet.close()
	gates.open(farm.core)
	gates.next_partner()
	gates.next_partner()
	var seen := [gates.shown()["partner_index"]]
	gates.close()
	for sold in [0, 1]:  # the first; then itself, now the second
		var after: Dictionary = farm.director.last_snapshot.duplicate(true)  # the farm hears of it first, as from the core
		after["digimon"].remove_at(sold)
		farm.director.apply_snapshot(after)
		farm.mail_menu.sold.emit(sold)
		farm.open_status()
		seen.append(sheet.digimon_index)
		sheet.close()
		gates.open(farm.core)
		seen.append(gates.shown()["partner_index"])
		gates.close()
	var ok := seen == [2, 1, 1, 0, 0]
	if not ok:
		print("memory: sale %s" % [seen])
	farm.free()
	return ok
