extends RefCounted
## For the Godot tests of the battle: the six base-layer files with invented numbers (as
## remake/core/tests/battle_fixture.hpp; nothing here comes from the ROM). The species are growth_layers.gd's with a
## battle: every one from Baby II up has the moves "<id>_normal" and "<id>_special". The Spring Cup is on the new
## game's day (spring, day 1) and the farm's Mini Infirmary gives HP every 5 ticks.

const Growth := preload("res://tests/growth_layers.gd")
const BATTLE_SPECIES := ["koromon", "tokomon", "pagumon", "numemon", "monzaemon", "andromon"]


## Invented attributes and families; Andromon has none, as a species only the remake has.
const KIND := {"koromon": ["free", ["dragon"]], "tokomon": ["vaccine", ["beast", "holy"]],
	"pagumon": ["virus", ["dark"]], "numemon": ["virus", ["aquatic"]], "monzaemon": ["vaccine", ["machine"]]}


static func _with_battle(species: Dictionary) -> Dictionary:
	var stage: int = species["stage"]
	if KIND.has(species["id"]):
		species["attribute"] = KIND[species["id"]][0]
		species["families"] = KIND[species["id"]][1]
	if stage < 2:
		return species
	var id: String = species["id"]
	var index: int = species["index"]
	species["battle"] = {"type": index % 3, "crit_level": index % 4,
		"scale": 800 if stage == 2 else (900 if stage == 3 else 1000),
		"moves": [id + "_normal", id + "_special"], "sp_pairs": [[1, 2], [2, 3], [3, 1]]}
	return species


static func species_layer() -> String:
	var list := [Growth._species("digitama", 1, 0, 60, 0, 0), Growth._species("botamon", 14, 1, 1440, 1, 1),
		Growth._species("koromon", 21, 2, 5760, 2, 2, 2), Growth._species("tokomon", 24, 2, 5760, 2, 2, 2),
		Growth._species("pagumon", 26, 2, 5760, 2, 2, 2), Growth._species("numemon", 60, 3, 11520, 5, 4),
		Growth._species("monzaemon", 100, 4, 17280, 8, 6), Growth._species("andromon", 140, 5, 24480, 12, 9)]
	return JSON.stringify({"layer": "base", "format": 1, "extractor": 4,
		"species": list.map(func(s: Dictionary) -> Dictionary: return _with_battle(s))})


## growth_layers.gd's facilities (its Empty Lot and Waiting Room) and the farm's Mini Infirmary.
static func facilities_layer() -> String:
	return JSON.stringify({"layer": "base", "format": 1, "extractor": 4, "facilities": [
		{"id": "empty_lot", "index": 0, "name": "Empty Lot", "capacity": 2, "outcomes": [
			{"weight": 70, "gains": [{"category": "defense", "amount": 5}, {"category": "attack", "amount": -4}]},
			{"weight": 20, "gains": [{"category": "insect_plant", "amount": 6}, {"category": "machine", "amount": -6}]},
			{"weight": 10, "gains": [{"category": "light", "amount": 6}, {"category": "darkness", "amount": -6}]}],
		"effects": [{"kind": "satiety", "amount": -1}, {"kind": "hp", "amount": -120},
			{"kind": "fatigue", "amount": 1}]},
		{"id": "waiting_room", "index": 35, "name": "Waiting Room", "capacity": 8, "outcomes": [], "effects": []},
		{"id": "mini_infirmary", "index": 40, "name": "Mini Infirmary", "capacity": 2, "outcomes": [], "effects": [],
			"timed": [{"every": 5, "kind": "hp", "amount": 30}]}]})


## Level r: attack 10 + 10r, ap 5 + 5r, defense 8 + 8r. Three fields; type 0 likes field 1, type 1 field 2.
static func battle_layer() -> String:
	var levels := []
	for r in 27:
		levels.append({"attack": 10 + 10 * r, "ap": 5 + 5 * r, "defense": 8 + 8 * r})
	var moves := [
		{"id": "move_1", "index": 1, "name": "Taunt", "class": "support", "element": "none", "power": 0,
			"tp_cost": 10, "status": 0, "kind": 0, "target": "self",
			"effect": {"kind": "provoke", "amount": 0, "buff": 0, "all": false, "ticks": 0}},
		{"id": "move_2", "index": 2, "name": "Mend All", "class": "support", "element": "none", "power": 0,
			"tp_cost": 40, "status": 14, "kind": 0, "target": "allies",
			"effect": {"kind": "heal", "amount": 100, "buff": 0, "all": true, "ticks": 0}},
		{"id": "move_3", "index": 3, "name": "Guard Up", "class": "support", "element": "none", "power": 0,
			"tp_cost": 20, "status": 22, "kind": 0, "target": "self",
			"effect": {"kind": "buff", "amount": 0, "buff": 2, "all": false, "ticks": 600}}]
	var index := 40
	for i in BATTLE_SPECIES.size():
		var id: String = BATTLE_SPECIES[i]
		moves.append({"id": id + "_normal", "index": index, "name": "", "class": "physical", "element": "none",
			"power": 100, "tp_cost": 0, "status": 0, "kind": 0})
		moves.append({"id": id + "_special", "index": index + 1, "name": id + " Blast", "class": "special",
			"element": "heat", "power": 150 + 10 * i, "tp_cost": 30, "status": 1, "kind": 1, "slot": 1})
		index += 2
	var support := []
	for sp in 30:
		support.append({"index": sp, "name": "SP %d" % sp, "move": ("move_%d" % sp) if sp >= 1 and sp <= 3 else null})
	var strategy := func(weights: Array) -> Dictionary:
		return {"weights": weights, "tp_budget": [0, 10, 20, 30, 40, 50, 60, 70], "walk": [50, 90, 103]}
	var by_type := [[0, 1, -1], [0, -1, 1], [1, 0, 0]]
	for t in 5:
		by_type.append([0, 0, 0])
	return JSON.stringify({"layer": "base", "format": 1, "extractor": 4, "levels": levels, "crit": [1, 2, 4, 8],
		"fields": {"count": 3, "by_type": by_type},
		"status_chance": {"normal": [0, 10, 20, 30, 40, 50, 60, 70, 80], "alt": [0, 0, 0, 0, 5, 10, 15, 20, 25]},
		"status_ticks": [0, 300, 300, 300, 300, 300, 300, 300, 300, 300, 300, 300, 300, 300, 600],
		"strategies": {"normal": strategy.call([20, 40, 80, 90, 95, 103]),
			"special": strategy.call([40, 70, 85, 90, 95, 103]), "support": strategy.call([5, 10, 40, 50, 90, 103])},
		"nature_rage": [100, null, 50, null, 100, null, 50, null], "moves": moves, "support": support})


## A member: `species` with hp 300 + 10·k and the rest 20 + k.
static func _member(species: String, k := 0, strategy := "normal") -> Dictionary:
	var v := 20 + k
	return {"species": species, "hp": 300 + 10 * k, "tp": v, "attack": v, "defense": v, "wisdom": v, "speed": v,
		"ap": {"heat": v, "cold": v, "thunder": v, "light": v, "darkness": v}, "strategy": strategy, "sp": [1, 0]}


static func _title(index: int, name: String, group: int, season: int, day: int, team_size: int, stage_min: int,
		stage_max: int, fee: int, prize: int, team: Array) -> Dictionary:
	return {"id": "title_%d" % index, "index": index, "name": name, "group": group, "season": season, "day": day,
		"start_minute": 420, "end_minute": 910, "team_size": team_size, "opponents": team.size(), "min_stage": stage_min,
		"max_stage": stage_max, "field": 1, "fee": fee, "prize": prize, "kind": 1, "team": team}


## The two events of remake/core/tests/battle_fixture.hpp (events_layer), invented and smaller: the qualifiers (rounds
## of 2, 2 and 1 teams, prize 5000) and the championship (2, 1, 1, 1 and 1 teams, prize 30000).
static func events() -> Array:
	var trio := func(a: String, b: String, c: String, k: int) -> Array:
		return [_member(a, k), _member(b, k), _member(c, k)]
	var team := func(name: String, members: Array) -> Dictionary:
		return {"name": name, "team": members}
	var qualifiers := [
		{"teams": [team.call("Team A1", trio.call("koromon", "tokomon", "pagumon", 0)),
			team.call("Team A2", trio.call("tokomon", "koromon", "pagumon", 1))]},
		{"teams": [team.call("Team B1", trio.call("pagumon", "koromon", "tokomon", 2)),
			team.call("Team B2", [_member("numemon", 2)])]},
		{"teams": [team.call("Team C1", trio.call("numemon", "pagumon", "koromon", 3))]}]
	var championship := [
		{"teams": [team.call("Team D1", trio.call("koromon", "tokomon", "pagumon", 4)),
			team.call("Team D2", [_member("numemon", 4)])]},
		{"teams": [team.call("Team E1", trio.call("numemon", "tokomon", "koromon", 5))]},
		{"teams": [team.call("Team F1", trio.call("pagumon", "numemon", "tokomon", 6))]},
		{"teams": [team.call("Team G1", trio.call("monzaemon", "koromon", "pagumon", 6))]},
		{"teams": [team.call("Team H1", [_member("andromon", 7)])]}]
	return [
		{"id": "event_qualifiers", "index": 0, "name": "Qualifiers", "rule": "Invented rule", "prize": 5000, "field": 1,
			"kind": 0, "team_size": 3, "rounds": qualifiers},
		{"id": "event_championship", "index": 1, "name": "Championship", "rule": "Invented rule", "prize": 30000,
			"field": 2, "kind": 0, "team_size": 3, "rounds": championship}]


## Two of the letters' battles: a rival's first (101) and the last one (151).
static func challenges() -> Array:
	return [{"id": "challenge_101", "index": 101, "name": "Ann's Three", "rule": "Invented rule", "prize": 300,
			"kind": 2, "team": [_member("koromon"), _member("tokomon", 1)]},
		{"id": "challenge_151", "index": 151, "name": "Last Battle", "rule": "Invented rule", "prize": 40000, "kind": 2,
			"team": [_member("andromon", 7)]}]


## Four titles (the Spring Cup on spring day 1, the Rookie Cup of spring day 5, the Summer Cup of summer day 1, the
## Bloom Cup of spring day 8: the third of group 0, so a farm can reach rank 2 in its first spring); six free models in
## three bands; ranks rise at 2 then 3 titles of group 0, then 1 of group 1. The two events (events()).
static func titles_layer() -> String:
	var titles := [
		_title(0, "Spring Cup", 0, 0, 1, 3, 2, 6, 100, 1000,
			[_member("koromon"), _member("tokomon", 1), _member("pagumon", 2)]),
		_title(1, "Rookie Cup", 0, 0, 5, 1, 3, 3, 200, 2000, [_member("numemon", 3, "special")]),
		_title(2, "Summer Cup", 1, 1, 1, 3, 2, 6, 300, 3000, [_member("monzaemon", 4, "support")]),
		_title(3, "Bloom Cup", 0, 0, 8, 1, 2, 6, 100, 1500,
			[_member("tokomon", 4), _member("koromon", 4), _member("pagumon", 4)])]
	var models := []
	var picks := [[10, "koromon", 100, 1], [11, "tokomon", 120, 1], [12, "pagumon", 200, 2], [13, "numemon", 220, 2],
		[14, "monzaemon", 300, 3], [15, "andromon", 400, 3]]
	for p in picks:
		models.append({"id": "free_%d" % p[0], "index": p[0], "name": "Team %d" % p[0], "prize": p[2],
			"stars": p[3], "member": _member(p[1], p[3])})
	return JSON.stringify({"layer": "base", "format": 1, "extractor": 4, "titles": titles, "events": events(),
		"challenges": challenges(),
		"free_battle": {"kind": 2, "field": 2, "rotation": "draw", "models": models,
			"bands": [{"seasons": [["free_10"], [], [], []], "general": ["free_11"]},
				{"seasons": [["free_12"], ["free_12"], [], []], "general": ["free_13"]},
				{"seasons": [[], [], [], []], "general": ["free_14", "free_15"]}]},
		"ranks": {"steps": [{"group": 0, "titles": 2}, {"group": 0, "titles": 3}, {"group": 1, "titles": 1}]}})


## Writes the six files into `dir` (made if missing) and returns their paths by name.
static func write(dir: String) -> Dictionary:
	DirAccess.make_dir_recursive_absolute(dir)
	var texts := {"species": species_layer(), "evolutions": Growth.evolutions_layer(),
		"facilities": facilities_layer(), "rules": Growth.rules_layer(), "battle": battle_layer(),
		"titles": titles_layer()}
	var paths := {}
	for name in texts:
		var path: String = dir.path_join(name + ".json")
		var f := FileAccess.open(path, FileAccess.WRITE)
		f.store_string(texts[name])
		f.close()
		paths[name] = path
	return paths


static func core_on(paths: Dictionary) -> FarmCore:
	var c := FarmCore.new()
	c.species_json = paths["species"]
	c.set_growth_json(paths["evolutions"], paths["facilities"], paths["rules"])
	c.set_battle_json(paths["battle"], paths["titles"])
	return c


## A FarmCore on these layers whose Digimon is `species` at `stage`: the new game's farm saved in `dir` (an empty
## folder), edited as outside the game (each key of `edits` replaced by its value in the text, the checksum left as
## it was) and loaded again, saving there.
static func core_as(dir: String, species: String, stage: int, edits := {}) -> FarmCore:
	var paths := write(dir.path_join("layers"))
	var maker := core_on(paths)
	maker.start(dir)
	maker.save()
	maker.free()
	var path := dir.path_join("farm.json")
	var text := FileAccess.get_file_as_string(path)
	text = text.replace('"species": "botamon"', '"species": "%s"' % species).replace('"stage": 1', '"stage": %d' % stage)
	for key in edits:
		text = text.replace(key, edits[key])
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()
	var c := core_on(paths)
	c.start(dir)
	return c
