extends RefCounted
## For the Godot tests of the letters: a letters layer with the original's record numbers and invented texts, prices
## and amounts, as remake/core/tests/mail_fixture.hpp (nothing here comes from the ROM), over hunt_layers.gd's.

const Hunt := preload("res://tests/hunt_layers.gd")
const TIP := {"record": 3, "minutes": 300, "read": false}
const GIFT := {"record": 185, "minutes": 200, "read": false, "species": "koromon"}
const DIGIMON := {"record": 109, "minutes": 0, "read": false, "species": "tokomon"}
const OFFER := {"record": 94, "minutes": 100, "read": false, "digimon": 1, "price": 900}
const CHALLENGE := {"record": 123, "minutes": 60, "read": false, "challenge": "challenge_101", "field": 1}
const PRESIDENT := {"record": 173, "minutes": 0, "read": false, "challenge": "challenge_151", "field": 0}


static func letters_layer() -> String:
	var letters := []
	for n in 200:
		var one := {"record": n, "sender": 3, "text": "Letter %d" % n, "minutes": 360, "forced": n == 173}
		if n >= 82 and n <= 93:
			one["sender"] = 12
		if n >= 94 and n <= 105:
			one["sender"] = 5
			one["text"] = "Letter %d: [5] for [4]" % n
			one["attachment"] = {"kind": "buy", "value": 0}
		elif n >= 109 and n <= 116:
			one["forced"] = true
			one["minutes"] = 0
			one["attachment"] = {"kind": "digimon", "value": 0}
		elif n >= 123 and n <= 174:
			var fight := 151 if n >= 173 else n - 22
			one["sender"] = 1 if n >= 173 else 5 + (n - 123) / 10
			one["attachment"] = {"kind": "battle", "value": fight, "challenge": "challenge_%d" % fight}
		elif n >= 185 and n < 190:
			one["text"] = "Letter %d: [5] found [4]" % n
			one["attachment"] = {"kind": "money", "value": 10 * (n - 184)}
		if n == 173:
			one["minutes"] = 0
		if n == 2:
			one["sender"] = 0
		letters.append(one)
	var prices := []
	for id in ["botamon", "koromon", "tokomon", "pagumon", "numemon", "monzaemon", "andromon"]:
		prices.append({"species": id, "price": 1000})
	return JSON.stringify({"layer": "base", "format": 1, "extractor": 8, "senders": ["Boss", "Boss 2", "Elder", "Keeper",
		"Ann", "Ben", "Cid", "Dot", "Eve", "Fay", "Gil", "Info"], "letters": letters, "prices": prices,
		"challenge_stages": [3, 3, 3, 3, 3, 4, 4, 4, 4, 4]})


static func write(dir: String) -> String:
	DirAccess.make_dir_recursive_absolute(dir)
	var path := dir.path_join("letters.json")
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(letters_layer())
	f.close()
	return path


## A FarmCore on the layers of `dir`, the letters' too, not started.
static func core_on(dir: String) -> FarmCore:
	var c := Hunt.core_on(dir)
	c.set_letters_json(write(dir.path_join("layers")))
	return c


## hunt_layers.gd's core_with: `count` Koromon, and `letters` in the box on day 1, whose own letter already came.
static func core_with(dir: String, count: int, letters := [], edits := {}) -> FarmCore:
	Hunt.core_with(dir, count, edits).free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	var open := text.find("{", text.find('"mail":'))
	var depth := 0
	for i in range(open, text.length()):
		depth += int(text[i] == "{") - int(text[i] == "}")
		if depth == 0:
			text = text.substr(0, open) + JSON.stringify({"letters": letters, "told": [], "tip": 0, "day": 0,
				"title_day": 0}) + text.substr(i + 1)
			break
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	var c := core_on(dir)
	c.start(dir)
	return c
