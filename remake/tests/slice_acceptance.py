#!/usr/bin/env python3
"""The vertical slice end to end (docs/plano-remake-hd2d.md, Task 15): Godot with a window, the farm following the
recompiled game through the bridge at 16x from 08:50 to 21:30 of the game's clock. The run (res://tests/acceptance.gd)
takes pictures at 12:00, 18:00 and 21:00, opens the Digimon's sheet at 12:00 with a simulated controller button, and
logs every applied snapshot with the sheet as shown (log.jsonl). This script checks:
  the pictures are 1920x1080; their mean luminance goes 12:00 > 18:00 > 21:00; the sheet shows the snapshot of the
  same frame; Godot ran at 60 frames a second or more; Godot logged no error.
    slice_acceptance.py <godot> <project folder> <work folder>
Exit 77 without a display, a ROM, dwc-native or the slice save.
"""
import json
import os
import pathlib
import shutil
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import shots  # noqa: E402
from shots import check, luminance, read_png  # noqa: E402

STAGES = ["Digitama", "Baby I", "Baby II", "Rookie", "Champion", "Ultimate", "Mega"]


def expected_sheet(line):
    """What the sheet must show for the snapshot of a log line (the same rules as StatusMenu, in English or
    Portuguese: the run fixes the language to English)."""
    d = line["digimon"]
    name = d["name"][:1].upper() + d["name"][1:].lower()
    state = ("Near death" if d["near_death"] else "Sick" if d["sick"] else "Injured" if d["injured"] else "Healthy")
    minute = line["minute_of_day"] % 1440
    return {"name": name, "stage": STAGES[d["stage"]], "hp": f"{d['hp']} / {d['max_hp']}",
            "tp": f"{d['tp']} / {d['max_tp']}", "satiety": str(d["satiety"]), "attack": str(d["attack"]),
            "defense": str(d["defense"]), "wisdom": str(d["wisdom"]), "speed": str(d["speed"]), "state": state,
            "waste": str(d["waste"]) if "waste" in d else "\u2014",  # the recompiled game's snapshot has no waste
            "clock": f"Day {line['minutes'] // 1440 + 1}, {minute // 60:02d}:{minute % 60:02d}"}


def main():
    godot, project, work = sys.argv[1], pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3])
    if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
        print("skipped: no display")
        return 77
    repo = project.resolve().parents[1]
    needed = {"DWC_NATIVE": "build/dev/dwc-native", "DWC_ROM": "rom/YDIE.nds", "DWC_SLICE_SAVE": "build/dev/remake/slice.sav"}
    for env, default in needed.items():
        path = os.environ.get(env) or str(repo / default)
        if not os.path.isfile(path):
            print(f"skipped: no {path}")
            return 77
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080",
           "-s", "res://tests/launch.gd", "--", "--script", "res://tests/acceptance.gd",
           "--render-1080p", "--acceptance-dir", str(work)]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    (work / "godot.log").write_text(r.stdout + r.stderr)
    check(r.returncode == 0, f"the run ends normally ({r.returncode}; log in {work / 'godot.log'})")
    errors = [line for line in (r.stdout + r.stderr).splitlines() if "ERROR" in line]
    check(not errors, f"Godot logged no error ({errors[:3]})")
    summary_path = work / "summary.json"
    if not summary_path.is_file():
        check(False, "the run wrote summary.json")
        return 1
    summary = json.loads(summary_path.read_text())

    pictures = {}
    for hhmm in ("1200", "1800", "2100"):
        path = work / f"shot_{hhmm}.png"
        if path.is_file():
            pictures[hhmm] = read_png(path)
        check(path.is_file() and pictures[hhmm][:2] == (1920, 1080),
              f"the {hhmm[:2]}:{hhmm[2:]} picture is 1920x1080 ({pictures[hhmm][:2] if path.is_file() else 'missing'})")
    if len(pictures) == 3:
        lum = {k: luminance(p) for k, p in pictures.items()}
        check(lum["1200"] > lum["1800"] > lum["2100"],
              "mean luminance 12:00 > 18:00 > 21:00 (" + ", ".join(f"{k}: {v:.1f}" for k, v in lum.items()) + ")")

    lines = [json.loads(x) for x in (work / "log.jsonl").read_text().splitlines() if x.strip()]
    shown = [x for x in lines if x.get("sheet") and x.get("digimon")]
    check(summary.get("sheet_opened_by_controller") is True,
          f"the controller's button opened the sheet at {summary.get('sheet_opened_minute')}")
    wrong = [x for x in shown if x["sheet"] != expected_sheet(x)]
    check(bool(shown) and not wrong,
          f"the sheet shows the snapshot of the same frame ({len(shown)} frames with the sheet open, {len(wrong)} wrong"
          + (f": {wrong[0]['sheet']} vs {expected_sheet(wrong[0])}" if wrong else "") + ")")
    last = lines[-1] if lines else {}
    check(last.get("minute_of_day", 0) >= 1290, f"the game reached 21:30 ({last.get('minute_of_day')})")
    fps = summary.get("fps", 0.0)
    check(fps >= 60.0, f"Godot ran at {fps:.1f} frames a second (at least 60)")
    first = next((x for x in lines if x.get("scene") == 3), lines[0] if lines else {})  # the farm is up
    print(f"numbers: on the farm, game frames {first.get('frame')} to {last.get('frame')} "
          f"({last.get('frame', 0) - first.get('frame', 0)}), minutes {first.get('minute_of_day')} to "
          f"{last.get('minute_of_day')}, Godot frames {summary.get('godot_frames')} in {summary.get('seconds', 0):.1f} s, "
          f"{len(lines)} snapshots applied")
    print("slice: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


if __name__ == "__main__":
    sys.exit(main())
