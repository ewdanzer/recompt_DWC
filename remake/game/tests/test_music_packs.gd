extends RefCounted
## Packs of songs (remake/packs/README.md, "Música"): music/<ID>.ogg instead of the ROM's song, and the ROM's when the
## pack's cannot play. Each test has its own folder user://test_packs_music_<name>/.

const Packs := preload("res://tests/test_art_packs.gd")
const SoundTest := preload("res://tests/test_sound.gd")
## 0.3 s of a 440 Hz tone, made with ffmpeg for this test.
const TONE := """T2dnUwACAAAAAAAAAAAAAAAAAAAAABHawWQBHgF2b3JiaXMAAAAAAUAfAAAAAAAAsDYAAAAAAACZAU9nZ1MAAAAAAAAAAAAAAAAAAAEAAADSMj\
kZCzD///////////+1A3ZvcmJpcwYAAABmZm1wZWcBAAAAFgAAAGVuY29kZXI9TGF2YyBsaWJ2b3JiaXMBBXZvcmJpcxJCQ1YBAAABAAxSFCEl\
GVNKYwiVUlIpBR1jUFtHHWPUOUYhZBBTiEkZpXtPKpVYSsgRUlgpRR1TTFNJlVKWKUUdYxRTSCFT1jFloXMUS4ZJCSVsTa50FkvomWOWMUYdY8\
5aSp1j1jFFHWNSUkmhcxg6ZiVkFDpGxehifDA6laJCKL7H3lLpLYWKW4q91xpT6y2EGEtpwQhhc+211dxKasUYY4wxxsXiUyiC0JBVAAABAABA\
BAFCQ1YBAAoAAMJQDEVRgNCQVQBABgCAABRFcRTHcRxHkiTLAkJDVgEAQAAAAgAAKI7hKJIjSZJkWZZlWZameZaouaov+64u667t6roOhIasBA\
DIAAAYhiGH3knMkFOQSSYpVcw5CKH1DjnlFGTSUsaYYoxRzpBTDDEFMYbQKYUQ1E45pQwiCENInWTOIEs96OBi5zgQGrIiAIgCAACMQYwhxpBz\
DEoGIXKOScggRM45KZ2UTEoorbSWSQktldYi55yUTkompbQWUsuklNZCKwUAAAQ4AAAEWAiFhqwIAKIAABCDkFJIKcSUYk4xh5RSjinHkFLMOc\
WYcowx6CBUzDHIHIRIKcUYc0455iBkDCrmHIQMMgEAAAEOAAABFkKhISsCgDgBAIMkaZqlaaJoaZooeqaoqqIoqqrleabpmaaqeqKpqqaquq6p\
qq5seZ5peqaoqp4pqqqpqq5rqqrriqpqy6ar2rbpqrbsyrJuu7Ks256qyrapurJuqq5tu7Js664s27rkearqmabreqbpuqrr2rLqurLtmabriq\
or26bryrLryratyrKua6bpuqKr2q6purLtyq5tu7Ks+6br6rbqyrquyrLu27au+7KtC7vourauyq6uq7Ks67It67Zs20LJ81TVM03X9UzTdVXX\
tW3VdW1bM03XNV1XlkXVdWXVlXVddWVb90zTdU1XlWXTVWVZlWXddmVXl0XXtW1Vln1ddWVfl23d92VZ133TdXVblWXbV2VZ92Vd94VZt33dU1\
VbN11X103X1X1b131htm3fF11X11XZ1oVVlnXf1n1lmHWdMLqurqu27OuqLOu+ruvGMOu6MKy6bfyurQvDq+vGseu+rty+j2rbvvDqtjG8um4c\
u7Abv+37xrGpqm2brqvrpivrumzrvm/runGMrqvrqiz7uurKvm/ruvDrvi8Mo+vquirLurDasq/Lui4Mu64bw2rbwu7aunDMsi4Mt+8rx68LQ9\
W2heHVdaOr28ZvC8PSN3a+AACAAQcAgAATykChISsCgDgBAAYhCBVjECrGIIQQUgohpFQxBiFjDkrGHJQQSkkhlNIqxiBkjknIHJMQSmiplNBK\
KKWlUEpLoZTWUmotptRaDKG0FEpprZTSWmopttRSbBVjEDLnpGSOSSiltFZKaSlzTErGoKQOQiqlpNJKSa1lzknJoKPSOUippNJSSam1UEproZ\
TWSkqxpdJKba3FGkppLaTSWkmptdRSba21WiPGIGSMQcmck1JKSamU0lrmnJQOOiqZg5JKKamVklKsmJPSQSglg4xKSaW1kkoroZTWSkqxhVJa\
a63VmFJLNZSSWkmpxVBKa621GlMrNYVQUgultBZKaa21VmtqLbZQQmuhpBZLKjG1FmNtrcUYSmmtpBJbKanFFluNrbVYU0s1lpJibK3V2EotOd\
Zaa0ot1tJSjK21mFtMucVYaw0ltBZKaa2U0lpKrcXWWq2hlNZKKrGVklpsrdXYWow1lNJiKSm1kEpsrbVYW2w1ppZibLHVWFKLMcZYc0u11ZRa\
i621WEsrNcYYa2415VIAAMCAAwBAgAlloNCQlQBAFAAAYAxjjEFoFHLMOSmNUs45JyVzDkIIKWXOQQghpc45CKW01DkHoZSUQikppRRbKCWl1l\
osAACgwAEAIMAGTYnFAQoNWQkARAEAIMYoxRiExiClGIPQGKMUYxAqpRhzDkKlFGPOQcgYc85BKRljzkEnJYQQQimlhBBCKKWUAgAAChwAAAJs\
0JRYHKDQkBUBQBQAAGAMYgwxhiB0UjopEYRMSielkRJaCylllkqKJcbMWomtxNhICa2F1jJrJcbSYkatxFhiKgAA7MABAOzAQig0ZCUAkAcAQB\
ijFGPOOWcQYsw5CCE0CDHmHIQQKsaccw5CCBVjzjkHIYTOOecghBBC55xzEEIIoYMQQgillNJBCCGEUkrpIIQQQimldBBCCKGUUgoAACpwAAAI\
sFFkc4KRoEJDVgIAeQAAgDFKOSclpUYpxiCkFFujFGMQUmqtYgxCSq3FWDEGIaXWYuwgpNRajLV2EFJqLcZaQ0qtxVhrziGl1mKsNdfUWoy15t\
x7ai3GWnPOuQAA3AUHALADG0U2JxgJKjRkJQCQBwBAIKQUY4w5h5RijDHnnENKMcaYc84pxhhzzjnnFGOMOeecc4wx55xzzjnGmHPOOeecc845\
56CDkDnnnHPQQeicc845CCF0zjnnHIQQCgAAKnAAAAiwUWRzgpGgQkNWAgDhAACAMZRSSimllFJKqKOUUkoppZRSAiGllFJKKaWUUkoppZRSSi\
mllFJKKaWUUkoppZRSSimllFJKKaWUUkoppZRSSimllFJKKaWUUkoppZRSSimllFJKKaWUUkoppZRSSimllFJKKaWUUkoppZRSSimllFJKKaWU\
UkoppZRSSimVUkoppZRSSimllFJKKaUAIN8KBwD/BxtnWEk6KxwNLjRkJQAQDgAAGMMYhIw5JyWlhjEIpXROSkklNYxBKKVzElJKKYPQWmqlpN\
JSShmElGILIZWUWgqltFZrKam1lFIoKcUaS0qppdYy5ySkklpLrbaYOQelpNZaaq3FEEJKsbXWUmuxdVJSSa211lptLaSUWmstxtZibCWlllpr\
qcXWWkyptRZbSy3G1mJLrcXYYosxxhoLAOBucACASLBxhpWks8LR4EJDVgIAIQEABDJKOeecgxBCCCFSijHnoIMQQgghREox5pyDEEIIIYSMMe\
cghBBCCKGUkDHmHIQQQgghhFI65yCEUEoJpZRSSucchBBCCKWUUkoJIYQQQiillFJKKSGEEEoppZRSSiklhBBCKKWUUkoppYQQQiillFJKKaWU\
EEIopZRSSimllBJCCKGUUkoppZRSQgillFJKKaWUUkooIYRSSimllFJKCSWUUkoppZRSSikhlFJKKaWUUkoppQAAgAMHAIAAI+gko8oibDThwg\
MQAAAAAgACTACBAYKCUQgChBEIAAAAAAAIAPgAAEgKgIiIaOYMDhASFBYYGhweICIkAAAAAAAAAAAAAAAABE9nZ1MABGAJAAAAAAAAAAAAAAIA\
AADK1HV0CxIQEBEREBEREBQTnpiZdeUN7CsAAACiotKMjb8AppmZs5NXALAFAAAAAIhwCaKZmXXlFQAoAAAAAICwUgCmmZmzk1cA0AUAAAAAyO\
adAqaZmbOTVwBwBQAAAADoh5kAppmZs5NXAHABAAAAAP18BqaZmbOTVwBwJQAAAADoh5kEppmZs5NXANAlAAAAACjkHRKimZl15RUAKAEAAACA\
zIUEotBQ7MwrANgSAABAiKU1TXO3TAKGzZPgzlcLaADsHK7ev39w6aYO"""


func _tone() -> PackedByteArray:
	return Marshalls.base64_to_raw(TONE.replace("\n", ""))


## A pack `folder` with `songs`: ID -> the bytes of its file (null: no file).
func _pack(folder: String, songs: Dictionary) -> void:
	var dir := ArtPacks.packs_dir.path_join(folder)
	SoundTest.write(dir.path_join("pack.json"), JSON.stringify({"format": 1, "name": folder, "version": "1",
			"author": "Tests", "license": "CC0-1.0", "music": songs.keys()}).to_utf8_buffer())
	for id: String in songs:
		if songs[id] != null:
			SoundTest.write(dir.path_join("music").path_join(id + ".ogg"), songs[id])


func _cleaned(ok: bool) -> bool:
	ArtPacks.packs_dir = Packs.NO_PACKS
	return ok


func test_the_first_good_song_and_why_the_others_are_not() -> bool:
	Packs.new()._fresh("music_order")
	_pack("a", {"SEQ_N_01": "OggS not really".to_utf8_buffer(), "SEQ_N_03": null})
	_pack("b", {"SEQ_N_01": _tone(), "SEQ_N_04": PackedByteArray()})
	var packs := ArtPacks.new()
	packs.scan()
	var song := packs.music("SEQ_N_01")
	var ok: bool = packs.packs.size() == 2 and song is AudioStreamOggVorbis and song.loop \
			and absf(song.get_length() - 0.3) < 0.05
	ok = ok and packs.music("SEQ_N_03") == null and packs.music("SEQ_N_04") == null and packs.music("SEQ_N_05") == null
	ok = ok and packs.problems.size() == 3 and packs.problems[0].begins_with("a: SEQ_N_01: ")
	ok = ok and packs.from_packs("botamon").is_empty()
	return _cleaned(ok)


func test_the_game_plays_the_packs_song() -> bool:
	var dir: String = Packs.new()._fresh("music_game")
	var audio := SoundTest.make_audio(dir.path_join("cache"))
	var index: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(audio.path_join("index.json")))
	index["tracks"]["SEQ_N_01"] = index["tracks"]["A"]
	index["tracks"]["SEQ_N_04"] = index["tracks"]["B"]
	index["arenas"] = ["SEQ_N_01"]
	SoundTest.write(audio.path_join("index.json"), JSON.stringify(index).to_utf8_buffer())
	_pack("a", {"SEQ_N_01": _tone(), "SEQ_N_04": "broken".to_utf8_buffer()})
	var sound := SoundPlayer.new()
	sound.settings_path = dir.path_join("settings.cfg")
	(Engine.get_main_loop() as SceneTree).root.add_child(sound)
	sound.use_bank(AudioBank.open(audio))
	sound.arena_music(0)
	var ok := sound.music_stream() is AudioStreamOggVorbis and sound.playing_music() == "SEQ_N_01"
	var before := sound.music_stream()
	sound.packs_changed()  # nothing did
	ok = ok and sound.music_stream() == before
	ArtPacks.set_on("a", false)
	sound.packs_changed()
	ok = ok and sound.music_stream() is AudioStreamWAV and sound.playing_music() == "SEQ_N_01"
	ArtPacks.set_on("a", true)
	sound.packs_changed()
	ok = ok and sound.music_stream() is AudioStreamOggVorbis
	sound.music("SEQ_N_04")
	ok = ok and sound.music_stream() is AudioStreamWAV
	sound.free()
	Sound.load_settings()
	return _cleaned(ok)
