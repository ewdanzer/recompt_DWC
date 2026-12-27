extends RefCounted
## For the Godot tests of the cages: hunt_layers.gd's layers with more facilities and the shop's cages (group 3), all
## invented. The new game's farm fills rank 0's plot (8 cells, 4 of them the Waiting Room's): Empty Lot 1, Playground 2,
## Mini Infirmary 1.

const Hunt := preload("res://tests/hunt_layers.gd")

## id, kind, name, capacity, families that like it, price, upgrade, unlock
const CAGES := [
	["playground", 1, "Playground", 4, ["dragon"], 0, 1000, {"kind": "always", "value": 0}],
	["volcano", 6, "Volcano", 6, ["dragon", "machine"], 900, 900, {"kind": "always", "value": 0}],
	["beach", 8, "Beach", 2, [], 700, 700, {"kind": "always", "value": 0}],
	["zoo", 24, "Zoo", 4, [], 500, 500, {"kind": "rank", "value": 2}],
	["gym", 5, "Gym", 4, [], 800, 800, {"kind": "title", "value": 3, "title": "title_3"}],
]


static func _facility(c: Array) -> Dictionary:
	return {"id": c[0], "index": c[1], "name": c[2], "capacity": c[3], "likes": c[4],
		"outcomes": [{"weight": 100, "gains": [{"category": "attack", "amount": 4}, {"category": "heat", "amount": -2}]}],
		"effects": [{"kind": "fatigue", "amount": 1}]}


static func _record(index: int, kind: int, name: String, price: int, upgrade: int, unlock: Dictionary) -> Dictionary:
	return {"index": index, "group": 3, "sub": 0, "number": kind, "name": name, "price": price, "upgrade": upgrade,
		"start": 0, "max": 1, "unlock": unlock}


## Adds `more` to list `key` of a layer, as text: Godot's JSON would write its integers back as floats.
static func _edit(path: String, key: String, more: Array) -> void:
	var text := FileAccess.get_file_as_string(path)
	var open := '"%s":[' % key
	assert(text.contains(open))
	text = text.replace(open, open + JSON.stringify(more).trim_prefix("[").trim_suffix("]") + ",")
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()


## Adds the cages to the layers in `dir` (hunt_layers.gd's core_with made them).
static func add_to(dir: String) -> void:
	var records := [_record(82, 0, "Empty Lot", 0, 101, {"kind": "always", "value": 0})]
	for c: Array in CAGES:
		records.append(_record(82 + records.size(), c[1], c[2], c[5], c[6], c[7]))
	_edit(dir.path_join("layers/facilities.json"), "facilities", CAGES.map(_facility))
	_edit(dir.path_join("layers/shop.json"), "records", records)


## `count` Koromon on the farm (edited as Hunt.core_with), with the cages.
static func core_with(dir: String, count: int, edits := {}) -> FarmCore:
	Hunt.core_with(dir, count, edits).free()
	add_to(dir)
	return core_on(dir)


## The farm saved in `dir` again.
static func core_on(dir: String) -> FarmCore:
	var c := Hunt.core_on(dir)
	c.start(dir)
	return c


## Row `id` of FarmCore.cages().
static func row(core: FarmCore, id: String) -> Dictionary:
	for r: Dictionary in core.cages()["list"]:
		if r["id"] == id:
			return r
	return {}
