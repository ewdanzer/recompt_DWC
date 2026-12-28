class_name Weather
extends RefCounted
## The seasons and the weather one sees (docs/desenho-remake-clima.md). It is drawn from the calendar alone, so the same day
## always has the same, nothing is saved, and no rule of the farm, the hunt or the battle depends on it.
## A weather is {"season": 0 (spring) to 3 (winter), "kind": "", "rain" or "snow"}.

const DAYS := 8  ## of a season
const CHANCE := [0.25, 0.15, 0.3, 0.45]  ## of rain (snow in the winter) on a day of each season (invented)
const CLEAR := {"season": 0, "kind": ""}

## What a season makes of the green: [the colour it goes to, how far for the ground, how far for the leaves].
const TINTS := [[Color.WHITE, 0.0, 0.0], [Color(0.42, 0.56, 0.16), 0.35, 0.3], [Color(0.78, 0.46, 0.16), 0.4, 0.65],
		[Color(0.56, 0.5, 0.38), 0.8, 0.7]]
const SNOW := Color(0.93, 0.95, 1.0)
const HIGH := 9.0  ## metres above the ground where it begins to fall


## The weather of day `day` (0 to 31) of `year`. A new farm begins on a clear day.
static func of(year: int, day: int) -> Dictionary:
	day = posmod(day, DAYS * 4)
	var season := day / DAYS
	if year == 0 and day == 0:
		return {"season": season, "kind": ""}
	var rng := RandomNumberGenerator.new()
	rng.seed = hash("weather|%d|%d" % [year, day])
	var wet: bool = rng.randf() < CHANCE[season]
	return {"season": season, "kind": "" if not wet else "snow" if season == 3 else "rain"}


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


## `weather` as it is on a gate's `terrain`: the season only where things grow, and what falls there.
static func at(terrain: String, weather: Dictionary) -> Dictionary:
	return {"season": weather["season"] if FieldBuilder.theme_of(terrain) in FieldBuilder.GROWS else 0,
		"kind": on(terrain, weather["kind"])}


## The colour of the grass (or of the leaves) in a season.
static func green(color: Color, season: int, leaves := false) -> Color:
	var tint: Array = TINTS[season]
	return color.lerp(tint[0], tint[2 if leaves else 1])


static func under_snow(color: Color) -> Color:
	return color.lerp(SNOW, 0.8)


## The grass in a weather; `grass` itself in the spring without snow.
static func ground(grass: Texture2D, weather: Dictionary) -> Texture2D:
	var season: int = weather["season"]
	var snow: bool = weather["kind"] == "snow"
	if season == 0 and not snow:
		return grass
	return _painted(grass, func(color: Color) -> Color:
		var out := green(color, season)
		return under_snow(out) if snow else out)


## The dirt under the snow, to be tinted.
static func snowed(dirt: Texture2D) -> Texture2D:
	return _painted(dirt, under_snow)


static func _painted(texture: Texture2D, paint: Callable) -> Texture2D:
	var image := texture.get_image()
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
