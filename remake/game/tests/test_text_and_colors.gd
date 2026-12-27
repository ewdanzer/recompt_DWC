extends RefCounted
## The size of the text and the safe colours (docs/desenho-remake-conforto.md, "Texto e cores"). The autoload Settings is
## left as it was.

const SCREEN := Rect2(0, 0, 1920, 1080)


func _tree() -> SceneTree:
	return Engine.get_main_loop() as SceneTree


func _frames(n := 3) -> void:
	for i in n:
		await _tree().process_frame


func _done(ok: bool) -> bool:
	Settings.load_settings()
	return ok


func test_the_text_grows_and_goes_back() -> bool:
	Settings.load_settings()
	var labels := []
	for kind: StringName in [&"", &"Hint", &"Chip", &"Title", &"Size48", &"Size20"]:
		var label := Label.new()
		label.theme_type_variation = kind
		_tree().root.add_child(label)
		labels.append(label)
	var sizes := func() -> Array: return labels.map(func(l: Label) -> int: return l.get_theme_font_size("font_size"))
	var before: Array = sizes.call()
	Settings.text_size = 2
	var after: Array = sizes.call()
	Settings.text_size = 1
	Settings.text_size = 0
	var ok: bool = before == [28, 22, 24, 46, 48, 20] and after == [36, 29, 31, 60, 62, 26] and sizes.call() == before
	ok = ok and Settings.font(30) == 30
	for l: Label in labels:
		l.free()
	return _done(ok)


## Whatever a panel holds, it stays on the screen: here each one asks for more than the screen has.
func test_every_panel_shrinks_to_fit() -> bool:
	var ok := true
	var seen := 0
	for folder in ["res://ui", "res://scenes"]:
		for file in DirAccess.get_files_at(folder):
			if not file.ends_with(".tscn") or file in ["farm.tscn", "hud.tscn"]:  # their menus are in ui/
				continue
			var text := FileAccess.get_file_as_string(folder.path_join(file))
			if not text.contains("[node name=\"Panel\" type=\"PanelContainer\""):
				continue
			var screen: Node = load(folder.path_join(file)).instantiate()
			if screen is Title:
				screen.open_farm = false
				Title.save_dir = "user://test_no_such_save"
			_tree().root.add_child(screen)
			if screen is CanvasItem:
				screen.visible = true
			var panel: Control = screen.find_child("Panel", true, false)
			var was := panel.custom_minimum_size
			panel.custom_minimum_size = Vector2(2300, 1500)
			await _frames()
			var fits := SCREEN.encloses(panel.get_global_rect()) and panel.scale.x < 1.0
			panel.custom_minimum_size = Vector2(300, 200)
			panel.size = Vector2.ZERO
			await _frames()
			fits = fits and SCREEN.encloses(panel.get_global_rect()) and (panel.scale == Vector2.ONE or panel.size.y > 1040.0)
			if not fits:
				print("%s: %s scale %s" % [file, panel.get_global_rect(), panel.scale])
			panel.custom_minimum_size = was
			ok = ok and fits
			seen += 1
			screen.free()
	Title.save_dir = "user://save"
	return _done(ok and seen >= 15)


## The farm's buttons and its clock, with the largest text: on the screen and none over another.
func test_the_farms_hud_has_room_at_the_largest_text() -> bool:
	TranslationServer.set_locale("pt")
	Settings.load_settings()
	Settings.text_size = 2
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	farm.source = "core"
	farm.save_dir = ""
	_tree().root.add_child(farm)
	await _frames(4)
	var rects := []
	for button: Node in farm.get_node("Hud").get_children():
		if button is Button and button.visible:
			rects.append((button as Button).get_global_rect())
	var ok := rects.size() == 7 and SCREEN.encloses(farm.clock_bar.get_global_rect())
	for i in rects.size():
		ok = ok and SCREEN.encloses(rects[i])
		for j in i:
			ok = ok and not (rects[i] as Rect2).intersects(rects[j])
	if not ok:
		print(rects, farm.clock_bar.get_global_rect())
	farm.free()
	return _done(ok)


func test_the_safe_colours_change_bars_and_states() -> bool:
	Settings.load_settings()
	var bar := ProgressBar.new()
	bar.theme_type_variation = &"HpBar"
	_tree().root.add_child(bar)
	var fill := func() -> Color: return (bar.get_theme_stylebox("fill") as StyleBoxFlat).bg_color
	var normal: Color = fill.call()
	var ok: bool = normal.is_equal_approx(Color(0.35, 0.82, 0.45)) and Settings.color("hp").is_equal_approx(normal)
	Settings.safe_colors = true
	ok = ok and (fill.call() as Color).is_equal_approx(Settings.color("hp")) and not normal.is_equal_approx(fill.call())
	for name: String in GameSettings.COLORS:
		ok = ok and GameSettings.SAFE_COLORS.has(name)
	Settings.safe_colors = false
	ok = ok and (fill.call() as Color).is_equal_approx(normal)
	bar.free()
	return _done(ok)


## In a group shown together, no two of the safe colours are near, also for who does not tell red from green
## (Viénot 1999, on linear RGB).
func test_the_safe_colours_are_told_apart() -> bool:
	var ok := true
	for group: Array in [["hp", "tp"], ["state_healthy", "state_injured", "state_sick", "state_near_death"],
			["none", "heat", "cold", "thunder", "darkness"]]:
		for i in group.size():
			for j in i:
				var a := _deuteranope(GameSettings.SAFE_COLORS[group[i]])
				var b := _deuteranope(GameSettings.SAFE_COLORS[group[j]])
				var far := Vector3(a.r - b.r, a.g - b.g, a.b - b.b).length()
				if far < 0.15:
					print(group[i], " ", group[j], " ", far)
				ok = ok and far >= 0.15
	return ok


func _deuteranope(c: Color) -> Color:
	var l := c.srgb_to_linear()
	var rg := 0.29275 * l.r + 0.70725 * l.g
	var b := -0.02234 * l.r + 0.02234 * l.g + l.b
	return Color(rg, rg, clampf(b, 0.0, 1.0)).linear_to_srgb()
