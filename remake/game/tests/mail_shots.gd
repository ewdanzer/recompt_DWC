extends "res://tests/hunt_shots.gd"
## The pictures of remake_mail_shots (remake/tests/shots.py mail; docs/plano-remake-cartas.md, task 6), on the ROM's own
## layers and sprites, as the hunt's: a farm of three with letters in the box and its button, an offer for a
## Digimon, the game's own words for the injured, a challenge and its team page, and the President's letter.

const MAIL_SHOTS := ["farm_mail", "mail_offer", "mail_own", "mail_challenge", "mail_team", "mail_president"]
## A full box: four.
const LETTERS := [{"record": 94, "minutes": 180, "read": false, "digimon": 1, "price": 1500},
	{"record": 85, "minutes": 340, "read": false},
	{"record": 123, "minutes": 300, "read": false, "challenge": "challenge_101", "field": 0},
	{"record": 173, "minutes": 0, "read": true, "challenge": "challenge_151", "field": 0}]


func _day() -> void:
	var menu: MailMenu = _farm.mail_menu
	match _frame:
		1:
			_farm.queue_free()
			_farm = null
			_open_farm("mail_shots", 540, _three_species())
			_frame = 1
		90:
			await _shot("farm_mail")
			_farm.open_mail()
			if menu.shown()["rows"].size() != LETTERS.size():
				_fail("not every letter is in the box: %s" % [menu.shown()])
		100, 110, 120:
			var i := _frame / 10 - 10
			await _shot(["mail_offer", "mail_own", "mail_challenge"][i])
			if i == 0:
				_report("mail_panel", menu.get_node("%Panel"))
			if i < 2:
				menu.select(i + 1)
			else:
				menu.accept()
		140:
			if not _farm.match_menu.visible:
				_fail("the challenge did not open its team page: %s" % [menu.shown()])
				return
			await _shot("mail_team")
			_farm.match_menu.back()
			_farm.open_mail(_farm.get_node("FarmCore").mail().size() - 1)
		150:
			await _shot("mail_president")
			get_tree().quit(0)


func _make_farm(dir: String, minute: int, extra: Array) -> void:
	super._make_farm(dir, minute, extra)
	if extra.is_empty():
		return
	var path := dir.path_join("farm.json")
	var save: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(path))
	var text := FileAccess.get_file_as_string(path)
	var from := text.find("[", text.find('"letters":'))
	text = text.substr(0, from) + JSON.stringify(LETTERS) + text.substr(text.find("]", from) + 1)
	assert(save["farm"]["mail"]["letters"].is_empty())
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	var again := FarmCore.new()  # a load and a save: the edited file is whole again
	again.set_species_json(RomCache.layer_path("species.json"))
	again.start(dir)
	again.save()
	again.free()
