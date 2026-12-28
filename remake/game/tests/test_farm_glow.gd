extends RefCounted
## The light over who evolves or hatches (docs/desenho-remake-fazenda.md, "A luz de quem muda de forma").

const Fusion := preload("res://tests/test_fusion_panel.gd")
const Pen := preload("res://tests/test_farm_pen.gd")


func _check(ok: bool, what: Variant) -> bool:
	if not ok:
		push_error("farm glow: %s" % [what])
	return ok


func _still(farm: Node) -> FarmDirector:
	(farm.get_node("FarmCore") as FarmCore).paused = true
	var director: FarmDirector = farm.get_node("FarmDirector")
	director.wander = false
	while director.extracting():
		await (Engine.get_main_loop() as SceneTree).process_frame
	return director


## The farm's snapshot with the species of farm.digimon[index] changed.
func _with(farm: Node, index: int, species: String) -> Dictionary:
	var s: Dictionary = farm.get_node("FarmCore").snapshot()
	s["digimon"][index].merge({"species": species, "sprite_base": ""}, true)  # no art to extract
	return s


func test_light_over_who_evolved() -> bool:
	var farm: Node = await Pen.new()._farm("glow", ["koromon", "tokomon", "pagumon"])
	var director : FarmDirector = await _still(farm)
	var core: FarmCore = farm.get_node("FarmCore")
	var glow: FarmGlow = farm.get_node("Glow")
	var ok := _check(glow.shown().is_empty(), glow.shown())
	var sprite := director.pen_sprites()[1]
	sprite.position = Vector3(1.5, 0, 0.5)
	core.evolved.emit(1, "tokomon", "patamon")
	ok = _check(glow.shown().is_empty(), "before the new form") and ok
	director.apply_snapshot(_with(farm, 1, "patamon"))
	ok = _check(glow.shown() == {1: 0.0}, glow.shown()) and ok
	ok = _check(sprite.position == Vector3(1.5, 0, 0.5), "it went to %s" % sprite.position) and ok
	ok = _check(glow.get_child_count() == 1 and (glow.get_child(0) as Node3D).position == sprite.position, "the light's place") and ok
	for part: MeshInstance3D in glow.get_child(0).get_children():  # what is blended is lost under the post effect (post_fx.tscn)
		ok = _check((part.material_override as StandardMaterial3D).transparency == BaseMaterial3D.TRANSPARENCY_ALPHA_HASH, part) and ok
	sprite.position.x = 2.0  # it walks: the light goes with it
	glow.advance(FarmGlow.SECONDS / 2.0)
	ok = _check(is_equal_approx(glow.shown().get(1, 0.0), 0.5) and (glow.get_child(0) as Node3D).position == sprite.position, glow.shown()) and ok
	glow.advance(FarmGlow.SECONDS)
	ok = _check(glow.shown().is_empty(), "it ends") and ok
	core.hatched.emit(2, "pagumon")
	director.apply_snapshot(_with(farm, 2, "koromon"))
	ok = _check(glow.shown() == {2: 0.0}, "hatched") and ok
	farm.free()
	return ok


## Under a menu nobody would see it (a fusion is made in one): it waits for the farm to be back.
func test_it_waits_for_the_menus() -> bool:
	var farm: Node = await Pen.new()._farm("glow_wait", ["koromon", "tokomon"])
	var director : FarmDirector = await _still(farm)
	var glow: FarmGlow = farm.get_node("Glow")
	farm.open_status(0)
	farm._process(0.0)
	(farm.get_node("FarmCore") as FarmCore).evolved.emit(0, "koromon", "agumon")
	director.apply_snapshot(_with(farm, 0, "agumon"))
	glow.advance(1.0)
	var ok := _check(glow.shown().is_empty(), glow.shown())
	farm.get_node("Hud/StatusMenu").close()
	(farm.get_node("FarmCore") as FarmCore).paused = true
	farm._process(0.0)
	glow.advance(0.0)
	ok = _check(glow.shown() == {0: 0.0}, glow.shown()) and ok
	farm.free()
	return ok


## A menu opened meanwhile holds the light, which goes on with its Digimon.
func test_a_lit_one_follows_under_a_menu() -> bool:
	var farm: Node = await Pen.new()._farm("glow_menu", ["koromon", "tokomon"])
	var director : FarmDirector = await _still(farm)
	var glow: FarmGlow = farm.get_node("Glow")
	(farm.get_node("FarmCore") as FarmCore).evolved.emit(1, "tokomon", "patamon")
	director.apply_snapshot(_with(farm, 1, "patamon"))
	glow.advance(FarmGlow.SECONDS / 4.0)
	glow.waiting = true
	director.pen_sprites()[1].position = Vector3(2, 0, 1)
	glow.advance(FarmGlow.SECONDS)
	var ok := _check(is_equal_approx(glow.shown().get(1, 0.0), 0.25) and (glow.get_child(0) as Node3D).position == Vector3(2, 0, 1), glow.shown())
	farm.free()
	return ok


## [the core, a director that draws its farm, with a light].
func _fusing(name: String, species: Array) -> Array:
	var core: FarmCore = Fusion.new()._core("glow_" + name, species)
	var director := FarmDirector.new()
	director.digimon = DigimonSprite.new()
	director.add_child(director.digimon)
	director.glow = FarmGlow.new()
	director.add_child(director.glow)
	director.wander = false
	(Engine.get_main_loop() as SceneTree).root.add_child(director)
	director.connect_core(core, "user://test_save_fusion_glow_" + name)
	var sprites := director.pen_sprites()
	for i in sprites.size():
		sprites[i].position = Vector3(i, 0, 0)
	return [core, director]


## Whoever leaves the farm takes its own place with it: the others, and the new form, stay where they were.
func test_a_fusion_stays_where_the_one_who_stays_was() -> bool:
	var ok := true
	for one: Array in [[2, 1, [0, 2]], [1, 0, [1, 2]], [0, 1, [0, 2]]]:  # keep, join, where those left were
		var species := ["pagumon", "pagumon", "pagumon"]
		species[one[0]] = "koromon"
		species[one[1]] = "tokomon"
		var made := _fusing("stays_%d%d" % [one[0], one[1]], species)
		var director: FarmDirector = made[1]
		var r: Dictionary = made[0].fuse(one[0], one[1])
		var at := director.pen_sprites().map(func(s: DigimonSprite) -> int: return roundi(s.position.x))
		ok = _check(r["refusal"] == "" and at == one[2], [one, r, at]) and ok
		ok = _check(director.glow.shown() == {int(r["digimon"]): 0.0}, director.glow.shown()) and ok
		director.free()
		made[0].free()
	return ok


## Two fusions in one visit to the menus, and both are lit after it, each in its place.
func test_two_fusions_under_a_menu() -> bool:
	var made := _fusing("two", ["tokomon", "koromon", "tokomon", "koromon"])
	var glow: FarmGlow = made[1].glow
	glow.waiting = true
	var ok := _check(made[0].fuse(3, 2)["digimon"] == 2 and made[0].fuse(1, 0)["digimon"] == 0, "fused")
	glow.waiting = false
	glow.advance(0.0)
	ok = _check(glow.shown() == {0: 0.0, 1: 0.0}, glow.shown()) and ok
	made[0].evolved.emit(9, "a", "b")  # nobody there
	glow.advance(0.1)
	ok = _check(glow.shown().size() == 2, glow.shown()) and ok
	made[1].free()
	made[0].free()
	return ok


## One that changed form before it was ever drawn (the hours away, at the start) gets a place as any other.
func test_a_new_one_gets_a_place() -> bool:
	var director := FarmDirector.new()
	director.digimon = DigimonSprite.new()
	director.add_child(director.digimon)
	director._on_evolved(1, "koromon", "agumon")
	director._on_evolved(2, "koromon", "agumon")
	var d := {"species": "agumon", "sprite_base": ""}
	director.apply_snapshot({"digimon": [d, d, d]})
	var sprites := director.pen_sprites()
	var ok := _check(sprites[1].position != Vector3.ZERO and sprites[1].position != sprites[2].position, sprites[1].position)
	director.free()
	return ok


## A form never seen here waits for its art, a silhouette until then: the light stays full, then runs.
func test_it_waits_for_the_art() -> bool:
	var farm: Node = await Pen.new()._farm("glow_art", ["koromon"])
	var director: FarmDirector = await _still(farm)
	var glow: FarmGlow = farm.get_node("Glow")
	director._extractor = Thread.new()
	director._extractor.start(func() -> Array:
		OS.delay_msec(30)
		return ["none", false, ""])
	(farm.get_node("FarmCore") as FarmCore).evolved.emit(0, "koromon", "agumon")
	director.apply_snapshot(_with(farm, 0, "agumon"))
	glow.advance(FarmGlow.SECONDS * 2.0)
	var ok := _check(glow.shown() == {0: 0.0}, glow.shown())
	while director.extracting():
		OS.delay_msec(5)
		director._check_extractor()
	glow.advance(FarmGlow.SECONDS / 2.0)
	ok = _check(is_equal_approx(glow.shown().get(0, 0.0), 0.5) and glow.get_child_count() == 1, glow.shown()) and ok
	farm.free()
	return ok
