class_name RainSound
extends AudioStreamPlayer
## The sound of the rain, made here (the original has none): a child of what Weather.falling gives. It comes in and goes
## out with the scene it is in, since the farm stays in the tree, hidden, during a hunt or a battle.

const LOUD := 0.25  ## some 17 dB under the songs (invented: docs/desenho-remake-clima.md)
const FADE := 1.0  ## seconds from silent to LOUD
const RATE := 22050
const SECONDS := 2
const LEVEL := 0.1  ## the loop's mean level (RMS), before LOUD

static var _loop: AudioStreamWAV


func _init() -> void:
	bus = &"Effects"
	autoplay = true
	volume_linear = 0.0
	if _loop == null:
		_loop = _make()
	stream = _loop


func _process(delta: float) -> void:
	var parent := get_parent() as Node3D
	var heard := parent == null or parent.is_visible_in_tree()
	volume_linear = move_toward(volume_linear, LOUD if heard else 0.0, LOUD * delta / FADE)


## Noise without its lowest and highest parts, the same every time. The filters come round to the beginning already warm,
## so the end meets it without a click.
static func _make() -> AudioStreamWAV:
	var count := RATE * SECONDS
	var rng := RandomNumberGenerator.new()
	rng.seed = 1
	var noise := PackedFloat32Array()
	noise.resize(count)
	for i in count:
		noise[i] = rng.randf() * 2.0 - 1.0
	var high := 0.0
	var low := 0.0
	var sum := 0.0
	for i in range(-400, count):
		high += (noise[posmod(i, count)] - high) * 0.6
		low += (high - low) * 0.12
		if i >= 0:
			sum += (high - low) * (high - low)
	var gain := LEVEL / sqrt(sum / count) * 32767.0
	high = 0.0
	low = 0.0
	var data := PackedByteArray()
	data.resize(count * 2)
	for i in range(-400, count):
		high += (noise[posmod(i, count)] - high) * 0.6
		low += (high - low) * 0.12
		if i >= 0:
			data.encode_s16(i * 2, clampi(roundi((high - low) * gain), -32767, 32767))
	var out := AudioStreamWAV.new()
	out.format = AudioStreamWAV.FORMAT_16_BITS
	out.mix_rate = RATE
	out.data = data
	out.loop_mode = AudioStreamWAV.LOOP_FORWARD
	out.loop_end = count
	return out
