extends "res://tests/hunt_shots.gd"
## The pictures of remake_shop_shots (remake/tests/shots.py shop; docs/plano-remake-loja.md, task 9), on the ROM's own
## layers and sprites, as the hunt's: the shop's three tabs, the kit's page, a bomb in the air and its blast in the
## first gate's field, a sleeping target with every analyzer and the
## radars, the ground items by day with a wild one at the meat (docs/plano-remake-itens-chao.md, task 4), and a light at
## night with those it called.

const Layers := preload("res://tests/hunt_layers.gd")
const SHOP_SHOTS := ["shop_care", "shop_hunt", "shop_upgrades", "kit", "hunt_bomb", "hunt_items", "hunt_radar", "hunt_ground",
		"hunt_light"]
const ITEMS := {"shot_a": 20, "rapid_shot_a": 8, "sleep_shot_a": 5, "stun_shot_b": 3, "normal_bomb": 4,
		"memory_card_64": 1, "digianalyzer_o": 1, "gen_radar_a": 1, "gen_radar_b": 1}
const KIT := ["shot_a", "rapid_shot_a", "sleep_shot_a", "normal_bomb"]
const GROUND_KIT := ["spark_wire_b", "large_meat", "normal_mine", "decoy", "digicatch"]
const LIGHT_KIT := ["blue_light", "yellow_light"]

var _kit_now := KIT


func _day() -> void:
	var shop: ShopMenu = _farm.shop_menu
	match _frame:
		20:
			_farm.open_shop()
			shop.change_quantity(4)
		30:
			await _shot("shop_care")
			_report("shop_panel", shop.get_node("%Panel"))
			shop.show_tab("hunt")
			shop.select("sleep_shot_a")
			shop.change_quantity(2)
		40:
			await _shot("shop_hunt")
			shop.show_tab("upgrades")
			shop.select("family_analyzer")
		50:
			await _shot("shop_upgrades")
			shop.close()
			_farm.open_hunt()
			_farm.gate_menu.open_kit()
		60:
			await _shot("kit")
			_report("kit_panel", _farm.gate_menu.get_node("%KitPanel"))
			_farm.gate_menu.close_kit()
			_farm.gate_menu.enter()
			if _farm.hunt_scene == null:
				_fail("Enter did not open the hunt: %s" % [_farm.gate_menu.shown()])
		90:
			var scene: HuntScene = _farm.hunt_scene
			_wild = _fightable(scene)
			if _wild < 0:
				_fail("no wild one to aim at: %s" % [scene.hunt.snapshot()["wild"]])
				return
			_alone_in_front(scene, _wild)
			scene.input_override = {"act": false}
			_use("normal_bomb")
		100, 170, 240:
			_farm.hunt_scene.input_override = {"use": true}
			_wait_let_go()
		130:
			await _shot("hunt_bomb")
		166:
			await _shot("hunt_items")
			_use("rapid_shot_a")
		230:
			_use("sleep_shot_a")
		320:
			var scene: HuntScene = _farm.hunt_scene
			var s := scene.shown()
			if s["statuses"][_wild] != "sleep" or s["info"].size() != 7 or s["radar"] == null:
				_fail("no sleeping target, lines or radar: %s" % [s])
				return
			await _shot("hunt_radar")
			_kit_now = GROUND_KIT
			_next("three")
			_open_farm("shop_shots_ground", 540, [])


## The ground items by day: the wire, a mine, a trap and a decoy put down round the tamer, a wild one at the meat.
func _three() -> void:
	match _frame:
		20:
			_farm.open_hunt()
			_farm.gate_menu.enter()
		60:
			var scene: HuntScene = _farm.hunt_scene
			_wild = _fightable(scene)
			_alone_in_front(scene, _wild)
			scene.wild_sprites()[_wild].position = Vector3(3, 0, 1)
			for put: Array in [["spark_wire_b", Vector2(-1, -3), Vector2(0, -1)], ["normal_mine", Vector2(-1, 2), Vector2(0, 1)],
					["digicatch", Vector2(-5, 3), Vector2(0, 1)], ["decoy", Vector2(-6, 0), Vector2(0, -1)],
					["large_meat", Vector2(-2, 1), Vector2(1, 0)]]:
				scene.set_tamer(put[1], put[2])
				scene._item_wait = 0.0
				_use(put[0])
				scene.use_item()
			scene.set_tamer(Vector2(-3, 2), Vector2(1, 0))
			if scene.shown()["ground"].size() != 5:
				_fail("not every item went down: %s" % [scene.shown()["ground"]])
		260:
			await _shot("hunt_ground")
			_kit_now = LIGHT_KIT
			_next("night")
			_open_farm("shop_shots_light", 900, [])


func _night() -> void:
	match _frame:
		20:
			_farm.open_hunt()
			_farm.gate_menu.enter()
		60:
			var scene: HuntScene = _farm.hunt_scene
			var before: int = scene.shown()["wild_count"]
			_alone_in_front(scene, 0)
			_use("blue_light")
			scene.use_item()
			if scene.shown()["wild_count"] != before + 2:
				_fail("the light called no one: %s" % [scene.shown()])
				return
			for i in [before, before + 1]:
				scene.wild_sprites()[i].position = Vector3(2 + 2 * (i - before), 0, -3)
		160:
			await _shot("hunt_light")
			get_tree().quit(0)


## Chooses the kit's `id` for the next use.
func _use(id: String) -> void:
	_farm.hunt_scene._kit_slot = _kit_now.find(id)


func _wait_let_go() -> void:
	await get_tree().physics_frame
	await get_tree().physics_frame
	_farm.hunt_scene.input_override = {"use": false}


func _make_farm(dir: String, minute: int, extra: Array) -> void:
	super._make_farm(dir, minute, extra)
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	var edits := Layers.with_items(_items(), _kit_now)
	edits['"money": 10000'] = '"money": 12345'
	edits['"rank": 0'] = '"rank": 2'
	for key: String in edits:
		text = text.replace(key, edits[key])
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	var again := FarmCore.new()  # a load and a save: the edited file is whole again
	again.set_species_json(RomCache.layer_path("species.json"))
	again.start(dir)
	again.save()
	again.free()


func _items() -> Dictionary:
	var out := ITEMS.duplicate()
	for id: String in GROUND_KIT + LIGHT_KIT:
		out[id] = 3
	return out
