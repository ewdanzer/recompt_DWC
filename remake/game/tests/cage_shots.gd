extends "res://tests/hunt_shots.gd"
## The pictures of remake_cage_shots (remake/tests/shots.py cages; docs/plano-remake-fazenda.md, task 6), on the ROM's
## own layers and sprites, as the hunt's: a farm of rank 4 with three Digimon and eight cages, the cages' menu, the same
## with one cage overcrowded, the shop's Farm tab, the sheet of one that lives there, and the farm at night.

const EDITS := {'"waste": []': '"waste": [{"digimon": 0, "species": "koromon", "minutes": 1, "cage": "waiting_room"},'
	+ ' {"digimon": 0, "species": "koromon", "minutes": 2, "cage": "waiting_room"}, {"digimon": 2, "species": "koromon", "minutes": 3, "cage": "waiting_room"}]',
	'"rank": 0': '"rank": 4', '"money": 10000': '"money": 90000'}
const CAGES := ["mini_volcano", "grassland", "zoo", "mini_mountain"]


func _ready() -> void:
	TranslationServer.set_locale("pt")
	super._ready()


func _day() -> void:
	var core: FarmCore = _farm.get_node("FarmCore")
	match _frame:
		20:
			for id: String in CAGES:
				var refusal := core.buy_cage(id)
				if not refusal.is_empty():
					_fail("could not buy %s: %s" % [id, refusal])
			for id: String in ["feeder", "cleaner", "cleaner", "trainer", "trainer", "trainer"]:
				var refusal := core.improve_routine(id)
				if not refusal.is_empty():
					_fail("could not buy the %s: %s" % [id, refusal])
			core.turn_routine("trainer", false)
			for move: Array in [[1, "grassland"], [2, "zoo"]]:
				core.move_home(move[0], move[1])
			for i in [0, 0, 1]:
				core.feed(i)
		90:
			await _shot("cages_field")
			_farm.open_cages()
			_farm.cage_menu.select("grassland")
		100:
			await _shot("cages_menu")
			_report("cage_panel", _farm.cage_menu.get_node("%Panel"))
			_farm.cage_menu.select("mini_volcano")
			for i in 3:
				_farm.cage_menu.bring(i)
		110:
			await _shot("cages_full")
			_farm.cage_menu.close()
			_farm.open_shop()
			_farm.shop_menu.show_tab("farm")
		120:
			await _shot("cages_shop")
			_report("shop_panel", _farm.shop_menu.get_node("%Panel"))
			_farm.shop_menu.close()
			_farm.open_status()
			(_farm.status_menu._row_of["home"] as Control).grab_focus()
		130:
			await _shot("cages_sheet")
			_report("sheet_panel", _farm.status_menu.get_node("%Panel"))
			_farm.status_menu.close()
			_farm.director.force_minute = 1290
		160:
			await _shot("cages_night")
			get_tree().quit(0)


func _make_farm(dir: String, minute: int, _extra: Array) -> void:
	super._make_farm(dir, minute, _three_species())
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	for key in EDITS:
		text = text.replace(key, EDITS[key])
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
