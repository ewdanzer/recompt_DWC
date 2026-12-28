extends Node3D
## The farm: a fenced field of 24 x 16 m, a barn, and its Digimon. The farm runs on the remake's own rules (FarmCore);
## --oracle follows the recompiled game instead (OracleBridge, development).
## User arguments for the picture tests: --offline (the core's slice save farm, standing still), --hide-digimon,
## --minute N (the light at minute N of the day, whatever the game's clock says), --no-shadows, --no-tilt-shift,
## --no-glow, --no-fireflies, --report-lamps (prints "lamp <name> <x> <y>" and "lamp_base <name> <x> <y>": each lamp
## and the ground under it on screen, in pixels),
## --open-status (the Digimon's sheet open), --open-training and --open-guide (the sheet with that panel over it),
## --open-match (the day's battles), --open-hunt (the hunt's gates), --open-shop, --open-mail,
## --open-cages,
## --report-ui (prints "ui status_panel <x> <y> <w> <h>", in pixels),
## --render-1080p (the content rendered at exactly 1920x1080, see render_at_1080p) and --save-dir DIR (load and save
## the farm there; without it, and without the title screen's, the farm starts new and does not save).

const FIELD := Vector2(24.0, 16.0)
const POST_SPACING := 2.0
const OVERVIEW_M := 26.5  ## from the field's middle to the camera that shows all of it

var hand := false  ## the cursor is a hand now
var _mouse := Vector2(-1, -1)  ## where it last moved to

@onready var digimon: DigimonSprite = $Digimon
@onready var director: FarmDirector = $FarmDirector
@onready var bridge: OracleBridge = $OracleBridge
@onready var core: FarmCore = $FarmCore
@onready var sky: FarmSky = $Sky
@onready var sun: DirectionalLight3D = $Sun
@onready var camera: Camera3D = $Camera
@onready var status_menu: StatusMenu = $Hud/StatusMenu
@onready var match_menu: MatchMenu = $Hud/MatchMenu
@onready var gate_menu: GateMenu = $Hud/GateMenu
@onready var shop_menu: ShopMenu = $Hud/ShopMenu
@onready var cage_menu: CageMenu = $Hud/CageMenu
@onready var mail_menu: MailMenu = $Hud/MailMenu
@onready var options_menu: OptionsMenu = $Hud/OptionsMenu
@onready var clock_bar: ClockBar = $Hud/ClockBar

## Where the farm comes from: "core" (the remake's rules, the default), "oracle" (the recompiled game: --oracle) or
## "offline" (the core standing still, for pictures: --offline). Empty: from the command line.
var source := ""
## Where the farm is saved (farm.json and its backup): the title screen's Title.save_dir, or --save-dir. Empty: the
## farm does not save.
## The battle on screen (scenes/battle.tscn), while there is one: the farm is hidden behind it.
var battle_scene: BattleScene
## The hunt on screen (scenes/hunt.tscn), while there is one: the farm is hidden behind it, as behind a battle.
var hunt_scene: HuntScene
var save_dir := ""
## The warning the title screen showed about the save; the real load's shows on the farm only when it differs.
var shown_warning := ""
## The player's pause: the clock stands until they ask again. It is not kept.
var held := false
var _roofs := {}  ## the barn's roof under each depth of snow, made when first shown
var _grounds := {}  ## the grass of each season, and the snow, made when first shown

const BUTTON_WIDTH := 184.0


func _ready() -> void:
	_build_fence()
	var args := OS.get_cmdline_user_args()
	if "--render-1080p" in args:
		render_at_1080p(get_window())
	director.hidden = "--hide-digimon" in args
	sun.shadow_enabled = not "--no-shadows" in args
	$Camera/PostFx.visible = not "--no-tilt-shift" in args
	$WorldEnvironment.environment.glow_enabled = not "--no-glow" in args
	if "--no-fireflies" in args:
		$Fireflies.free()
	if "--report-lamps" in args:
		_report_lamps.call_deferred()
	$Hud/StatusButton.pressed.connect(open_status)
	$Hud/FightButton.pressed.connect(open_match)
	$Hud/HuntButton.pressed.connect(open_hunt)
	$Hud/ShopButton.pressed.connect(open_shop)
	$Hud/MailButton.pressed.connect(open_mail)
	$Hud/CagesButton.pressed.connect(open_cages)
	$Hud/OptionsButton.pressed.connect(open_options)
	for button: Node in $Hud.get_children():
		if button is Button:
			button.minimum_size_changed.connect(_lay_buttons)
	options_menu.leave_asked.connect(leave)
	clock_bar.slower.connect(change_speed.bind(-1))
	clock_bar.faster.connect(change_speed.bind(1))
	clock_bar.hold.connect(hold)
	clock_bar.skip.connect(skip)
	mail_menu.challenge_accepted.connect(_on_challenge_accepted)
	mail_menu.sold.connect(_on_digimon_sold)
	status_menu.digimon_joined.connect(gate_menu.digimon_joined)
	status_menu.let_go.connect(func(index: int, digimon_name: String) -> void:
		_on_digimon_sold(index)
		director.show_notice(tr("NOTICE_FAREWELL") % digimon_name))
	match_menu.battle_started.connect(_on_battle_started)
	match_menu.replay_started.connect(_on_replay_started)
	match_menu.rivals_read.connect(_extract_missing)
	gate_menu.hunt_started.connect(_on_hunt_started)
	director.time_changed.connect(sky.apply)
	director.weather_changed.connect(_show_weather)
	sky.apply(720)
	Sound.prepare()
	var at := args.find("--minute")
	if at >= 0 and at + 1 < args.size():
		director.force_minute = int(args[at + 1])
	digimon.visible = false
	if source.is_empty():
		source = "oracle" if "--oracle" in args else ("offline" if "--offline" in args else "core")
	var dir_at := args.find("--save-dir")
	if save_dir.is_empty() and dir_at >= 0 and dir_at + 1 < args.size():
		save_dir = args[dir_at + 1]
	if source == "oracle":
		director.connect_bridge(bridge)
	else:
		core.paused = source == "offline"
		director.wander = source != "offline"
		if source == "core":
			_show_whole_farm()
		status_menu.core = core
		core.snapshot_updated.connect(_count_letters)
		core.skip_ended.connect(_on_skip_ended)
		var warning := Title.warning_text(director.connect_core(core, save_dir))
		_count_letters(core.snapshot())
		if not warning.is_empty() and warning != shown_warning:
			director.show_notice(warning)
	if "--open-status" in args or "--open-training" in args or "--open-guide" in args:
		open_status()
	if "--open-training" in args:
		status_menu.open_training()
	elif "--open-guide" in args:
		status_menu.open_guide()
	if "--open-match" in args:
		open_match()
	if "--open-hunt" in args:
		open_hunt()
	if "--open-shop" in args:
		open_shop()
	if "--open-cages" in args:
		open_cages()
	if "--open-mail" in args:
		open_mail()
	if "--report-ui" in args:
		_report_ui.call_deferred()
	$Hud/FightButton.visible = source != "oracle"
	$Hud/HuntButton.visible = source != "oracle"
	$Hud/ShopButton.visible = source != "oracle"
	$Hud/CagesButton.visible = source != "oracle"
	$Hud/MailButton.visible = source != "oracle"
	$Hud/OptionsButton.visible = source != "oracle"
	clock_bar.visible = source == "core"


## The camera back along its view until all the cages (FarmPlots) are in the picture, with the sharp band as wide. The
## pictures without the game (--offline) and the recompiled game's farm, of one place, keep the scene's.
func _show_whole_farm() -> void:
	camera.position = camera.basis.z * OVERVIEW_M
	var post: MeshInstance3D = $Camera/PostFx
	var blur: ShaderMaterial = post.get_surface_override_material(0).duplicate()
	blur.set_shader_parameter("focus_distance", OVERVIEW_M)
	blur.set_shader_parameter("focus_band", 0.6)
	blur.set_shader_parameter("max_blur_px", 3.0)
	post.set_surface_override_material(0, blur)
	$DirtPatch.visible = false


## Renders the window's content at exactly 1920x1080, whatever size the window got (the screen may be too small for
## it): the picture tests and perf.gd measure that size. The game itself scales its 2D to the window (canvas_items).
static func render_at_1080p(window: Window) -> void:
	window.content_scale_mode = Window.CONTENT_SCALE_MODE_VIEWPORT
	window.content_scale_aspect = Window.CONTENT_SCALE_ASPECT_KEEP
	window.content_scale_size = Vector2i(1920, 1080)


## Opens the sheet of farm.digimon[index] (-1: the one of the last time, else the first), if there is one; L and R then go round the others.
func open_status(index := -1) -> void:
	var list: Array = director.last_snapshot.get("digimon", [])
	var i := index
	if i < 0:
		i = status_menu.digimon_index if status_menu.digimon_index < list.size() else 0
	if i >= list.size() or _menu_open():
		return
	status_menu.digimon_index = i
	status_menu.digimon_count = list.size()
	status_menu.show_digimon(list[i], director.minute_of_day, FarmDirector.day_index(director.last_snapshot))


## What the sheet and the gates remember is a place in the farm's list, which a sale or a farewell moves.
func _on_digimon_sold(index: int) -> void:
	if status_menu.digimon_index == index:
		status_menu.digimon_index = 0
	elif status_menu.digimon_index > index:
		status_menu.digimon_index -= 1
	gate_menu.digimon_left(index)


## Opens the day's battles (the remake's rules only: the recompiled game has its own menus).
func open_match() -> void:
	if source == "oracle" or _menu_open():
		return
	var rivals := []
	for o: Dictionary in core.offers():
		rivals.append_array(o.get("rivals", []))
	_extract_missing(rivals)  # the opposing teams' pictures
	match_menu.open(core)


## Opens the hunt's gates (the remake's rules only).
func open_hunt() -> void:
	if source == "oracle" or _menu_open():
		return
	gate_menu.open(core)


## Opens the shop (the remake's rules only); the farm's clock waits meanwhile.
func open_shop() -> void:
	if source == "oracle" or _menu_open():
		return
	shop_menu.open(core)


## Opens the cages (the remake's rules only); the farm's clock waits meanwhile.
func open_cages() -> void:
	if source == "oracle" or _menu_open():
		return
	cage_menu.open(core)


## Opens the letters (the remake's rules only) at letter `index`, or at the first unread one; the clock waits meanwhile.
func open_mail(index := -1) -> void:
	if source == "oracle" or _menu_open():
		return
	mail_menu.open(core, index)


## The row of buttons, from the right corner: each as wide as its text asks, at least BUTTON_WIDTH.
func _lay_buttons() -> void:
	var right := -36.0
	for name: String in ["StatusButton", "FightButton", "HuntButton", "ShopButton", "MailButton", "CagesButton", "OptionsButton"]:
		var button: Button = $Hud.get_node(name)
		if not button.visible:
			continue
		var width := maxf(BUTTON_WIDTH, button.get_combined_minimum_size().x)
		button.offset_right = right
		button.offset_left = right - width
		right -= width + 16.0


## Opens the options over the farm; its clock waits meanwhile.
func open_options() -> void:
	if source == "oracle" or _menu_open():
		return
	options_menu.open_over(core)


## Saves the farm and goes back to the title screen. When it cannot save it stays, and the farm says why.
func leave() -> void:
	if not save_dir.is_empty() and not core.save():
		return
	set_process(false)  # or it would ask for its own song once more, over the title's
	var tree := get_tree()
	var title: Node = load("res://scenes/title.tscn").instantiate()
	tree.root.add_child(title)
	tree.current_scene = title
	queue_free()


## The clock's speed, one step of GameSettings.SPEEDS; it also ends the player's pause.
func change_speed(step: int) -> void:
	if source != "core" or _menu_open():
		return
	held = false
	core.stop_skip()
	var i := GameSettings.SPEEDS.find(Settings.clock_speed)
	Settings.clock_speed = GameSettings.SPEEDS[clampi(i + step, 0, GameSettings.SPEEDS.size() - 1)]
	Settings.save_settings()
	Sound.ui("focus")


func hold() -> void:
	if source != "core" or _menu_open():
		return
	core.stop_skip()
	held = not held
	Sound.ui("focus")


## Runs the clock fast until something happens; asked again, it stops there.
func skip() -> void:
	if source != "core" or _menu_open():
		return
	if core.skipping():
		core.stop_skip()
	else:
		core.skip()
	Sound.ui("confirm")


## Why Skip stopped, when nothing else on the screen says it.
func _on_skip_ended(kind: String, digimon: int) -> void:
	var list: Array = director.last_snapshot.get("digimon", [])
	if kind in ["hungry", "soiled", "woke"] and digimon >= 0 and digimon < list.size():
		director.show_notice(tr("SKIP_" + kind.to_upper()) % GrowthText.display_name(String(list[digimon].get("name", ""))))


## The speed the farm runs at now. With a menu open, at most 1: there one reads and chooses.
func _run_clock() -> void:
	if source != "core":
		return
	core.time_scale = 0.0 if held else minf(Settings.clock_speed, 1.0) if _menu_open() else Settings.clock_speed
	if _menu_open():
		core.stop_skip()
	clock_bar.show_clock(FarmDirector.day_index(director.last_snapshot) + 1, director.minute_of_day, core.time_scale, held,
			core.skipping())


func _count_letters(s: Dictionary) -> void:
	var count := int(s.get("mail", {}).get("count", 0))
	$Hud/MailButton.text = tr("MAIL_BUTTON") if count == 0 else tr("MAIL_BUTTON_N") % count


## A letter's challenge: its team page, with the opposing team's pictures.
func _on_challenge_accepted(offer: Dictionary) -> void:
	_extract_missing(offer.get("rivals", []))
	match_menu.open_challenge(core, offer)


## A letter that opens by itself (the President's) does so once nothing else is on the screen.
func _process(_delta: float) -> void:
	_play_song()
	_run_clock()
	_point()
	director.glow.waiting = _menu_open()
	if source != "core" or _menu_open():
		return
	var due := core.mail_due()
	if due >= 0:
		open_mail(due)


## The original's song for what is on the screen (arm9:0x020BE7F4: farm, shop, battles, the hunt's globe); a battle and
## a hunt have their own.
func _play_song() -> void:
	if battle_scene != null or hunt_scene != null:
		return
	Sound.music("SEQ_U_21" if shop_menu.visible else "SEQ_N_05" if match_menu.visible
			else "SEQ_N_03" if gate_menu.visible else "SEQ_U_06")


## A menu over the farm, or a battle or a hunt in its place: one at a time.
func _menu_open() -> bool:
	return status_menu.visible or match_menu.visible or gate_menu.visible or shop_menu.visible \
			or mail_menu.visible or cage_menu.visible or options_menu.visible or battle_scene != null or hunt_scene != null


## The sprite sets of `entries` ({species, sprite_base}) that no art pack draws and the cache lacks, extracted now when
## the ROM is at hand (the menu or the battle is loading), as FarmDirector._show_art draws: a pack first.
func _extract_missing(entries: Array) -> void:
	var bases := PackedStringArray()
	for e: Dictionary in entries:
		var base := String(e.get("sprite_base", ""))
		if base.is_empty() or bases.has(base) or not director.art_packs().from_packs(String(e.get("species", "")), false).is_empty():
			continue
		bases.append(base)
	if not bases.is_empty() and not RomCache.has_all(bases) and RomCache.can_extract():
		RomCache.ensure(bases)


## The battle's scene over the farm, hidden meanwhile (the farm's clock is paused by begin_battle). The sprite sets
## the cache lacks are extracted first: the battle is loading.
func _on_battle_started(battle: BattleCore, offer: Dictionary) -> void:
	_extract_missing(battle.snapshot().get("fighters", []))
	battle_scene = preload("res://scenes/battle.tscn").instantiate()
	get_tree().root.add_child(battle_scene)
	battle_scene.show_weather(Weather.now(core.snapshot()))
	battle_scene.start(core, battle, offer)
	battle_scene.finished.connect(_on_battle_finished)
	battle_scene.round_starting.connect(_on_round_starting)
	visible = false
	$Hud.visible = false


## An event's next round: its opponents' sprite sets, as for the first round.
func _on_round_starting(battle: BattleCore) -> void:
	_extract_missing(battle.snapshot().get("fighters", []))


## "Replay the last battle" from the match menu: the battle's scene with the replay (docs/desenho-remake-ordens.md,
## "Rever"); the farm's clock waits meanwhile and goes back to how it was.
func _on_replay_started(battle: BattleCore) -> void:
	_extract_missing(battle.snapshot().get("fighters", []))
	var was_paused := core.paused
	core.paused = true
	battle_scene = preload("res://scenes/battle.tscn").instantiate()
	get_tree().root.add_child(battle_scene)
	battle_scene.show_weather(Weather.now(core.snapshot()))  # today's: the battle does not keep its own
	battle_scene.start_replay(core, battle)
	battle_scene.finished.connect(func(_result: Dictionary) -> void:
		core.paused = was_paused
		_on_battle_finished(_result))
	visible = false
	$Hud.visible = false


## The hunt's scene over the farm, hidden meanwhile (begin_hunt paused the farm's clock). The wild ones' sprite sets
## the cache lacks are extracted first: the hunt is loading.
func _on_hunt_started(hunt: HuntCore, gate: Dictionary) -> void:
	_extract_missing(hunt.snapshot().get("wild", []))
	if core.kit().any(func(k: Dictionary) -> bool: return k["ground"] == "light"):
		_extract_missing(hunt.lurable())  # those a light in the kit can bring
	hunt_scene = preload("res://scenes/hunt.tscn").instantiate()
	get_tree().root.add_child(hunt_scene)
	hunt_scene.start(core, hunt, gate)
	Sound.effect("STRM_JINGLE_ME_S_001_3")
	hunt_scene.finished.connect(_on_hunt_finished)
	visible = false
	$Hud.visible = false


## The season on the grass, and what falls (docs/desenho-remake-clima.md).
func _show_weather(weather: Dictionary) -> void:
	sky.weather = weather
	var ground: MeshInstance3D = $Ground
	var look := "%d|%d" % [weather["season"], Weather.lying(weather)]
	if not _grounds.has(look):
		var material: StandardMaterial3D = ground.mesh.surface_get_material(0).duplicate()
		Weather.dress(material, weather)
		_grounds[look] = material
	ground.set_surface_override_material(0, _grounds[look])
	$Plots.snow = Weather.lying(weather)
	$Woods.dress(weather)
	_snow_the_roof(Weather.lying(weather))
	Weather.fall(self, weather["kind"])


## The barn's roof under `lies` of snow; its own again without any.
func _snow_the_roof(lies: int) -> void:
	var roof: MeshInstance3D = $Barn/Roof
	if lies == 0:
		roof.set_surface_override_material(0, null)
		return
	if not _roofs.has(lies):
		var material: StandardMaterial3D = roof.mesh.surface_get_material(0).duplicate()
		material.albedo_texture = Weather.snowed(material.albedo_texture, lies)
		_roofs[lies] = material
	roof.set_surface_override_material(0, _roofs[lies])


## Back on the end of the hunt: to the farm, which finish_hunt already changed (the ones kept) and saved.
func _on_hunt_finished(_result: Dictionary) -> void:
	hunt_scene.queue_free()
	hunt_scene = null
	visible = true
	$Hud.visible = true
	camera.make_current()


## Continue on the result: back to the farm, which finish_battle already changed and saved.
func _on_battle_finished(_result: Dictionary) -> void:
	battle_scene.queue_free()
	battle_scene = null
	visible = true
	$Hud.visible = true
	camera.make_current()


func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_CLOSE_REQUEST and source != "oracle" and core:
		core.save()


## The cursor is a hand over what a click does something to: looked at in every frame, as the mouse may be still and what
## is under it not, and the menus and buttons keep the mouse's moves to themselves.
func _point() -> void:
	var on := false
	if not _menu_open() and get_viewport().gui_get_hovered_control() == null:
		on = director.under(_mouse) != [-1, ""]
	_hand(on)


func _hand(on: bool) -> void:
	if hand == on:
		return
	hand = on
	Input.set_default_cursor_shape(Input.CURSOR_POINTING_HAND if on else Input.CURSOR_ARROW)


func _exit_tree() -> void:
	_hand(false)


func _input(event: InputEvent) -> void:
	if event is InputEventMouseMotion:
		_mouse = event.position


func _unhandled_input(event: InputEvent) -> void:
	if battle_scene != null or hunt_scene != null:
		return
	if event.is_action_pressed("open_status"):
		open_status()
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("open_match"):
		open_match()
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("open_hunt"):
		open_hunt()
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("open_shop"):
		open_shop()
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("open_cages"):
		open_cages()
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("open_mail"):
		open_mail()
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("clock_slower") or event.is_action_pressed("clock_faster"):
		change_speed(1 if event.is_action_pressed("clock_faster") else -1)
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("clock_pause"):
		hold()
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("clock_skip"):
		skip()
		get_viewport().set_input_as_handled()
	elif event.is_action_pressed("ui_cancel"):
		open_options()
		get_viewport().set_input_as_handled()
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
		var under := director.under(event.position)
		if under[0] >= 0:
			open_status(under[0])
			get_viewport().set_input_as_handled()
		elif under[1] != "" and not _menu_open():
			core.clean_cage(under[1])
			get_viewport().set_input_as_handled()


## Frames --report-ui waits before it reports: the picture tests take their picture 30 frames in (shots.py), so the
## rects describe the layout the picture shows, not the first frames' (where the sheet once reported 1540 px tall).
const REPORT_UI_FRAMES := 20


func _report_ui() -> void:
	var tallest := 0.0  # the sheet's tallest height while waiting, for the log: a layout that jumps shows up here
	for i in REPORT_UI_FRAMES:
		await get_tree().process_frame
		tallest = maxf(tallest, status_menu.panel_rect().size.y)
	print("ui status_panel_tallest %.1f" % tallest)
	# In pixels of the rendered picture: with --render-1080p the canvas is the picture; otherwise it is stretched.
	var r := status_menu.panel_rect()
	if get_window().content_scale_mode != Window.CONTENT_SCALE_MODE_VIEWPORT:
		r = get_viewport().get_final_transform() * r
	print("ui status_panel %.1f %.1f %.1f %.1f" % [r.position.x, r.position.y, r.size.x, r.size.y])
	var buttons := status_menu.button_rects()
	for button in buttons:
		var b: Rect2 = buttons[button]
		if get_window().content_scale_mode != Window.CONTENT_SCALE_MODE_VIEWPORT:
			b = get_viewport().get_final_transform() * b
		print("ui %s_button %.1f %.1f %.1f %.1f" % [button, b.position.x, b.position.y, b.size.x, b.size.y])
	var picture := get_viewport().get_texture()
	print("ui window %d %d picture %d %d" % [get_window().size.x, get_window().size.y, picture.get_width(),
			picture.get_height()])


func _report_lamps() -> void:
	for light in find_children("*", "OmniLight3D"):
		var at := camera.unproject_position(light.global_position)
		print("lamp %s %.1f %.1f" % [light.name, at.x, at.y])
		var ground: Vector3 = light.global_position * Vector3(1, 0, 1)
		var base := camera.unproject_position(ground)
		print("lamp_base %s %.1f %.1f" % [light.name, base.x, base.y])


func _build_fence() -> void:
	var wood := preload("res://art/materials/fence.tres")
	var post := BoxMesh.new()
	post.size = Vector3(0.18, 1.0, 0.18)
	post.material = wood
	var half := FIELD / 2.0
	var corners := [Vector3(-half.x, 0, -half.y), Vector3(half.x, 0, -half.y),
			Vector3(half.x, 0, half.y), Vector3(-half.x, 0, half.y)]
	for side in 4:
		var a: Vector3 = corners[side]
		var b: Vector3 = corners[(side + 1) % 4]
		var length := a.distance_to(b)
		var count := int(round(length / POST_SPACING))
		for i in count:
			var p := MeshInstance3D.new()
			p.mesh = post
			p.position = a.lerp(b, float(i) / count) + Vector3(0, 0.5, 0)
			$Fence.add_child(p)
		for height in [0.35, 0.75]:
			var rail := MeshInstance3D.new()
			var box := BoxMesh.new()
			box.size = Vector3(length, 0.1, 0.06)
			box.material = wood
			rail.mesh = box
			rail.position = (a + b) / 2.0 + Vector3(0, height, 0)
			rail.rotation.y = -atan2(b.z - a.z, b.x - a.x)
			$Fence.add_child(rail)
