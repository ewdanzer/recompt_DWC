class_name Weather
extends RefCounted
## The seasons and the weather one sees (docs/desenho-remake-clima.md). It is drawn from the calendar alone, so the same day
## always has the same, nothing is saved, and no rule of the farm, the hunt or the battle depends on it.
## A weather is {"season": 0 (spring) to 3 (winter), "kind": "", "rain" or "snow", "lies": the snow on the ground, 0 to DEEP}.

const DAYS := 8  ## of a season
const CHANCE := [0.25, 0.15, 0.3, 0.45]  ## of rain (snow in the winter) on a day of each season (invented)
const CLEAR := {"season": 0, "kind": "", "lies": 0}
const DEEP := 3  ## steps of snow: a day of it brings GATHERS, one without takes 1 away (invented)
const GATHERS := 2
const PATCHES := [0.0, 0.35, 0.75]  ## how much of the grass thin snow covers
const TILES := 16  ## of the grass, across the picture of the patches

## What a season makes of the green: [the colour it goes to, how far for the ground, how far for the leaves].
const TINTS := [[Color.WHITE, 0.0, 0.0], [Color(0.42, 0.56, 0.16), 0.35, 0.3], [Color(0.78, 0.46, 0.16), 0.4, 0.65],
		[Color(0.56, 0.5, 0.38), 0.8, 0.7]]
const SNOW := Color(0.93, 0.95, 1.0)
const HIGH := 9.0  ## metres above the ground where it begins to fall


## The weather of day `day` (0 to 31) of `year`. A new farm begins on a clear day.
static func of(year: int, day: int) -> Dictionary:
	day = posmod(day, DAYS * 4)
	return {"season": day / DAYS, "kind": _kind(year, day), "lies": _lies(year, day)}


static func _kind(year: int, day: int) -> String:
	if year == 0 and day == 0:
		return ""
	var rng := RandomNumberGenerator.new()
	rng.seed = hash("weather|%d|%d" % [year, day])
	var season := day / DAYS
	var wet: bool = rng.randf() < CHANCE[season]
	return "" if not wet else "snow" if season == 3 else "rain"


## What is left on day `day` of the winter's snow, or of the last winter's in the spring.
static func _lies(year: int, day: int) -> int:
	var winter := DAYS * 3
	if day >= DEEP and day < winter:
		return 0  # melted by then
	if day < DEEP:
		year -= 1
		day += DAYS * 4
	var out := 0
	if year >= 0:
		for d in range(winter, day + 1):
			var snows := d < DAYS * 4 and _kind(year, d) == "snow"
			out = mini(DEEP, out + GATHERS) if snows else maxi(0, out - 1)
	return out


## The snow on the ground in `weather`; one that does not say has it deep when it snows.
static func lying(weather: Dictionary) -> int:
	return int(weather.get("lies", DEEP if weather["kind"] == "snow" else 0))


## The weather of a FarmCore snapshot.
static func now(snapshot: Dictionary) -> Dictionary:
	return of(int(snapshot.get("year", 0)), FarmDirector.day_index(snapshot))


## What falls on a gate's `terrain` when `kind` falls on the farm: nothing under a roof or in the heat, only snow on the ice.
static func on(terrain: String, kind: String) -> String:
	if terrain == "Sewer":
		return ""
	match FieldBuilder.theme_of(terrain):
		"mine", "heat":
			return ""
		"snow":
			return "" if kind.is_empty() else "snow"
	return kind


## `weather` as it is on a gate's `terrain`: the season only where things grow, what falls there and the snow that lies.
static func at(terrain: String, weather: Dictionary) -> Dictionary:
	var kind := on(terrain, weather["kind"])
	var lies := 0 if on(terrain, "snow").is_empty() else lying(weather)
	return {"season": weather["season"] if FieldBuilder.theme_of(terrain) in FieldBuilder.GROWS else 0,
		"kind": kind, "lies": maxi(lies, GATHERS) if kind == "snow" else lies}


## The colour of the grass (or of the leaves) in a season.
static func green(color: Color, season: int, leaves := false) -> Color:
	var tint: Array = TINTS[season]
	return color.lerp(tint[0], tint[2 if leaves else 1])


## `color` under `lies` steps of snow.
static func under_snow(color: Color, lies := DEEP, most := 0.8) -> Color:
	return color.lerp(SNOW, most * lies / DEEP)


## The grass in a weather; `grass` itself in the spring without snow.
static func ground(grass: Texture2D, weather: Dictionary) -> Texture2D:
	var season: int = weather["season"]
	var lies := lying(weather)
	if season == 0 and lies == 0:
		return grass
	return _painted(grass, func(color: Color) -> Color:
		return under_snow(green(color, season), lies))


## Gives `material` (one of the grass, its own copy) the ground of a weather: thin snow lies in patches.
static func dress(material: StandardMaterial3D, weather: Dictionary) -> void:
	var lies := lying(weather)
	var grass := material.albedo_texture
	if lies == 0 or lies == DEEP:
		material.albedo_texture = ground(grass, weather)
		return
	var bare := ground(grass, {"season": weather["season"], "kind": "", "lies": 0}).get_image().duplicate() as Image
	var white := ground(grass, {"season": weather["season"], "kind": "", "lies": DEEP}).get_image()
	for image: Image in [bare, white]:
		image.clear_mipmaps()
		image.convert(Image.FORMAT_RGBA8)
	var side := bare.get_width()
	var noise := FastNoiseLite.new()
	noise.seed = 5
	noise.frequency = 0.045
	var heights := noise.get_seamless_image(side * 4, side * 4)
	var levels := []
	for y in heights.get_height():
		for x in heights.get_width():
			levels.append(heights.get_pixel(x, y).r)
	levels.sort()
	var line: float = levels[int((1.0 - PATCHES[lies]) * levels.size())]
	var mask := Image.create(side * 4, side * 4, false, Image.FORMAT_RGBA8)
	for y in mask.get_height():
		for x in mask.get_width():
			mask.set_pixel(x, y, Color(1, 1, 1, 1.0 if heights.get_pixel(x, y).r >= line else 0.0))
	mask.resize(side * TILES, side * TILES, Image.INTERPOLATE_NEAREST)
	var out := Image.create(side * TILES, side * TILES, false, Image.FORMAT_RGBA8)
	var tile := Rect2i(0, 0, side, side)
	for y in TILES:
		for x in TILES:
			var at := Vector2i(x, y) * side
			out.blit_rect(bare, tile, at)
			out.blit_rect_mask(white, mask.get_region(Rect2i(at, tile.size)), tile, at)
	out.generate_mipmaps()
	material.albedo_texture = ImageTexture.create_from_image(out)
	material.uv1_scale /= Vector3(TILES, TILES, 1)


## The dirt under the snow, to be tinted.
static func snowed(dirt: Texture2D, lies: int) -> Texture2D:
	return _painted(dirt, under_snow.bind(lies))


## The average colour of a texture.
static func mean(texture: Texture2D) -> Color:
	var image := texture.get_image()
	var sum := Color(0, 0, 0)
	for y in range(0, image.get_height(), maxi(1, image.get_height() / 32)):
		for x in range(0, image.get_width(), maxi(1, image.get_width() / 32)):
			sum += image.get_pixel(x, y)
	return sum / sum.a if sum.a > 0.0 else sum


## `tile` with `color` for its average.
static func tinted(tile: Texture2D, color: Color) -> Texture2D:
	var m := mean(tile)
	var by := Color(color.r / m.r, color.g / m.g, color.b / m.b)
	return _painted(tile, func(c: Color) -> Color: return (c * by).clamp())


static func _painted(texture: Texture2D, paint: Callable) -> Texture2D:
	var image: Image = texture.get_image().duplicate()  # without a screen it is the texture's own
	image.clear_mipmaps()
	image.convert(Image.FORMAT_RGBA8)
	for y in image.get_height():
		for x in image.get_width():
			image.set_pixel(x, y, paint.call(image.get_pixel(x, y)))
	image.generate_mipmaps()
	return ImageTexture.create_from_image(image)


## Makes `kind` fall in `parent`, instead of what fell before.
static func fall(parent: Node3D, kind: String) -> void:
	var old := parent.get_node_or_null("Falling")
	if old:
		parent.remove_child(old)
		old.queue_free()
	var now := falling(kind)
	if now:
		parent.add_child(now)


## The rain or the snow, named "Falling", over `area` metres round its node; null for "". It is opaque: what is blended is
## lost under the farm's post effect.
static func falling(kind: String, area := Vector2(28, 22)) -> CPUParticles3D:
	if kind.is_empty():
		return null
	var snow := kind == "snow"
	var speed := 1.3 if snow else 15.0
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED if not snow else BaseMaterial3D.SHADING_MODE_PER_PIXEL
	material.albedo_color = SNOW if snow else Color(0.62, 0.7, 0.82)
	material.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED if snow else BaseMaterial3D.BILLBOARD_FIXED_Y
	var quad := QuadMesh.new()
	quad.size = Vector2(0.07, 0.07) if snow else Vector2(0.018, 0.45)
	quad.material = material
	var out := CPUParticles3D.new()
	out.name = "Falling"
	out.set_meta("kind", kind)
	out.mesh = quad
	out.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	out.position.y = HIGH
	out.local_coords = false
	out.amount = 420 if snow else 320
	out.lifetime = HIGH / speed
	out.preprocess = out.lifetime
	out.use_fixed_seed = true
	out.seed = 1
	out.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
	out.emission_box_extents = Vector3(area.x / 2.0, 0.5, area.y / 2.0)
	out.direction = Vector3(0.25, -1, 0) if snow else Vector3.DOWN
	out.spread = 15.0 if snow else 0.0
	out.gravity = Vector3.ZERO
	out.initial_velocity_min = speed * 0.9
	out.initial_velocity_max = speed * 1.1
	if not snow:
		out.add_child(RainSound.new())
	return out
