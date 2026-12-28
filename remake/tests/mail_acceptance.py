#!/usr/bin/env python3
"""The letters end to end (docs/plano-remake-cartas.md, task 6): Godot with a window, from the title screen
(res://tests/mail_acceptance.gd), on the invented layers of tests/mail_layers.gd, with the save in a folder of this
test's own. Twice over, in two folders, with the same result (the seed of the save):
  Continue; L1 opens the letters; the money found is taken, a Koromon sold, Ann's challenge fought and paid; the
  President's letter comes and opens by itself, and is kept when the team page is left. Then the save is opened again.
This script checks that, that Godot logged no error, and that the player's own user://save was left as it was.
    mail_acceptance.py <godot> <project folder> <work folder>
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

FOUND, SOLD, PRIZE = 10, 900, 300  # the fixture's amounts (mail_layers.gd, battle_layers.gd challenges)


def one_pass(godot, project, work):
    """The two runs in `work`; what they did, or None."""
    shutil.rmtree(work, ignore_errors=True)
    save = work / "save"
    save.mkdir(parents=True)
    where = work.name
    first = battle_acceptance.run(godot, project, work, save, "first", "mail_acceptance")
    if first is None:
        return None
    check(first.get("layer_error") == "", f"{where}: the fixture's layers load ('{first.get('layer_error')}')")
    money = first.get("start", {}).get("money", -1)
    m = first.get("hunt", {})
    opened = m.get("opened", {})
    check(m.get("button") == "Cartas (3)" and opened.get("visible") is True and len(opened.get("rows", [])) == 3
          and opened.get("accept") == "Receber", f"{where}: L1 opens the three letters ({m.get('button')}, {opened})")
    taken = m.get("money_taken", [-1, {}])
    check(taken[0] == money + FOUND, f"{where}: A and A take the money ({taken})")
    sold = m.get("sold", [-1, -1, {}])
    check(sold[0] == money + FOUND + SOLD and sold[1] == 1, f"{where}: A and A sell the second Koromon ({sold})")
    team = m.get("team", {})
    check(team.get("mail_closed") is True and team.get("visible") is True and team.get("title") == "Ann's Three"
          and team.get("team") == [0], f"{where}: the challenge opens its team page ({team})")
    after = m.get("after_battle", [-1, False])
    total = money + FOUND + SOLD + PRIZE
    check(m.get("battle") is True and after == [total, True], f"{where}: fought, won and paid ({after}, {total})")
    boss = m.get("president", {})
    check(boss.get("visible") is True and boss.get("sender") == "Boss" and boss.get("time") == "Espera a sua resposta",
          f"{where}: the President's letter opens by itself ({boss})")
    check(m.get("president_team") == [True, "Last Battle"] and m.get("kept") is True and m.get("opens_once") is True,
          f"{where}: B on its team page keeps the letter, which does not open again ({m.get('president_team')}, "
          f"{m.get('kept')}, {m.get('opens_once')})")
    saved = m.get("saved", {})
    check(saved.get("version") == 14 and saved.get("money") == total and saved.get("digimon") == ["koromon"]
          and saved.get("letters") == [173], f"{where}: the save has it all ({saved})")
    second = battle_acceptance.run(godot, project, work, save, "second", "mail_acceptance")
    if second is None:
        return None
    start = second.get("start", {})
    check(start.get("digimon") == ["koromon"] and start.get("money") == total
          and start.get("mail") == {"count": 1, "unread": 0}, f"{where}: opened again as saved ({start})")
    saved.pop("minutes", None)
    return {"saved": saved, "result": m.get("result")}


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
    print("mail: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


if __name__ == "__main__":
    sys.exit(main())
