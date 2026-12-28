#!/usr/bin/env python3
"""Training and evolution end to end (docs/plano-remake-ciclo-treino.md, task 12): Godot with a window, twice, from
the title screen (res://tests/growth_acceptance.gd), on the growth fixture's layers, with the save in a folder of this
test's own.
  First run: New game; the sheet opens with Y; Feed until full; Train opens the panel, and Accept trains on the Holy
  +7 Empty Lot until the guide shows the Holy path met (its minimum revealed, with a check mark); the night passes; in
  the morning the Botamon evolves into Tokomon, the farm says so, the sheet shows Tokomon and the Botamon's guide marks
  the path as walked; the window is closed (which saves).
  Second run: Continue opens the same farm, and the sheet and the guide show the same.
This script checks that, that Godot logged no error, and that the player's own user://save was left as it was.
    growth_acceptance.py <godot> <project folder> <work folder>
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
from save_acceptance import listing, player_save_dir  # noqa: E402


def run(godot, project, work, save, which):
    """One run of growth_acceptance.gd; its summary, or None (the reason checked)."""
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080",
           "-s", "res://tests/launch.gd", "--", "--script", "res://tests/growth_acceptance.gd",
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


def walked(cards):
    """The Botamon guide's Tokomon card: seen, named, drawn, marked walked, with the Holy minimum shown."""
    first = cards[0] if cards else {}
    return (first.get("name") == "Tokomon" and first.get("seen") is True and "percorrido" in first.get("chips", [])
            and first.get("lines", [""])[0].endswith(" / 20 ✓") and first.get("picture") == "sprite")


def main():
    godot = sys.argv[1]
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
    check(first.get("layer_error") == "", f"the fixture's layers load ('{first.get('layer_error')}')")
    start = first.get("start", {}).get("digimon", [{}])[0]
    check(start.get("species") == "botamon", f"the new game's Digimon is the Botamon ({start.get('species')})")
    check(first.get("sheet_opened") is True and first.get("sheet_before", {}).get("name") == "Botamon",
          f"Y opens the Botamon's sheet ({first.get('sheet_before', {}).get('name')})")
    check(first.get("meals", 0) >= 1, f"Feed fed it until full ({first.get('meals')} portions)")
    preview = first.get("training_preview", [])
    check(first.get("training_opened") is True and bool(preview) and preview[0].startswith("100 %: Sagrado +"),
          f"Train opens the panel with the preview ({preview[:1]})")
    results = first.get("results", [])
    check(1 <= first.get("sessions", 0) <= 10 and all(r.startswith("Resultado: Sagrado +") for r in results),
          f"Accept trained until the path was met ({first.get('sessions')} sessions: {results})")
    cards = first.get("guide_before_night", [])
    line = cards[0].get("lines", [""])[0] if cards else ""
    check(line.startswith("Sagrado: ") and line.endswith(" / 20 ✓") and cards[0].get("name") == "???",
          f"the guide shows the Holy path met, its target still unseen ('{line}')")
    check(first.get("focus_after_guide") == "Guide" and first.get("sheet_closed") is True,
          f"Back returns to the sheet's Guide button and B closes the sheet ({first.get('focus_after_guide')})")
    evolved = first.get("evolved", [])
    minutes = evolved[0].get("minutes", 0) if evolved else 0
    check(len(evolved) == 1 and evolved[0].get("from") == "botamon" and evolved[0].get("to") == "tokomon",
          f"the Botamon evolved into Tokomon ({evolved})")
    # The farm steps a frame's minutes at once (up to an hour at 600 a second) and tells the events after them, so
    # the minute read is the end of that step. Before the Botamon's deadline, only the morning check evolves it.
    deadline = start.get("deadline") or {}
    check(minutes // 1440 == 1 and minutes % 1440 >= 7 * 60 and deadline.get("day") == 3,
          f"in the next morning, before its deadline (day {minutes // 1440 + 1}, {minutes % 1440 // 60:02d}:"
          f"{minutes % 60:02d}; deadline day {deadline.get('day')})")
    check(first.get("notice") == "Botamon evoluiu para Tokomon!", f"the farm says so ('{first.get('notice')}')")
    check(first.get("sheet", {}).get("name") == "Tokomon", f"the sheet shows Tokomon ({first.get('sheet', {}).get('name')})")
    check(first.get("drawn_at_start") == "pack:growth_test:botamon" and first.get("drawn") == "pack:growth_test:tokomon",
          f"the farm draws the Botamon, then the Tokomon ({first.get('drawn_at_start')}, {first.get('drawn')})")
    check(walked(first.get("botamon_guide", [])), f"the Botamon's guide marks the path walked ({first.get('botamon_guide')})")

    second = run(godot, project, work, save, "second")
    if second is None:
        return 1
    check("Dia 2" in second.get("continue_text", ""), f"Continue shows \"Dia 2\" ('{second.get('continue_text')}')")
    check(second.get("start") == first.get("snapshot"), "Continue opens the farm as it was closed")
    check(second.get("sheet") == first.get("sheet"), f"the sheet shows the same ({second.get('sheet', {}).get('name')})")
    check(second.get("botamon_guide") == first.get("botamon_guide"), "the guide shows the same")
    check(listing(player_save_dir()) == player_before, f"the player's save folder was not touched ({player_save_dir()})")
    print(f"numbers: {first.get('sessions')} sessions to the Holy path, evolved at minute {minutes}")
    print("growth: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


if __name__ == "__main__":
    sys.exit(main())
