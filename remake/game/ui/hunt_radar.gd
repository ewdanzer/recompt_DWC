class_name HuntRadar
extends Control
## The hunt's radar (docs/desenho-remake-loja.md, "Os radares"): the field seen from above, the tamer, and a dot for each
## wild Digimon the farm's radars cover, in its stage's colour, with the stage's number
## in the safe colours (only here: the ring in the field keeps saying what A
## does); one down is grey, the target has a ring.

const DOWN_COLOR := Color(0.55, 0.55, 0.6)

var _field := Vector2.ONE
var _tamer := Vector2.ZERO
var _points: Array = []


## `field`: the field's size in metres, its middle at (0, 0); `points`: [{"wild", "at" (metres), "stage", "down",
## "target"}].
func show_points(field: Vector2, tamer: Vector2, points: Array) -> void:
	_field = field
	_tamer = tamer
	_points = points
	queue_redraw()


func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.05, 0.09, 0.13, 0.78))
	draw_rect(Rect2(Vector2.ZERO, size), Color(1, 0.97, 0.86, 0.7), false, 2.0)
	for p: Dictionary in _points:
		var at := _on_map(p["at"])
		var stage := clampi(int(p["stage"]), 0, 6)
		var color := DOWN_COLOR if bool(p["down"]) else Settings.color("stage_%d" % stage)
		if Settings.safe_colors:  # the number too: seven colours are many to tell apart
			draw_circle(at, 9.0, color)
			draw_string(get_theme_default_font(), at + Vector2(-9, 5), str(stage), HORIZONTAL_ALIGNMENT_CENTER, 18, 15, Color.BLACK)
		else:
			draw_circle(at, 6.0, color)
		if bool(p["target"]):
			draw_arc(at, 12.0 if Settings.safe_colors else 10.0, 0.0, TAU, 24, Color.WHITE, 2.0, true)
	var me := _on_map(_tamer)
	draw_colored_polygon(PackedVector2Array([me + Vector2(0, -8), me + Vector2(7, 6), me + Vector2(-7, 6)]),
		Color(1, 0.35, 0.25))


func _on_map(at: Vector2) -> Vector2:
	return (at / _field + Vector2(0.5, 0.5)) * size
