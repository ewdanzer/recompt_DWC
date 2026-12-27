extends "res://tests/hunt_shots.gd"
## The pictures of remake_legacy_shots (remake/tests/shots.py legacy; docs/desenho-remake-heranca.md) on the ROM's own
## layers: a well-raised Koromon nobody treated goes back to an egg, the egg's sheet, and the sheet of who hatches, whose
## stats start past the bottom of its species' range.

const EDITS := {'"near_death": false': '"near_death": true', '"dying": 0': '"dying": 1440', '"sick": false': '"sick": true',
	'"sp": \\[\\s*0,\\s*0\\s*\\]': '"sp": [3, 0]', '"hp": \\d+': '"hp": 1', '"satiety": \\d+': '"satiety": 0'}

var _move := ""


func _first() -> Dictionary:
	return _farm.get_node("FarmCore").snapshot()["digimon"][0]


func _day() -> void:
	var sheet: StatusMenu = _farm.get_node("Hud/StatusMenu")
	match _frame:
		60:
			_farm.get_node("FarmCore").advance(5.0)
		70:
			_farm.open_status()
		80:
			var egg := _first()
			_move = egg["legacy_move"]
			if not egg["is_egg"] or egg["legacy"].is_empty() or _move.is_empty():
				_fail("no egg with a legacy: %s" % [egg])
			(sheet._row_of["legacy"] as Control).grab_focus()
		90:
			await _shot("legacy_egg")
			_report("menu_panel", sheet.get_node("%Panel"))
			sheet.close()
			for i in 200:
				if _first()["is_egg"]:
					_farm.get_node("FarmCore").advance(5.0)
		100:
			var born := _first()
			var hp: Array = born["ranges"]["hp"]
			if born["is_egg"] or born["max_hp"] <= hp[0] or born["max_hp"] >= hp[1] or born["legacy_move"] != _move:
				_fail("it was not born with the legacy: %s" % [born])
			_farm.open_status()
		110:
			await _shot("legacy_born")
			get_tree().quit(0)


func _make_farm(dir: String, minute: int, extra: Array) -> void:
	super._make_farm(dir, minute, extra)
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	for key in EDITS:
		text = RegEx.create_from_string(key).sub(text, EDITS[key])
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
