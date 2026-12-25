extends RefCounted
## For the Godot tests of the hunt: a hunt layer in hunt.schema.json's format with invented gates, fees and lists over
## battle_layers.gd's species (as remake/core/tests/hunt_fixture.hpp; nothing here comes from the ROM). gate_0 is open
## and free (its winter night empty), gate_1 opens at rank 2 for 300, gate_2 with the Bloom Cup (title_3) for 1000.

const Battle := preload("res://tests/battle_layers.gd")
## Edits of core_as's Koromon record (farm.json): STRONG wins every fight with the fixture's wild ones, WEAK loses them.
const STRONG := {'"attack": 10': '"attack": 999', '"defense": 11': '"defense": 999', '"speed": 11': '"speed": 999',
	'"wisdom": 11': '"wisdom": 999', '"max_hp": 320': '"max_hp": 9000', '"hp": 320': '"hp": 9000'}
const WEAK := {'"attack": 10': '"attack": 1', '"defense": 11': '"defense": 1', '"speed": 11': '"speed": 1',
	'"wisdom": 11': '"wisdom": 1', '"max_hp": 320': '"max_hp": 10', '"hp": 320': '"hp": 10'}


static func _list(count: int, entries: Array) -> Dictionary:
	return {"count": count,
		"entries": entries.map(func(e: Array) -> Dictionary: return {"species": e[0], "weight": e[1]})}


static func _gate(k: int, name: String, terrain: String, fee: int, unlock: Dictionary, day: Array,
		night: Array) -> Dictionary:
	return {"id": "gate_%d" % k, "index": k, "name": name, "description": "The %s." % name, "terrain": terrain,
		"fee": fee, "icon": k, "unlock": unlock, "lists": {"day": day, "night": night}}


static func hunt_layer() -> String:
	var spring := _list(4, [["koromon", 2], ["tokomon", 1], ["pagumon", 1]])
	var day := _list(2, [["tokomon", 1], ["pagumon", 1]])
	var night := _list(3, [["pagumon", 2], ["numemon", 1]])
	var empty := _list(0, [])
	var hills := _list(2, [["numemon", 1], ["monzaemon", 1]])
	var plant := _list(2, [["andromon", 1], ["monzaemon", 1]])
	return JSON.stringify({"layer": "base", "format": 1, "extractor": 6, "gates": [
		_gate(0, "Meadow", "Grass", 0, {"kind": "always", "value": 0}, [spring, day, day, day],
			[night, night, night, empty]),
		_gate(1, "Hills", "Canyon", 300, {"kind": "rank", "value": 2}, [hills, hills, hills, hills],
			[hills, hills, hills, hills]),
		_gate(2, "Plant", "Factory", 1000, {"kind": "title", "value": 3, "title": "title_3"},
			[plant, plant, plant, plant], [plant, plant, plant, plant])]})


## Writes hunt.json into `dir` (made if missing) and returns its path.
static func write(dir: String) -> String:
	DirAccess.make_dir_recursive_absolute(dir)
	var path := dir.path_join("hunt.json")
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(hunt_layer())
	f.close()
	return path


## battle_layers.gd's core_as with the hunt layer too (in the same layers folder).
static func core_as(dir: String, species: String, stage: int, edits := {}) -> FarmCore:
	var c := Battle.core_as(dir, species, stage, edits)
	c.set_hunt_json(write(dir.path_join("layers")))
	return c


## A FarmCore on the layers of `dir` (as core_as made them), with the hunt layer.
static func core_on(dir: String) -> FarmCore:
	var layers := dir.path_join("layers")
	var c := Battle.core_on({"species": layers.path_join("species.json"),
		"evolutions": layers.path_join("evolutions.json"), "facilities": layers.path_join("facilities.json"),
		"rules": layers.path_join("rules.json"), "battle": layers.path_join("battle.json"),
		"titles": layers.path_join("titles.json")})
	c.set_hunt_json(layers.path_join("hunt.json"))
	return c


## core_as's Koromon farm (stage 2) with its record copied to `count` Digimon, edited as outside the game.
static func core_with(dir: String, count: int, edits := {}) -> FarmCore:
	var c := core_as(dir, "koromon", 2, edits)
	c.save()
	c.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	var open := text.find("{", text.find('"digimon": ['))
	var depth := 0
	var close := open
	for i in range(open, text.length()):
		if text[i] == "{":
			depth += 1
		elif text[i] == "}":
			depth -= 1
			if depth == 0:
				close = i
				break
	var record := text.substr(open, close - open + 1)
	var copies := PackedStringArray()
	for k in count:
		copies.append(record)
	text = text.substr(0, open) + ", ".join(copies) + text.substr(close + 1)
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	c = core_on(dir)
	c.start(dir)
	return c
