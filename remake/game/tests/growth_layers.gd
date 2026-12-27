extends RefCounted
## For the Godot tests: the four base-layer files with invented numbers (as remake/core/tests/growth_fixture.hpp;
## nothing here comes from the ROM). Botamon's branches are the design's: Holy 20 -> Tokomon, Dark 20 -> Pagumon,
## otherwise Koromon at the deadline.

const CATEGORIES := ["virus", "vaccine", "data", "dragon", "beast", "aquatic", "bird", "machine", "holy",
		"insect_plant", "dark", "heat", "cold", "thunder", "light", "darkness", "hp", "tp", "attack", "defense",
		"wisdom", "speed"]


static func _species(id: String, index: int, stage: int, deadline: int, hp: int, heat: int, attack := 0) -> Dictionary:
	return {"id": id, "index": index, "name": id.to_upper(), "sprite_base": "m_" + id, "stage": stage,
		"care": {"max_satiety": 6}, "deadline": deadline, "size": 12,
		"stat_levels": {"hp": hp, "tp": 0, "attack": attack, "defense": 0, "wisdom": 0, "speed": 0, "heat": heat,
			"cold": 0, "thunder": 0, "light": 0, "darkness": 0}}


static func species_layer(botamon_deadline := 1440) -> String:
	return JSON.stringify({"layer": "base", "format": 1, "extractor": 4, "species": [
		_species("digitama", 1, 0, 60, 0, 0), _species("botamon", 14, 1, botamon_deadline, 1, 1),
		_species("koromon", 21, 2, 5760, 2, 2, 2), _species("tokomon", 24, 2, 5760, 2, 2, 2),
		_species("pagumon", 26, 2, 5760, 2, 2, 2), _species("numemon", 60, 3, 11520, 5, 4),
		_species("monzaemon", 100, 4, 17280, 8, 6)]})


static func _path(from: String, to: String, priority: int, is_default: bool, requirements: Array) -> Dictionary:
	return {"from": from, "to": to, "priority": priority, "default": is_default, "requirements": requirements}


static func evolutions_layer() -> String:
	return JSON.stringify({"layer": "base", "format": 2, "extractor": 4, "evolutions": [
		_path("botamon", "tokomon", 30, false, [{"kind": "affinity", "affinity": "holy", "min": 20}]),
		_path("botamon", "pagumon", 20, false, [{"kind": "affinity", "affinity": "dark", "min": 20}]),
		_path("botamon", "koromon", 10, true, []),
		_path("numemon", "monzaemon", 10, false, [{"kind": "battles", "min": 5}])]})


## The Empty Lot of the design (defense up, attack down), with a holy outcome so a test can reach Tokomon.
static func facilities_layer(holy := 0) -> String:
	var third := [{"category": "light", "amount": 6}, {"category": "darkness", "amount": -6}]
	if holy > 0:
		third = [{"category": "holy", "amount": holy}]
	return JSON.stringify({"layer": "base", "format": 1, "extractor": 4, "facilities": [
		{"id": "empty_lot", "index": 0, "name": "Empty Lot", "capacity": 2, "outcomes": [
			{"weight": 70, "gains": [{"category": "defense", "amount": 5}, {"category": "attack", "amount": -4}]},
			{"weight": 20, "gains": [{"category": "insect_plant", "amount": 6}, {"category": "machine", "amount": -6}]},
			{"weight": 10, "gains": third}],
		"effects": [{"kind": "satiety", "amount": -1}, {"kind": "hp", "amount": -120},
			{"kind": "fatigue", "amount": 1}]},
		{"id": "waiting_room", "index": 35, "name": "Waiting Room", "capacity": 8, "outcomes": [], "effects": []}]})


static func rules_layer() -> String:
	var table := []
	for r in 25:
		var o := 10 + 4 * r
		table.append({"hp": 200 + 80 * r, "tp": o, "attack": o, "defense": o, "wisdom": o, "speed": o, "ap": o})
	var ranks := []
	for r in 10:
		ranks.append({"max_stage": 3 + r / 2 if r < 8 else 6, "capacity": 64 + 16 * r, "cells": 8 + r,
			"cage_levels": 1 if r < 6 else (2 if r < 8 else 3)})
	var modifiers := {}
	for i in CATEGORIES.size():
		var jitter := 4 if i < 11 else (20 if i == 16 else 2)
		modifiers[CATEGORIES[i]] = {"summer": 10 if i == 16 else 2, "winter": 0, "level1": 2, "level2": 3,
			"jitter": jitter}
	modifiers["effect_satiety"] = {"summer": 0, "winter": 0, "level1": 1, "level2": 1, "jitter": 0}
	modifiers["effect_hp"] = {"summer": 0, "winter": 0, "level1": 2, "level2": 3, "jitter": 50}
	modifiers["effect_battles"] = {"summer": 0, "winter": 0, "level1": 1, "level2": 1, "jitter": 0}
	modifiers["effect_stress"] = {"summer": 0, "winter": 0, "level1": 1, "level2": 1, "jitter": 0}
	modifiers["effect_bond"] = modifiers["effect_stress"]
	modifiers["effect_fatigue"] = {"summer": 0, "winter": 1, "level1": 1, "level2": 1, "jitter": 0}
	return JSON.stringify({"layer": "base", "format": 1, "extractor": 4, "stat_table": table, "ranks": ranks,
		"extension_by_stage": [60, 5760, 11520, 17280, 24480, 30240, 0], "modifiers": modifiers})


## The acceptance's test facility: the Empty Lot with one outcome, Holy +7, that costs only fatigue (the fixture's own
## Empty Lot cannot reach a Botamon path before the HP cost makes the Digimon too weak to train).
static func holy_lot_layer() -> String:
	return JSON.stringify({"layer": "base", "format": 1, "extractor": 4, "facilities": [
		{"id": "empty_lot", "index": 0, "name": "Empty Lot", "capacity": 2, "outcomes": [
			{"weight": 100, "gains": [{"category": "holy", "amount": 7}]}],
		"effects": [{"kind": "fatigue", "amount": 1}]}]})


## Writes the four files into `dir` (made if missing) and returns their paths by name; `facilities` replaces the
## facilities layer's text when given.
static func write(dir: String, botamon_deadline := 1440, holy := 0, facilities := "") -> Dictionary:
	DirAccess.make_dir_recursive_absolute(dir)
	var texts := {"species": species_layer(botamon_deadline), "evolutions": evolutions_layer(),
		"facilities": facilities if not facilities.is_empty() else facilities_layer(holy), "rules": rules_layer()}
	var paths := {}
	for name in texts:
		var path: String = dir.path_join(name + ".json")
		var f := FileAccess.open(path, FileAccess.WRITE)
		f.store_string(texts[name])
		f.close()
		paths[name] = path
	return paths


## A FarmCore on these layers with the new game's farm (no save).
static func core(dir: String, botamon_deadline := 1440, holy := 0) -> FarmCore:
	var c := _core_on(write(dir, botamon_deadline, holy))
	c.start_new()
	return c


## A FarmCore on these layers whose Digimon is `species` at `stage`: the new game's farm saved in `dir` (an empty
## folder), edited as outside the game (the checksum left as it was) and loaded again. Its values stay the Botamon's.
static func core_as(dir: String, species: String, stage: int) -> FarmCore:
	var paths := write(dir.path_join("layers"))
	var maker := _core_on(paths)
	maker.start(dir)
	maker.save()
	maker.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	text = text.replace('"species": "botamon"', '"species": "%s"' % species).replace('"stage": 1', '"stage": %d' % stage)
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	var c := _core_on(paths)
	c.start(dir)
	return c


static func _core_on(paths: Dictionary) -> FarmCore:
	var c := FarmCore.new()
	c.species_json = paths["species"]
	c.set_growth_json(paths["evolutions"], paths["facilities"], paths["rules"])
	return c
