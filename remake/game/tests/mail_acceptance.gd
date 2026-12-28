extends "res://tests/hunt_acceptance.gd"
## The letters end to end (docs/plano-remake-cartas.md, task 6), driven by remake/tests/mail_acceptance.py as the hunt's
## (whose title and pack these are), on the invented layers of mail_layers.gd, with the controller only:
##   --run first: the save has two strong Koromon, the championship won, and three letters (found money, an offer for
##     the second Koromon, Ann's challenge). Continue; L1 opens the letters; A and A take the money, A and A sell, A and
##     A open the challenge's team; the battle (A on Skip, A on Continue) and its prize. The clock runs: the President's
##     letter comes and opens by itself; its team page, B, and the letter is still in the box. The window is closed.
##   --run second: Continue; the farm is read again, and the letter does not open by itself a second time.

const Mail := preload("res://tests/mail_layers.gd")


func _prepare(dir: String) -> Dictionary:
	var prep := dir.path_join("../prep").simplify_path()
	DirAccess.make_dir_recursive_absolute(prep)
	var edits := {'"classification": 0': '"classification": 3'}
	edits.merge(Hunt.STRONG)
	var maker := Mail.core_with(prep, 2, [Mail.GIFT, Mail.OFFER, Mail.CHALLENGE], edits)
	maker.save()
	var s := _farm_of(maker.snapshot())
	maker.free()
	DirAccess.copy_absolute(prep.path_join("farm.json"), dir.path_join("farm.json"))
	return s


## The run after the title: what hunt_acceptance.gd calls on the first run.
func _hunt(farm: Node, core: FarmCore) -> Dictionary:
	var m := {}
	var menu: MailMenu = farm.mail_menu
	m["button"] = (farm.get_node("Hud/MailButton") as Button).text
	var typed := InputEventKey.new()  # as if the person typed while the window has the focus: launch.gd keeps it out
	typed.keycode = KEY_ESCAPE
	typed.pressed = true
	Input.parse_input_event(typed)
	await process_frame
	await _tap(JOY_BUTTON_LEFT_SHOULDER)
	m["opened"] = menu.shown()
	await _tap(JOY_BUTTON_A)
	await _tap(JOY_BUTTON_A)
	m["money_taken"] = [core.money(), menu.shown()]
	await _tap(JOY_BUTTON_A)
	await _tap(JOY_BUTTON_A)
	m["sold"] = [core.money(), core.snapshot()["digimon"].size(), menu.shown()]
	await _tap(JOY_BUTTON_A)
	await _tap(JOY_BUTTON_A)
	var team: MatchMenu = farm.match_menu
	m["team"] = {"mail_closed": not menu.visible, "visible": team.visible, "title": team.shown()["title"],
		"team": team.shown()["team"], "focus": team.get_node("%Fight").has_focus()}
	team.get_node("%Fight").grab_focus()
	await _tap(JOY_BUTTON_A)
	var scene: BattleScene = farm.battle_scene
	m["battle"] = scene != null
	if scene == null:
		return m
	await process_frame
	_press(JOY_BUTTON_A)  # Skip
	for i in 3:
		await process_frame
	m["result"] = scene.shown()["result"]
	_press(JOY_BUTTON_A)  # Continue
	for i in 3:
		await process_frame
	m["after_battle"] = [core.money(), farm.battle_scene == null and farm.visible]
	await _until(func() -> bool: return menu.visible, core)
	m["president"] = menu.shown()
	for i in 2:
		await _tap(JOY_BUTTON_A)
	m["president_team"] = [team.visible, team.shown()["title"]]
	await _tap(JOY_BUTTON_B)
	m["kept"] = not team.visible and core.mail().any(func(l: Dictionary) -> bool: return l["record"] == 173)
	for i in 3:
		await process_frame
	m["opens_once"] = not menu.visible
	core.save()
	m["saved"] = _saved()
	return m


func _tap(button: JoyButton) -> void:
	_press(button)
	await process_frame


## The farm's minutes run, ten a second, until `done` (or ten seconds), then stop.
func _until(done: Callable, core: FarmCore) -> void:
	core.minutes_per_second = 10.0
	core.paused = false
	var deadline := Time.get_ticks_msec() + 10000
	while Time.get_ticks_msec() < deadline and not done.call():
		await process_frame
	core.minutes_per_second = 0.0


func _farm_of(s: Dictionary) -> Dictionary:
	var out := super._farm_of(s)
	out["mail"] = s["mail"]
	return out


func _saved() -> Dictionary:
	var out := super._saved()
	var dir := _arg(OS.get_cmdline_user_args(), "--save-dir")
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(dir.path_join("farm.json")))
	if parsed is Dictionary:
		out["version"] = parsed["version"]
		out["money"] = parsed["farm"]["money"]
		out["letters"] = parsed["farm"]["mail"]["letters"].map(func(l: Dictionary) -> int: return int(l["record"]))
	return out


func _on_node_added(node: Node) -> void:
	super._on_node_added(node)
	if node is FarmCore:
		node.set_letters_json(Mail.write(String(_layers["hunt"]).get_base_dir()))
