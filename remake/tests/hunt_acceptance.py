#!/usr/bin/env python3
"""The hunt end to end (docs/plano-remake-caca.md, tasks 14 and 19): Godot with a window, from the title screen
(res://tests/hunt_acceptance.gd), on the invented layers of the battle and hunt fixtures, with the save in a folder of
this test's own. Twice over, in two folders, with the same result (the seed of the save and the recorded moves):
  First run: the new game's save, its Digimon a strong Koromon; Continue; the gates with the controller's Back, the
  Koromon as partner, Enter on the Meadow (A); in the field one wild Digimon fought (Skip, Continue), down, scanned
  and on the card; Start, Yes, Back; the farm has two Digimon, saved with the hunt's minutes (the fight's 10 among
  them) on the clock; the window is closed.
  Second run: Continue opens the same farm: the two Digimon and the clock.
This script checks that, that Godot logged no error, and that the player's own user://save was left as it was.
    hunt_acceptance.py <godot> <project folder> <work folder>
Exit 77 without a display.
"""
import os
import pathlib
import shutil
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import shots  # noqa: E402
from shots import check  # noqa: E402
from save_acceptance import listing, player_save_dir  # noqa: E402
import battle_acceptance  # noqa: E402

DAY_LIST = {"koromon", "tokomon", "pagumon"}  # the Meadow's spring day (remake/game/tests/hunt_layers.gd)


def one_pass(godot, project, work):
    """The two runs in `work`; what the capture did, or None."""
    shutil.rmtree(work, ignore_errors=True)
    save = work / "save"
    save.mkdir(parents=True)
    run = lambda which: battle_acceptance.run(godot, project, work, save, which, "hunt_acceptance",  # noqa: E731
                                                   ("--fixed-fps", "60"))  # one physics step a frame, however fast
    where = work.name
    first = run("first")
    if first is None:
        return None
    prepared = first.get("prepared", {})
    check(prepared.get("digimon") == ["koromon"] and prepared.get("minutes") == 520,
          f"{where}: the new game's save, one Koromon at 08:40 ({prepared})")
    check(first.get("layer_error") == "", f"{where}: the fixture's layers load ('{first.get('layer_error')}')")
    hunt = first.get("hunt", {})
    rows = hunt.get("menu", {}).get("rows", [])
    menu = hunt.get("menu", {})
    check(hunt.get("menu_opened") is True and len(rows) == 3 and rows[0].get("id") == "gate_0" and rows[0].get("open")
          and menu.get("enter_disabled") is False,
          f"{where}: Back opens the gates, the Meadow open and chosen ({[r.get('id') for r in rows]})")
    check(menu.get("partner_text") == "Parceiro: Koromon" and menu.get("partner_index") == 0,
          f"{where}: the Koromon is the partner ('{menu.get('partner_text')}')")
    check(hunt.get("scene_opened") is True and hunt.get("farm_hidden") is True,
          f"{where}: A enters the Meadow, the farm hidden and waiting ({hunt.get('refusal', '')})")
    check(hunt.get("money") == prepared.get("money"), f"{where}: the Meadow is free ({hunt.get('money')})")
    capture = hunt.get("capture", {})
    card = capture.get("card", [])
    result = capture.get("result", {})
    check(capture.get("fights") == 1 and capture.get("fought") == (card[0] if card else -2),
          f"{where}: one fight, with the one put on the card ({capture})")
    check(result.get("title") == "Vitória!" and result.get("note", "").startswith("Escaneie ")
          and result.get("replay") is False, f"{where}: the fight won, the result says to scan it ({result})")
    check(len(card) == 1 and capture.get("scanned") == card[0], f"{where}: it was scanned to the card ({capture})")
    check(hunt.get("menu_visible") is True and hunt.get("menu_text") == "Encerrar a caça?",
          f"{where}: Start asks to end the hunt ('{hunt.get('menu_text')}')")
    end = hunt.get("end", {})
    end_rows = end.get("rows", [])
    check(end.get("visible") is True and end.get("title") == "A caça terminou" and len(end_rows) == 1
          and end_rows[0].get("keep") is True and end.get("fits") is True and end.get("back_disabled") is False,
          f"{where}: Yes shows the end of the hunt, the one caught kept and fitting ({end})")
    caught = end_rows[0].get("name", "").lower() if end_rows else ""
    check(caught in DAY_LIST, f"{where}: it is one of the Meadow's ({caught})")
    check(hunt.get("finished") is True and hunt.get("camera_back") is True and hunt.get("paused_after") is False,
          f"{where}: Back goes home, the farm's camera and clock running again")
    saved = hunt.get("saved", {})
    check(saved.get("digimon") == ["koromon", caught], f"{where}: the farm saved with both ({saved.get('digimon')})")
    check(saved.get("minutes") == hunt.get("left_at", -1) + hunt.get("minutes_passed", -1),
          f"{where}: the clock moved by the hunt's minutes ({hunt.get('left_at')} + {hunt.get('minutes_passed')} = "
          f"{saved.get('minutes')})")
    snap = first.get("snapshot", {})
    check(snap.get("digimon") == ["koromon", caught], f"{where}: the farm has two Digimon ({snap.get('digimon')})")

    second = run("second")
    if second is None:
        return None
    start = second.get("start", {})
    check(start.get("digimon") == ["koromon", caught] and start.get("minutes") == snap.get("minutes"),
          f"{where}: Continue opens the same farm ({start}, saved at {snap.get('minutes')})")
    return {"caught": caught, "card": card, "steps": capture.get("steps"), "fights": capture.get("fights"),
            "wild": hunt.get("wild"), "minutes": hunt.get("minutes_passed")}


def main():
    godot = sys.argv[1]
    project, work = pathlib.Path(sys.argv[2]).resolve(), pathlib.Path(sys.argv[3]).resolve()
    if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
        print("skipped: no display")
        return 77
    player_before = listing(player_save_dir())
    a = one_pass(godot, project, work / "a")
    b = one_pass(godot, project, work / "b")
    check(a is not None and a == b, f"the two passes did the same ({a} and {b})")
    check(listing(player_save_dir()) == player_before, f"the player's save folder was not touched ({player_save_dir()})")
    print("hunt: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


if __name__ == "__main__":
    sys.exit(main())
