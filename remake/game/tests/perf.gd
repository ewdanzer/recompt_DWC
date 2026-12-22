extends SceneTree
## Frame times of the farm without the game: 600 frames rendered at 1920x1080 (whatever size the window got), vsync
## off, after 60 to warm up.
## Prints the mean and the 99th percentile; exits 1 when the mean is above 16.6 ms (60 fps).
##     godot --path remake/game --resolution 1920x1080 -s res://tests/perf.gd -- --offline [--minute N]

const WARMUP := 60
const FRAMES := 600
const BUDGET_MS := 16.6


func _initialize() -> void:
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	root.content_scale_mode = Window.CONTENT_SCALE_MODE_VIEWPORT
	root.content_scale_aspect = Window.CONTENT_SCALE_ASPECT_KEEP
	root.content_scale_size = Vector2i(1920, 1080)
	var farm: Node = load("res://scenes/farm.tscn").instantiate()
	root.add_child(farm)
	var viewport := root.get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(viewport, true)
	for i in WARMUP:
		await process_frame
	var times: Array[float] = []
	var gpu := 0.0
	var last := Time.get_ticks_usec()
	for i in FRAMES:
		await process_frame
		var now := Time.get_ticks_usec()
		times.append((now - last) / 1000.0)
		last = now
		gpu += RenderingServer.viewport_get_measured_render_time_gpu(viewport)
	var sorted := times.duplicate()
	sorted.sort()
	var mean := 0.0
	for t in times:
		mean += t
	mean /= times.size()
	var p99: float = sorted[int(ceil(0.99 * sorted.size())) - 1]
	var size := Vector2(root.get_texture().get_width(), root.get_texture().get_height())  # what was rendered
	print("perf: %d frames at %dx%d on %s: mean %.2f ms, p99 %.2f ms, GPU %.2f ms" % [FRAMES, size.x, size.y,
			RenderingServer.get_video_adapter_name(), mean, p99, gpu / FRAMES])
	quit(0 if mean <= BUDGET_MS and size == Vector2(1920, 1080) else 1)
