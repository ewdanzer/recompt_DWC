extends Node
## Prints "RemakeInfo <version>" when the extension loaded, "RemakeInfo missing" when it did not.


func _ready() -> void:
	if ClassDB.class_exists("RemakeInfo"):
		print("RemakeInfo %s" % ClassDB.instantiate("RemakeInfo").version())
	else:
		print("RemakeInfo missing")
