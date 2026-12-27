extends "res://tests/hunt_shots.gd"
## The pictures of remake_health_shots (remake/tests/shots.py health; docs/plano-remake-cuidado-completo.md, task 5), on
## the ROM's own layers and sprites, as the hunt's: the farm telling that its Digimon fell sick, its sheet, the care
## panel, and the panel after a bandage.

const EDITS := {'"injured": false': '"injured": true', '"stress": 0': '"stress": 100', '"fatigue": 0': '"fatigue": 35',
	'"untreated": 0': '"untreated": 240', '"satiety": 4': '"satiety": 2', '"food_on_floor": 0': '"food_on_floor": 4',
	'"food_age": 0': '"food_age": 1440'}


func _day() -> void:
	var sheet: StatusMenu = _farm.get_node("Hud/StatusMenu")
	match _frame:
		60:
			_farm.get_node("FarmCore").advance(5.0)
		70:
			await _shot("health_notice")
			_farm.open_status()
		80:
			await _shot("health_sheet")
			_report("menu_panel", sheet.get_node("%Panel"))
			sheet.open_care()
		90:
			var panel: CarePanel = sheet.get_node("%CarePanel")
			await _shot("health_panel")
			_report("care_panel", panel.get_node("%Panel"))
			panel.get_node("%Bandage").pressed.emit()
			if panel.shown()["result"].is_empty():
				_fail("the bandage told nothing: %s" % [panel.shown()])
		100:
			await _shot("health_result")
			get_tree().quit(0)


func _make_farm(dir: String, minute: int, extra: Array) -> void:
	super._make_farm(dir, minute, extra)
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	for key in EDITS:
		text = text.replace(key, EDITS[key])
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
