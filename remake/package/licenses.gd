extends SceneTree
## Prints the licences of the engine and of what is in it, for the package's THIRD-PARTY.txt.


func _initialize() -> void:
	print("Godot Engine\n\n" + Engine.get_license_text())
	for part: Dictionary in Engine.get_copyright_info():
		print("\n" + String(part["name"]))
		for piece: Dictionary in part["parts"]:
			for owner: String in piece["copyright"]:
				print("  Copyright " + owner)
			print("  License: " + String(piece["license"]))
	var licenses := Engine.get_license_info()
	for id: String in licenses:
		print("\n---- %s ----\n\n%s" % [id, licenses[id]])
	quit()
