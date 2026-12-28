extends RefCounted
## A menu keeps the focus (docs/desenho-remake-cursor.md, "O foco não sai do menu"): on the farm, with every button of
## its own behind, no direction leaves the menu that is open. Godot is asked where each control would send it.

const Layers := preload("res://tests/mail_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const SIDES := {SIDE_LEFT: "left", SIDE_TOP: "up", SIDE_RIGHT: "right", SIDE_BOTTOM: "down"}


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _farm(name: String) -> Node:
	TranslationServer.set_locale("pt")
	var dir := Files._fresh("focus_" + name)
	Layers.core_with(dir, 3, [Layers.TIP, Layers.GIFT], {}).free()
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "core"
	farm.save_dir = dir
	var core: FarmCore = farm.get_node("FarmCore")
	var layers := dir.path_join("layers")
	core.species_json = layers.path_join("species.json")
	core.set_growth_json(layers.path_join("evolutions.json"), layers.path_join("facilities.json"), layers.path_join("rules.json"))
	core.set_battle_json(layers.path_join("battle.json"), layers.path_join("titles.json"))
	core.set_hunt_json(layers.path_join("hunt.json"))
	core.set_shop_json(layers.path_join("shop.json"))
	core.set_letters_json(layers.path_join("letters.json"))
	core.minutes_per_second = 0.0
	_tree().root.add_child(farm)
	await _tree().process_frame
	return farm


func _controls(from: Node) -> Array[Control]:
	var out: Array[Control] = []
	for child in from.find_children("*", "Control", true, false):
		var c := child as Control
		if c.is_visible_in_tree() and c.get_focus_mode_with_override() == Control.FOCUS_ALL:
			out.append(c)
	return out


## Where the directions leave `top`, as "Name left -> Other".
func _leaks(top: Control) -> PackedStringArray:
	for i in 3:
		await _tree().process_frame
	var out := PackedStringArray()
	for c in _controls(top):
		for side: Side in SIDES:
			var to := c.find_valid_focus_neighbor(side)
			if to != null and not top.is_ancestor_of(to):
				out.append("%s %s -> %s" % [top.get_path_to(c), SIDES[side], to.name])
	return out


func _check(where: String, top: Control) -> bool:
	var ok := top.is_visible_in_tree() and not _controls(top).is_empty()
	var leaks := await _leaks(top)
	if not ok:
		push_error("focus: %s is not open" % where)
	for leak in leaks:
		push_error("focus: %s: %s" % [where, leak])
	return ok and leaks.is_empty()


func test_the_farms_menus() -> bool:
	var farm := await _farm("menus")
	var ok := true
	for open: Array in [["open_shop", "ShopMenu"], ["open_cages", "CageMenu"], ["open_mail", "MailMenu"],
			["open_hunt", "GateMenu"], ["open_options", "OptionsMenu"]]:
		farm.call(open[0])
		var menu: Control = farm.get_node("Hud/" + open[1])
		ok = await _check(open[1], menu) and ok
		if open[1] == "GateMenu":
			farm.gate_menu.open_kit()
			ok = await _check("the kit", menu) and ok
		menu.set("visible", false)
	farm.open_match()
	ok = await _check("MatchMenu", farm.match_menu) and ok
	for page in ["free:0", "friend", "practice"]:
		farm.match_menu.choose(page)
		ok = await _check("match " + page, farm.match_menu) and ok
		farm.match_menu.back()
	farm.free()
	return ok


func test_the_sheet_and_its_panels() -> bool:
	var farm := await _farm("sheet")
	farm.open_status(0)
	var sheet: StatusMenu = farm.status_menu
	var ok := await _check("the sheet", sheet)
	for open: Array in [["open_training", "_training"], ["open_guide", "_guide_panel"], ["open_care", "_care_panel"]]:
		sheet.call(open[0])
		var panel: Control = sheet.get(open[1])
		ok = await _check(open[1], panel) and ok
		if open[1] == "_guide_panel":
			var guide: GuidePanel = panel
			(guide.get_node("%Album") as Button).pressed.emit()
			ok = await _check("the Database", guide.get_node("%AlbumPanel")) and ok
			(guide.get_node("%AlbumPanel") as AlbumPanel).close()
			(guide.get_node("%Fusions") as Button).pressed.emit()
			var fusions: Control = guide.get_node("%FusionPanel")
			if fusions.visible:
				ok = await _check("the fusions", fusions) and ok
				fusions.visible = false
		panel.visible = false
	farm.free()
	return ok


func test_the_options_and_theirs() -> bool:
	var farm := await _farm("options")
	farm.open_options()
	var options: OptionsMenu = farm.options_menu
	var ok := true
	for child in options.find_children("*", "Control", true, false):
		if child is ControlsMenu or child is PacksPanel or child is SlotsMenu:
			child.call("open") if not child is SlotsMenu else child.call("open", [{}, {}, {}], false, 0)
			ok = await _check(String(child.name), child) and ok
			(child as Control).visible = false
	farm.free()
	return ok


func test_the_title() -> bool:
	TranslationServer.set_locale("pt")
	Title.save_dir = Files._fresh("focus_title")
	var title: Title = load("res://scenes/title.tscn").instantiate()
	title.open_farm = false
	_tree().root.add_child(title)
	await _tree().process_frame
	var ok := await _check("the title", title)
	(title.get_node("%Slots") as SlotsMenu).open([{}, {}, {}], false, 0)
	ok = await _check("the slots", title.get_node("%Slots")) and ok
	(title.get_node("%Slots") as Control).visible = false
	var options: OptionsMenu = title.get_node("%Options")
	options.open()
	ok = await _check("the title's options", options) and ok
	for name in ["%Controls", "%Packs"]:
		options.get_node(name).call("open")
		ok = await _check(name, options.get_node(name)) and ok
		options.get_node(name).call("close")
		ok = await _check("the options after " + name, options) and ok
		ok = _tree().root.gui_get_focus_owner() != null and ok
	options.close()
	ok = _tree().root.gui_get_focus_owner() == title.get_node("%OptionsButton") and ok
	title.free()
	Title.save_dir = "user://save"
	return ok


## The battle's own buttons (Orders, Speed, Skip) are behind its panels.
func test_the_battles_panels() -> bool:
	var battle: Node = load("res://scenes/battle.tscn").instantiate()
	_tree().root.add_child(battle)
	await _tree().process_frame
	var ok := true
	for name in ["OrdersMenu", "Result", "RoundPanel"]:
		var panel: Control = battle.get_node("Hud/" + name)
		panel.visible = true
		for i in 2:
			await _tree().process_frame
		var behind := _controls(battle.get_node("Hud/Controls"))
		if not behind.is_empty():
			ok = false
			push_error("focus: %s leaves %s behind it" % [name, behind])
		panel.visible = false
		await _tree().process_frame
		ok = not _controls(battle.get_node("Hud/Controls")).is_empty() and ok
	battle.free()
	return ok
