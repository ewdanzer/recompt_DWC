## The items' icons (docs/desenho-remake-icones.md): each screen draws the shop record's, from the cache, and goes on
## without them when they are not there. The icons here are invented.
extends RefCounted

const Layers := preload("res://tests/hunt_layers.gd")
const Files := preload("res://tests/test_save_files.gd")
const CACHE := "user://test_save_icons_cache"


static func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("icons: %s" % [what])
	return ok


## `run` with a cache whose icon `k` is 4 + k wide, for each of `records`.
static func _with(records: Array, run: Callable) -> bool:
	var before := RomCache.cache_dir
	Files._remove_tree(CACHE)
	RomCache.cache_dir = CACHE
	RomCache._icons.clear()
	DirAccess.make_dir_recursive_absolute(CACHE.path_join("icons"))
	for k: int in records:
		Image.create(4 + k, 8, false, Image.FORMAT_RGBA8).save_png(CACHE.path_join("icons/%03d.png" % k))
	var ok: bool = await run.call()
	RomCache.cache_dir = before
	RomCache._icons.clear()
	Files._remove_tree(CACHE)
	return ok


func test_the_cache_gives_them() -> bool:
	return await _with([0, 16], func() -> bool:
		var icon := RomCache.icon(16)
		return _check(icon != null and icon.get_width() == 20 and RomCache.icon(16) == icon, "one, kept") \
			and _check(RomCache.icon(17) == null and RomCache.icon(-1) == null, "none"))


func test_what_has_a_record() -> bool:
	var core := Layers.core_as(Files._fresh("icons_record"), "koromon", 2)
	var ok := _check(core.item_record("food") == 0 and core.item_record("shot_a") == 16 and core.item_record("x") == -1, "items")
	core.free()
	return ok


func test_the_shop_and_the_kit() -> bool:
	return await _with([0, 16], func() -> bool:
		var tree := Engine.get_main_loop() as SceneTree
		var core := Layers.core_as(Files._fresh("icons_shop"), "koromon", 2)
		var shop: ShopMenu = load("res://ui/shop_menu.tscn").instantiate()
		tree.root.add_child(shop)
		await tree.process_frame
		shop.open(core)
		var big: TextureRect = shop.get_node("%Icon")
		var ok := _check(shop._buttons[0].icon == RomCache.icon(0) and shop._buttons[1].icon == null, "care")
		ok = _check(big.visible and big.texture == RomCache.icon(0), "the chosen one") and ok
		shop.select("protein")
		ok = _check(not big.visible, "one without") and ok
		shop.free()
		var gates: GateMenu = load("res://ui/gate_menu.tscn").instantiate()
		tree.root.add_child(gates)
		await tree.process_frame
		gates.open(core)
		gates.open_kit()
		var button: Button = gates._kit_buttons[0]
		ok = _check(button.get_meta("id") == "shot_a" and button.icon == RomCache.icon(16), "the kit") and ok
		gates.free()
		core.free()
		return ok)


func test_the_hunt_and_the_care() -> bool:
	return await _with([1, 2, 3, 16], func() -> bool:
		var tree := Engine.get_main_loop() as SceneTree
		var core := Layers.core_as(Files._fresh("icons_hunt"), "koromon", 2)
		var care: CarePanel = load("res://ui/care_panel.tscn").instantiate()
		tree.root.add_child(care)
		await tree.process_frame
		care.open(core, 0)
		var ok := true
		for pair: Array in [["%Protein", 1], ["%Bandage", 2], ["%Medicine", 3]]:
			ok = _check((care.get_node(pair[0]) as Button).icon == RomCache.icon(pair[1]), pair) and ok
		ok = _check((care.get_node("%Pet") as Button).icon == null, "petting") and ok
		care.free()
		core.set_kit(PackedStringArray(["shot_a"]))
		var hunt := core.begin_hunt("gate_0")
		var scene: HuntScene = load("res://scenes/hunt.tscn").instantiate()
		tree.root.add_child(scene)
		scene.start(core, hunt, {"id": "gate_0", "terrain": "Grass", "night": false, "name": "Meadow"})
		var pictures := scene.get_node("%KitSlots").find_children("*", "TextureRect", true, false)
		ok = _check(pictures.size() == 1 and pictures[0].texture == RomCache.icon(16), pictures) and ok
		core.finish_hunt(hunt, PackedInt32Array())
		scene.free()
		core.free()
		return ok)
