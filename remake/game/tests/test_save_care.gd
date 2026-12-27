extends RefCounted
## What a new game, a deletion, a copy and a recovery do to the files of a save (FarmCore.start_new_game, delete_save,
## copy_save, recover_save; docs/desenho-remake-conforto.md, "Apagar, copiar e recuperar"). Nothing the player had is
## gone by one press.

const Files := preload("res://tests/test_save_files.gd")


func _held(dir: String) -> Dictionary:
	var core := FarmCore.new()
	var s := core.peek(dir)
	core.free()
	return s


func test_the_save_a_new_game_replaced_outlives_the_next_saves() -> bool:
	var dir := Files._fresh("care_new")
	var old := Files._save_text("care_making", 2)
	Files._write(dir.path_join("farm.json"), old)
	var core := FarmCore.new()
	core.start_new_game(dir)
	core.save()
	core.save()
	var ok: bool = core.peek(dir)["replaced"] and Files._read(dir.path_join("farm.replaced.json")) == old
	ok = ok and int(core.peek(dir)["minute_of_day"]) == 520
	ok = ok and core.recover_save(dir) and Files._read(dir.path_join("farm.json")) == old
	ok = ok and core.peek(dir)["replaced"] and core.recover_save(dir) and int(core.peek(dir)["minute_of_day"]) == 520
	ok = ok and Files._read(dir.path_join("farm.replaced.json")) == old
	core.free()
	Files._remove_tree(dir)
	return ok


## A second new game must not cost the save the first one replaced: the older one stays in a numbered file.
func test_an_older_replaced_save_is_put_aside_and_not_lost() -> bool:
	var dir := Files._fresh("care_twice")
	var old := Files._save_text("care_making", 2)
	Files._write(dir.path_join("farm.json"), old)
	var core := FarmCore.new()
	core.start_new_game(dir)
	core.start_new_game(dir)
	var ok: bool = Files._read(dir.path_join("farm.replaced-1.json")) == old and core.peek(dir)["replaced"]
	ok = ok and core.recover_save(dir) and core.recover_save(dir)  # there and back: nothing new to put aside
	ok = ok and not FileAccess.file_exists(dir.path_join("farm.replaced-2.json"))
	core.free()
	Files._remove_tree(dir)
	return ok


func test_a_deleted_save_can_be_recovered() -> bool:
	var dir := Files._fresh("care_delete")
	var old := Files._save_text("care_making", 2)
	Files._write(dir.path_join("farm.json"), old)
	Files._write(dir.path_join("farm.bak.json"), old)
	var core := FarmCore.new()
	var ok: bool = core.delete_save(dir) and core.peek(dir)["outcome"] == "new_game" and core.peek(dir)["replaced"]
	ok = ok and not core.delete_save(dir) and Files._read(dir.path_join("farm.replaced.json")) == old  # nothing there now
	ok = ok and core.recover_save(dir) and Files._read(dir.path_join("farm.json")) == old and not core.peek(dir)["replaced"]
	ok = ok and not core.recover_save(dir)
	core.free()
	Files._remove_tree(dir)
	return ok


## The good one is the backup: it is what is kept, and the broken one is set aside.
func test_a_restored_save_is_deleted_and_copied_from_its_backup() -> bool:
	var dir := Files._fresh("care_restored")
	var good := Files._save_text("care_making", 2)
	Files._write(dir.path_join("farm.bak.json"), good)
	Files._write(dir.path_join("farm.json"), "{\"vers")
	var other := dir.path_join("slot_2")
	var core := FarmCore.new()
	var ok: bool = core.copy_save(dir, other) and Files._read(other.path_join("farm.json")) == good
	ok = ok and core.delete_save(dir) and Files._read(dir.path_join("farm.replaced.json")) == good
	ok = ok and Files._read(dir.path_join("farm.broken-1.json")) == "{\"vers" and core.peek(dir)["outcome"] == "new_game"
	core.free()
	Files._remove_tree(dir)
	return ok


func test_a_copy_goes_only_to_an_empty_place() -> bool:
	var dir := Files._fresh("care_copy")
	var old := Files._save_text("care_making", 2)
	var taken := Files._save_text("care_making", 3)
	Files._write(dir.path_join("farm.json"), old)
	var other := dir.path_join("slot_2")
	var broken := dir.path_join("slot_3")
	for folder in [other, broken]:
		DirAccess.make_dir_recursive_absolute(folder)
	Files._write(other.path_join("farm.json"), taken)
	Files._write(broken.path_join("farm.json"), "{")
	var core := FarmCore.new()
	var ok: bool = not core.copy_save(dir, other) and Files._read(other.path_join("farm.json")) == taken
	ok = ok and not core.copy_save(dir, broken) and Files._read(broken.path_join("farm.json")) == "{"
	ok = ok and not core.copy_save(dir.path_join("none"), dir.path_join("other"))
	core.free()
	Files._remove_tree(dir)
	return ok


func test_the_date_of_a_save_does_not_depend_on_the_zone() -> bool:
	var dir := Files._fresh("care_date")
	var core := FarmCore.new()
	core.start(dir)
	core.save()
	var at := Time.get_unix_time_from_datetime_string(String(_held(dir)["saved_at"]))
	core.free()
	Files._remove_tree(dir)
	return absf(at - Time.get_unix_time_from_system()) < 5.0


## `name` in `dir` as a file that takes nothing: a full disk.
func _full(dir: String, name: String) -> void:
	DirAccess.open(dir).create_link("/dev/full", ProjectSettings.globalize_path(dir.path_join(name)))


func _one(name: String) -> Array:
	var dir := Files._fresh(name)
	var old := Files._save_text("care_making", 2)
	Files._write(dir.path_join("farm.json"), old)
	Files._write(dir.path_join("farm.bak.json"), old)
	return [dir, old]


func test_a_full_disk_deletes_nothing() -> bool:
	var made := _one("care_full")
	var dir: String = made[0]
	var core := FarmCore.new()
	_full(dir, "farm.replaced.json.tmp")
	var ok: bool = not core.delete_save(dir) and Files._read(dir.path_join("farm.json")) == made[1]
	ok = ok and Files._read(dir.path_join("farm.bak.json")) == made[1] and not core.peek(dir)["replaced"]
	_full(dir, "farm.replaced.json.tmp")
	ok = ok and not core.start_new_game(dir) and Files._read(dir.path_join("farm.json")) == made[1]
	var other := dir.path_join("slot_2")
	DirAccess.make_dir_recursive_absolute(other)
	_full(other, "farm.json.tmp")
	ok = ok and not core.copy_save(dir, other) and not FileAccess.file_exists(other.path_join("farm.json"))
	core.free()
	Files._remove_tree(dir)
	return ok


## Whatever step of a recovery fails, both saves are still there, where the screen can find them.
func test_a_recovery_that_fails_loses_neither() -> bool:
	var made := _one("care_fails")
	var dir: String = made[0]
	var waiting := Files._save_text("care_making", 3)
	Files._write(dir.path_join("farm.replaced.json"), waiting)
	var core := FarmCore.new()
	var ok := true
	for name in ["farm.replaced.json.tmp", "farm.json.tmp"]:
		_full(dir, name)
		ok = ok and not core.recover_save(dir) and Files._read(dir.path_join("farm.json")) == made[1]
		ok = ok and Files._read(dir.path_join("farm.replaced.json")) == waiting
		ok = ok and not FileAccess.file_exists(dir.path_join("farm.replaced-1.json"))
	ok = ok and core.recover_save(dir) and Files._read(dir.path_join("farm.json")) == waiting
	ok = ok and Files._read(dir.path_join("farm.replaced.json")) == made[1]
	core.free()
	Files._remove_tree(dir)
	return ok


func test_a_failed_deletion_leaves_the_older_one_waiting() -> bool:
	var made := _one("care_older")
	var dir: String = made[0]
	var waiting := Files._save_text("care_making", 3)
	Files._write(dir.path_join("farm.replaced.json"), waiting)
	_full(dir, "farm.replaced.json.tmp")
	var core := FarmCore.new()
	var ok: bool = not core.delete_save(dir) and Files._read(dir.path_join("farm.replaced.json")) == waiting
	core.free()
	Files._remove_tree(dir)
	return ok
