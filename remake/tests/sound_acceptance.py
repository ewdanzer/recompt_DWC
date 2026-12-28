#!/usr/bin/env python3
"""The sound end to end (docs/plano-remake-som.md, task 7): Godot with a window on the ROM's own layers, with the sounds
extracted from the ROM into this test's folder (res://tests/sound_acceptance.tscn), and what each screen played: the
original's song (docs/rom-facts.md, "Som"), loud enough on the mixer, the blows of a battle, the volumes, the Options
screen's picture. No sound leaves the computer: the audio driver is Dummy. The player's save, settings and sounds must be
left as they were.
    sound_acceptance.py <godot> <project folder> <work folder>
Exit 77 without a display or the ROM.
"""
import json
import os
import pathlib
import shutil
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import shots  # noqa: E402
from shots import check, read_png  # noqa: E402
from save_acceptance import listing, player_save_dir  # noqa: E402

LOUD = 0.01


def main():
    godot = sys.argv[1]
    project, work = pathlib.Path(sys.argv[2]).resolve(), pathlib.Path(sys.argv[3]).resolve()
    if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
        print("skipped: no display")
        return 77
    player = player_save_dir().parent
    theirs = [player_save_dir(), player / "rom_cache" / "audio"]
    before = [listing(d) for d in theirs], (player / "settings.cfg").exists()
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080",
           "res://tests/sound_acceptance.tscn", "--", "--render-1080p", "--shots-dir", str(work)]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=200)
    if r.returncode == 77:
        print(r.stdout[-500:])
        return 77
    errors = [line for line in (r.stdout + r.stderr).splitlines() if "ERROR" in line]
    check(r.returncode == 0 and not errors, f"the run ends with no error ({r.returncode}, {errors[:3]})")
    path = work / "sound.json"
    check(path.exists(), "the run wrote sound.json")
    if path.exists():
        story(json.loads(path.read_text()), json.loads((work / "cache" / "audio" / "index.json").read_text()))
    if (work / "options.png").exists():
        w, h, *_ = read_png(work / "options.png")
        check((w, h) == (1920, 1080), f"the Options screen's picture ({w}x{h})")
    check(([listing(d) for d in theirs], (player / "settings.cfg").exists()) == before,
          "the player's save, settings and sounds were not touched")
    print("sound: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


def story(m, index):
    check(m["while_loading"] == ["loading", ""], f"silent while the sounds are extracted ({m['while_loading']})")
    check(m["ready"][0] == "", f"then they are ready ({m['ready'][1]} ms)")
    songs = {"title": "SEQ_N_01", "options": "SEQ_N_01", "farm": "SEQ_U_06", "shop": "SEQ_U_21", "matches": "SEQ_N_05",
             "battle": index["arenas"][int(m["field"])], "result": "SEQ_N_15" if m["won"] else "SEQ_N_14",
             "farm_again": "SEQ_U_06", "gates": "SEQ_N_03", "hunt": index["gates"]["gate_0"], "hunt_end": "SEQ_N_05"}
    for where, song in songs.items():
        got, level = m[where]
        check(got == song and level > LOUD, f"{where}: {got} at {level:.3f} (expected {song})")
    blows, level = m["blows"]
    moves = {s for m in index["moves"].values() for s in m.values()} - {"BATTLE_SE_066_5", "BATTLE_SE_067_2"}
    check(moves & set(blows) and level > 0.001, f"the blows sound ({blows}, {level:.4f})")
    check(m["muted"] is True, "the mute stops everything")
    check(m["music_off"][0] == "SEQ_N_01" and m["music_off"][1] < 1e-4, f"the music at 0 % is silent ({m['music_off']})")


if __name__ == "__main__":
    sys.exit(main())
