class_name ClockBar
extends PanelContainer
## The farm's day, time and speed at the top of the screen, with buttons for the mouse
## (docs/desenho-remake-conforto.md, "Relógio da fazenda"). The keys and the controller are farm.gd's; the buttons never
## take the focus.

signal slower
signal faster
signal hold  ## the player's pause, or back from it
signal skip

@onready var _time: Label = %Time
@onready var _speed: Label = %Speed


func _ready() -> void:
	for pair: Array in [[%Slower, slower], [%Faster, faster], [%Hold, hold], [%Skip, skip]]:
		(pair[0] as Button).pressed.connect((pair[1] as Signal).emit)
	Settings.changed.connect(_name_keys)
	_name_keys()


func _name_keys() -> void:
	for pair: Array in [[%Slower, "HINT_CLOCK_SLOWER"], [%Faster, "HINT_CLOCK_FASTER"], [%Hold, "HINT_CLOCK_HOLD"],
			[%Skip, "HINT_CLOCK_SKIP"]]:
		(pair[0] as Button).tooltip_text = Settings.say(pair[1])


## `day` from 1, `minute` of the day; `speed` as the farm runs now.
func show_clock(day: int, minute: int, speed: float, held: bool, skipping: bool) -> void:
	_time.text = tr("CLOCK_TIME") % [day, minute / 60, minute % 60]
	_speed.text = tr("CLOCK_SKIPPING") if skipping else tr("CLOCK_HELD") if held \
			else ("½×" if speed == 0.5 else "%d×" % roundi(speed))
	%Hold.text = "▶" if held else "II"


func shown() -> Dictionary:
	return {"time": _time.text, "speed": _speed.text}
