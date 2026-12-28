extends SceneTree
## The relief and the glow of a pack's art, drawn (remake/packs/README.md, "Relevo e brilho"): a flat relief draws the
## sprite as without one, one that leans to a side is lit from that side, also when the sprite is turned, and the glow
## shows in the dark. Art made here, by code. Run by launch.gd; exit code 0 when all is right.

const SIZE := Vector2i(256, 256)
const MIDDLE := Rect2i(108, 90, 40, 60)
const FLAT := Color(0.5, 0.5, 1.0)
const UP := Color(0.5, 0.9, 0.8)
const DOWN := Color(0.5, 0.1, 0.8)
const RIGHT := Color(0.9, 0.5, 0.8)  ## leaning to the right of the picture

var _failed := false
var _view: SubViewport
var _light: DirectionalLight3D
var _sprite: DigimonSprite


func _initialize() -> void:
	_view = SubViewport.new()
	_view.size = SIZE
	_view.own_world_3d = true
	_view.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	root.add_child(_view)
	var world := WorldEnvironment.new()
	world.environment = Environment.new()
	world.environment.background_mode = Environment.BG_COLOR
	world.environment.background_color = Color.BLACK
	world.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	world.environment.ambient_light_color = Color.WHITE
	world.environment.ambient_light_energy = 0.1
	_view.add_child(world)
	var camera := Camera3D.new()
	_view.add_child(camera)
	camera.position = Vector3(0.4, 1.4, 2.0)
	camera.look_at(Vector3(0, 0.45, 0))
	_light = DirectionalLight3D.new()
	_view.add_child(_light)
	_light.look_at_from_position(Vector3(3, 1, 1.5), Vector3.ZERO)  # from the right, a little in front
	_light.shadow_enabled = true
	var floor_ := MeshInstance3D.new()  # for the shadow
	floor_.mesh = PlaneMesh.new()
	(floor_.mesh as PlaneMesh).size = Vector2(6, 6)
	_view.add_child(floor_)
	_sprite = DigimonSprite.new()
	_view.add_child(_sprite)
	_run.call_deferred()


## Two cells of 16 x 24 texels at 2 pixels each, four colours in the first; `relief` and `glow` fill their maps.
func _art(relief: Variant, glow: Variant) -> Dictionary:
	var image := Image.create_empty(64, 48, false, Image.FORMAT_RGBA8)
	image.fill_rect(Rect2i(34, 10, 20, 38), Color(0.9, 0.7, 0.2))
	image.fill_rect(Rect2i(4, 4, 12, 20), Color(0.8, 0.3, 0.3))
	image.fill_rect(Rect2i(16, 4, 12, 20), Color(0.3, 0.8, 0.3))
	image.fill_rect(Rect2i(4, 24, 12, 24), Color(0.4, 0.4, 0.9))
	image.fill_rect(Rect2i(16, 24, 12, 24), Color(0.7, 0.7, 0.7))
	var cell := {"y": 0, "w": 16, "h": 24, "origin_x": 8, "origin_y": 23}
	var textures := ArtPacks.Textures.new()
	textures.sheet = ImageTexture.create_from_image(image)
	var art := {"source": "pack", "textures": textures, "anim": {"scale": 2, "cells": [cell.merged({"x": 0}), cell.merged({"x": 16, "origin_x": 5})],
		"animations": [{"frames": [{"cell": 0, "duration": 8}, {"cell": 1, "duration": 8}]}]}}
	for map: Array in [["relief", relief], ["glow", glow]]:
		if map[1] != null:
			var filled := Image.create_empty(64, 48, false, Image.FORMAT_RGBA8)
			filled.fill(map[1])
			textures.set(map[0], ImageTexture.create_from_image(filled))
	return art


func _drawn(relief: Variant, glow: Variant, turned := false, tint := Color.WHITE, cell := 0) -> Image:
	_sprite.show_art(_art(relief, glow))
	_sprite.frame = cell
	_sprite.flip_h = turned
	_sprite.modulate = tint
	for i in 4:
		await process_frame
	return _view.get_texture().get_image()


## The mean light of the middle of the picture, where the sprite is, 0 to 1.
func _mean(image: Image) -> float:
	var sum := 0.0
	for y in range(MIDDLE.position.y, MIDDLE.end.y):
		for x in range(MIDDLE.position.x, MIDDLE.end.x):
			sum += image.get_pixel(x, y).get_luminance()
	return sum / MIDDLE.get_area()


## The greatest difference between two pictures in a channel of a pixel.
func _apart(a: Image, b: Image) -> float:
	var most := 0.0
	for y in SIZE.y:
		for x in SIZE.x:
			var p := a.get_pixel(x, y)
			var q := b.get_pixel(x, y)
			most = maxf(most, maxf(absf(p.r - q.r), maxf(absf(p.g - q.g), absf(p.b - q.b))))
	return most


func _check(ok: bool, what: String) -> void:
	print("PASS " if ok else "FAIL ", what)
	_failed = _failed or not ok


## Turned, each cell is the mirror of itself about the foot, however far to one side it is drawn.
func _check_turned() -> void:
	var image := Image.create_empty(96, 48, false, Image.FORMAT_RGBA8)
	image.fill(Color.WHITE)
	var cell := {"y": 0, "h": 24, "origin_y": 23}
	_sprite.show_art({"source": "pack", "image": image, "anim": {"scale": 2, "cells": [
		cell.merged({"x": 0, "w": 16, "origin_x": 12}), cell.merged({"x": 16, "w": 32, "origin_x": 30})],
		"animations": [{"frames": [{"cell": 0, "duration": 8}, {"cell": 1, "duration": 8}]}]}})
	_sprite.modulate = Color.WHITE
	var camera := _view.get_camera_3d()
	camera.position = Vector3(0, 0.4, 2.0)
	camera.rotation = Vector3.ZERO
	(_view.get_child(3) as Node3D).visible = false  # the floor
	for frame in 2:
		var spans := []
		for dx: float in [-1.0, 1.0]:
			_sprite.look(dx)
			_sprite.frame = frame
			for i in 4:
				await process_frame
			var seen := _view.get_texture().get_image()
			var span := Vector2i(SIZE.x, 0)
			for x in SIZE.x:
				if seen.get_pixel(x, SIZE.y / 2).get_luminance() > 0.02:
					span = Vector2i(mini(span.x, x), maxi(span.y, x + 1))
			spans.append(span)
		var a: Vector2i = spans[0]
		var b: Vector2i = spans[1]
		_check(a.y > a.x and absi(a.x + b.y - SIZE.x) <= 2 and absi(a.y + b.x - SIZE.x) <= 2 and a != b,
			"cell %d turned is its own mirror: %s, %s" % [frame, a, b])


func _run() -> void:
	var out := OS.get_cmdline_user_args().find("--out")
	for turned: bool in [false, true]:
		for tint: Color in [Color.WHITE, Color(0.55, 0.55, 0.6)]:
			var plain := await _drawn(null, null, turned, tint)
			var flat := await _drawn(FLAT, null, turned, tint)
			var apart := _apart(plain, flat)
			_check(_mean(plain) > 0.01 and apart < 0.03, "a flat relief changes nothing (turned %s, tint %s: %.3f, mean %.3f)" % [turned, tint, apart, _mean(plain)])
	var apart := _apart(await _drawn(null, null, true, Color.WHITE, 1), await _drawn(FLAT, null, true, Color.WHITE, 1))
	_check(apart < 0.03, "nor in the other cell, with its own margins (%.3f)" % apart)
	_check(_apart(await _drawn(null, null), await _drawn(null, null, false, Color.WHITE, 1)) > 0.2, "which is another picture")
	var flat := _mean(await _drawn(FLAT, null))
	var right := await _drawn(RIGHT, null)
	var left := _mean(await _drawn(RIGHT, null, true))
	_check(_mean(right) > flat * 1.1 and left < flat * 0.9, "the light from the right on a relief to the right %.3f, flat %.3f, turned %.3f" % [_mean(right), flat, left])
	_light.look_at_from_position(Vector3(0.3, 3, 1.5), Vector3.ZERO)
	var up := _mean(await _drawn(UP, null))
	var down := _mean(await _drawn(DOWN, null))
	_check(up > down * 1.1, "the light from above on a relief upwards %.3f, downwards %.3f" % [up, down])
	_light.visible = false
	var dark := _mean(await _drawn(null, null))
	var glowing := await _drawn(null, Color(1.0, 0.8, 0.2))
	_check(_mean(glowing) > dark * 2.0, "the glow in the dark %.3f, without it %.3f" % [_mean(glowing), dark])
	_check(_apart(await _drawn(null, Color.BLACK), await _drawn(null, null)) < 0.03, "a black glow changes nothing")
	_check(_apart(await _drawn(null, Color(1, 1, 1, 0)), await _drawn(null, null)) < 0.03, "nor one that is transparent")
	await _check_turned()
	if out >= 0:
		right.save_png(OS.get_cmdline_user_args()[out + 1])
	quit(1 if _failed else 0)
