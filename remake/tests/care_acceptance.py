#!/usr/bin/env python3
"""Basic care end to end (docs/plano-remake-cuidado.md, task 8): Godot with a window, the farm on the remake's core at
60 game minutes a second, from 08:40 to 09:00 of the next day. The run (res://tests/care_acceptance.gd) feeds at 09:00,
13:00 and 18:00 and cleans whenever there is waste, through the sheet with a simulated controller. This script checks:
  the farm Godot ends with is the one the core alone ends with on the same commands (remake-care-replay); "Day 2"
  showed; no dwc-native ran; Godot logged no error; Godot ran at 60 frames a second or more.
    care_acceptance.py <godot> <project folder> <work folder> <remake-care-replay>
Exit 77 without a display.
"""
import json
import os
import pathlib
import shutil
import subprocess
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import shots  # noqa: E402
from shots import check  # noqa: E402


def dwc_natives():
    """How many dwc-native processes run now (pgrep -x, exact name)."""
    r = subprocess.run(["pgrep", "-x", "dwc-native"], capture_output=True, text=True)
    return len(r.stdout.split())


def main():
    godot, project, work, replay = sys.argv[1], pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3]), sys.argv[4]
    if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
        print("skipped: no display")
        return 77
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    before = dwc_natives()
    most = before
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080",
           "-s", "res://tests/launch.gd", "--", "--script", "res://tests/care_acceptance.gd",
           "--render-1080p", "--care-dir", str(work)]
    with open(work / "godot.log", "w") as log:
        run = subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT, text=True)
        end = time.monotonic() + 240
        while run.poll() is None and time.monotonic() < end:
            most = max(most, dwc_natives())
            time.sleep(0.25)
        if run.poll() is None:
            run.kill()
            run.wait()
    output = (work / "godot.log").read_text()
    check(run.returncode == 0, f"the run ends normally ({run.returncode}; log in {work / 'godot.log'})")
    errors = [line for line in output.splitlines() if "ERROR" in line]
    check(not errors, f"Godot logged no error ({errors[:3]})")
    check(most == before, f"no dwc-native ran ({before} before, at most {most} during the run)")
    summary_path = work / "summary.json"
    if not summary_path.is_file():
        check(False, "the run wrote summary.json")
        return 1
    summary = json.loads(summary_path.read_text())
    check(summary.get("bridge_error") == "" and summary.get("bridge_snapshot_empty") is True,
          f"the bridge stayed off (error '{summary.get('bridge_error')}')")
    check(summary.get("day_banner") == "Day 2", f"\"Day 2\" showed ('{summary.get('day_banner')}')")
    fps = summary.get("fps", 0.0)
    check(fps >= 60.0, f"Godot ran at {fps:.1f} frames a second (at least 60)")

    final = summary.get("final", {})
    commands = summary.get("commands", [])
    feeds = [m for m, what in commands if what == "feed"]
    cleans = [m for m, what in commands if what == "clean"]
    check(len(feeds) == 3 and len(cleans) >= 2, f"the controller pressed Feed 3 times and Clean at least twice ({commands})")
    args = [replay, "--until", str(final.get("minutes", 0))] + [f"{m}:{what}" for m, what in commands]
    r = subprocess.run(args, capture_output=True, text=True)
    check(r.returncode == 0, f"the core alone ran the same commands ({r.stderr.strip()})")
    if r.returncode == 0:
        alone = json.loads(r.stdout)
        d = final.get("digimon", [{}])[0]
        godot_farm = {"minutes": final.get("minutes"), "days": final.get("days"), "satiety": d.get("satiety"),
                      "food_on_floor": d.get("food_on_floor"), "eating": d.get("eating"), "waste": d.get("waste"),
                      "food": final.get("stock", {}).get("food")}
        check(godot_farm == alone, f"FarmCore ends as the core alone ({godot_farm} vs {alone})")
    print(f"numbers: {len(commands)} commands ({len(feeds)} feed, {len(cleans)} clean) at minutes "
          f"{[m for m, _ in commands]}, Godot frames {summary.get('godot_frames')} in {summary.get('seconds', 0):.1f} s, "
          f"farm at the end {final.get('minutes')} min, satiety {final.get('digimon', [{}])[0].get('satiety')}, "
          f"food {final.get('stock', {}).get('food')}")
    print("care: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


if __name__ == "__main__":
    sys.exit(main())
