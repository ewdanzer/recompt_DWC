#!/usr/bin/env python3
"""The save end to end (docs/plano-remake-especies-save.md, task 8): Godot with a window, twice, from the title screen
(res://tests/save_acceptance.gd), with the save in a folder of this test's own.
  First run: no save, so no Continue and the focus on New game; A starts the game; the farm plays at 60 game minutes a
  second until the first day starts (the autosave), stands still, and the window is closed (which saves too).
  Second run: Continue shows "Dia 2"; A on it opens the farm as it was saved.
This script checks that, that the saved farm is the one the core alone has at that minute with no commands
(remake-care-replay), that Godot logged no error, and that the player's own user://save was left as it was.
    save_acceptance.py <godot> <project folder> <work folder> <remake-care-replay>
Exit 77 without a display.
"""
import json
import os
import pathlib
import shutil
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import shots  # noqa: E402
from shots import check  # noqa: E402


def player_save_dir():
    """Godot's user://save for this project (application/config/name "DWC Remake") on Linux."""
    data = os.environ.get("XDG_DATA_HOME") or str(pathlib.Path.home() / ".local" / "share")
    return pathlib.Path(data) / "godot" / "app_userdata" / "DWC Remake" / "save"


def listing(folder):
    """What a folder holds: (name, size, modification time) of each file; None when it does not exist."""
    if not folder.is_dir():
        return None
    return sorted((p.name, p.stat().st_size, p.stat().st_mtime_ns) for p in folder.iterdir())


def run(godot, project, work, save, which):
    """One run of save_acceptance.gd; its summary, or None (the reason checked)."""
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080",
           "-s", "res://tests/launch.gd", "--", "--script", "res://tests/save_acceptance.gd",
           "--render-1080p", "--save-dir", str(save), "--run", which, "--out", str(work)]
    log_path = work / f"{which}.log"
    with open(log_path, "w") as log:
        try:
            code = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, timeout=200).returncode
        except subprocess.TimeoutExpired:
            code = "timeout"
    output = log_path.read_text()
    check(code == 0, f"the {which} run ends normally ({code}; log in {log_path})")
    errors = [line for line in output.splitlines() if "ERROR" in line]
    check(not errors, f"the {which} run logged no error ({errors[:3]})")
    path = work / f"{which}.json"
    if not path.is_file():
        check(False, f"the {which} run wrote {path.name}")
        return None
    return json.loads(path.read_text())


def farm_of(text):
    try:
        return json.loads(text).get("farm")
    except (json.JSONDecodeError, AttributeError):
        return None


def main():
    godot, replay = sys.argv[1], sys.argv[4]
    # Absolute: Godot runs in the project folder (--path), where a relative save folder would land.
    project, work = pathlib.Path(sys.argv[2]).resolve(), pathlib.Path(sys.argv[3]).resolve()
    if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
        print("skipped: no display")
        return 77
    shutil.rmtree(work, ignore_errors=True)
    save = work / "save"
    save.mkdir(parents=True)
    player_before = listing(player_save_dir())

    first = run(godot, project, work, save, "first")
    if first is None:
        return 1
    check(not first.get("continue_visible") and first.get("focus") == "NewGame",
          f"without a save there is no Continue and New game has the focus ({first.get('focus')})")
    check(first.get("day_started") is True, "the farm reached the next day")
    autosave = farm_of(first.get("autosave", ""))
    snapshot = first.get("snapshot", {})
    check(autosave is not None and autosave["clock"]["minutes"] == snapshot.get("minutes"),
          f"the autosave holds the farm at the day's start ({autosave and autosave['clock']} vs {snapshot.get('minutes')})")
    check(farm_of(first.get("at_close", "")) == autosave, "closing the window saved the same farm")

    second = run(godot, project, work, save, "second")
    if second is None:
        return 1
    check(second.get("continue_visible") and "Dia 2" in second.get("continue_text", ""),
          f"Continue shows \"Dia 2\" ('{second.get('continue_text')}')")
    check(second.get("focus") == "Continue" and second.get("warning") == "",
          f"Continue has the focus and there is no warning ({second.get('focus')}, '{second.get('warning')}')")
    check(second.get("snapshot") == snapshot, "the farm starts as it was saved")

    minutes = snapshot.get("minutes", 0)
    r = subprocess.run([replay, "--until", str(minutes)], capture_output=True, text=True)
    check(r.returncode == 0, f"the core alone ran to minute {minutes} ({r.stderr.strip()})")
    if r.returncode == 0:
        alone = json.loads(r.stdout)
        d = snapshot.get("digimon", [{}])[0]
        saved = {"minutes": snapshot.get("minutes"), "days": snapshot.get("days"), "satiety": d.get("satiety"),
                 "food_on_floor": d.get("food_on_floor"), "eating": d.get("eating"), "waste": d.get("waste"),
                 "food": snapshot.get("stock", {}).get("food")}
        check(saved == alone, f"the saved farm is the core alone's ({saved} vs {alone})")
    check(listing(player_save_dir()) == player_before, f"the player's save folder was not touched ({player_save_dir()})")
    print(f"numbers: saved at minute {minutes} (day {minutes // 1440 + 1}), satiety "
          f"{snapshot.get('digimon', [{}])[0].get('satiety')}, food {snapshot.get('stock', {}).get('food')}")
    print("save: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


if __name__ == "__main__":
    sys.exit(main())
