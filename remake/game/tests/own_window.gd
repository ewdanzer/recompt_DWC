extends RefCounted
## For the picture scenes (*_shots.tscn), as launch.gd does for its tests: the person's own mouse, keyboard and controller
## stay out of the window, where one key typed for another program would open a menu over the picture. What a scene sends
## with push_input does not come this way.


static func keep() -> void:
	DisplayServer.window_set_input_event_callback(func(_event: InputEvent) -> void: pass)
