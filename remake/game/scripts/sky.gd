class_name FarmSky
extends Node
## The farm's sun, moon and ambient light from the game's clock (FarmDirector.time_changed).
## Key points (the plan's, Task 12), linear in between; before 07:00 it is 22:00's night. Lamps burn 19:00 to 07:00.
## Azimuth: degrees clockwise from north (-Z), so 90 is east (+X) and 180 south (+Z, behind the camera).

const KEY_MINUTES := [420, 720, 1080, 1200, 1320]
const NIGHT := {"sun_elevation": 35.0, "sun_azimuth": 200.0, "sun_color": Color(0.6, 0.7, 1.0), "sun_energy": 0.25,
		"ambient_color": Color(0.3, 0.36, 0.6), "ambient_energy": 0.25,
		"sky_top": Color(0.04, 0.06, 0.15), "sky_horizon": Color(0.12, 0.15, 0.3)}
const KEYS := [
	{"sun_elevation": 10.0, "sun_azimuth": 100.0, "sun_color": Color(1.0, 0.8, 0.6), "sun_energy": 0.6,  # 07:00
		"ambient_color": Color(0.78, 0.72, 0.66), "ambient_energy": 0.5,
		"sky_top": Color(0.45, 0.6, 0.85), "sky_horizon": Color(0.95, 0.8, 0.65)},
	{"sun_elevation": 60.0, "sun_azimuth": 150.0, "sun_color": Color(1.0, 1.0, 1.0), "sun_energy": 1.0,  # 12:00
		"ambient_color": Color(0.8, 0.86, 0.95), "ambient_energy": 0.5,
		"sky_top": Color(0.32, 0.55, 0.9), "sky_horizon": Color(0.75, 0.85, 0.95)},
	{"sun_elevation": 8.0, "sun_azimuth": 260.0, "sun_color": Color(1.0, 0.55, 0.3), "sun_energy": 0.5,  # 18:00
		"ambient_color": Color(0.8, 0.62, 0.55), "ambient_energy": 0.45,
		"sky_top": Color(0.35, 0.4, 0.7), "sky_horizon": Color(1.0, 0.6, 0.4)},
	NIGHT,  # 20:00, the moon
	NIGHT,  # 22:00
]
const LAMPS_ON := 1140
const LAMPS_OFF := 420

@export var sun: DirectionalLight3D
@export var world: WorldEnvironment
@export var lamps: Node3D
@export var leaves: CPUParticles3D  ## by day
@export var fireflies: CPUParticles3D  ## while the lamps burn; neither in the winter, nor under rain or snow

var weather := Weather.CLEAR:  ## Weather.now: the clouds, and whether leaves and fireflies are about
	set(value):
		weather = value
		if _applied:
			_applied = false  # none of the last weather's leaves stays in the air
			apply(_minute)

var _applied := false
var _minute := 0


static func sky_at(minute_of_day: int) -> Dictionary:
	var m := posmod(minute_of_day, 1440)
	var out: Dictionary
	if m < KEY_MINUTES[0] or m >= KEY_MINUTES[-1]:
		out = NIGHT.duplicate()
	else:
		var i := 0
		while m >= KEY_MINUTES[i + 1]:
			i += 1
		var t := float(m - KEY_MINUTES[i]) / float(KEY_MINUTES[i + 1] - KEY_MINUTES[i])
		var a: Dictionary = KEYS[i]
		var b: Dictionary = KEYS[i + 1]
		out = {}
		for key in a:
			out[key] = a[key].lerp(b[key], t) if a[key] is Color else lerpf(a[key], b[key], t)
	out["lamps_on"] = m >= LAMPS_ON or m < LAMPS_OFF
	return out


## `s` (sky_at) under the clouds of `kind`: a weaker sun and a greyer sky; `s` itself for "".
static func overcast(s: Dictionary, kind: String) -> Dictionary:
	if kind.is_empty():
		return s
	var out := s.duplicate()
	out["sun_energy"] *= 0.6 if kind == "snow" else 0.45
	for key: String in ["sun_color", "ambient_color", "sky_top", "sky_horizon"]:
		var color: Color = s[key]
		var grey := color.get_luminance()
		out[key] = color.lerp(Color(grey, grey, grey * 1.08), 0.7)
	return out


## The unit vector from the ground towards the sun (or the moon).
static func sun_direction(elevation: float, azimuth: float) -> Vector3:
	var e := deg_to_rad(elevation)
	var a := deg_to_rad(azimuth)
	return Vector3(sin(a) * cos(e), sin(e), -cos(a) * cos(e))


func apply(minute_of_day: int) -> void:
	_minute = minute_of_day
	var s := overcast(sky_at(minute_of_day), weather["kind"])
	if sun:
		sun.basis = Basis.looking_at(-sun_direction(s["sun_elevation"], s["sun_azimuth"]), Vector3.UP)
		sun.light_color = s["sun_color"]
		sun.light_energy = s["sun_energy"]
	if world and world.environment:
		var env := world.environment
		env.ambient_light_color = s["ambient_color"]
		env.ambient_light_energy = s["ambient_energy"]
		if env.sky and env.sky.sky_material is ProceduralSkyMaterial:
			var material := env.sky.sky_material as ProceduralSkyMaterial
			material.sky_top_color = s["sky_top"]
			material.sky_horizon_color = s["sky_horizon"]
			material.ground_horizon_color = s["sky_horizon"]
	if lamps:
		lamps.visible = s["lamps_on"]
	if is_instance_valid(leaves):
		var fly: bool = not s["lamps_on"] and weather["kind"] == "" and weather["season"] != 3
		leaves.emitting = fly
		if not _applied:
			leaves.visible = fly  # a scene that opens at night has no leaves left over from the day, nor from another weather
		elif fly:
			leaves.visible = true
	var glow: bool = s["lamps_on"] and weather["kind"] == "" and weather["season"] != 3
	if is_instance_valid(fireflies) and fireflies.emitting != glow:
		fireflies.visible = glow
		fireflies.emitting = glow
		if glow:
			fireflies.restart(true)
	_applied = true
