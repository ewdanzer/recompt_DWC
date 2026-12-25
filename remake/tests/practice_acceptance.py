#!/usr/bin/env python3
"""The practice battle end to end (docs/plano-remake-treino.md, task 6): Godot with a window, from the title screen
(res://tests/practice_acceptance.gd), on the invented layers of the battle fixture, with the save in a folder of this
test's own. Twice over, in two folders, with the same result (the seed of the save):
  The new game's save, its Digimon made two Koromon (the first strong, the second weak); Continue; X opens the day's
  battles, the practice's row last; A on it opens its page with the first in Blue and the second in Red; Fight; A on
  Skip; "Blue wins!" with a line for each; Continue goes home; the save has a battle for each, a win for the first,
  and the same money.
This script checks that, that Godot logged no error, and that the player's own user://save was left as it was.
    practice_acceptance.py <godot> <project folder> <work folder>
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


def one_pass(godot, project, work):
    """The run in `work`; what it did, or None."""
    shutil.rmtree(work, ignore_errors=True)
    save = work / "save"
    save.mkdir(parents=True)
    where = work.name
    first = battle_acceptance.run(godot, project, work, save, "first", "practice_acceptance")
    if first is None:
        return None
    prepared = first.get("prepared", {})
    check(prepared.get("digimon") == ["koromon", "koromon"], f"{where}: the save edited to two Koromon ({prepared})")
    check(first.get("layer_error") == "", f"{where}: the fixture's layers load ('{first.get('layer_error')}')")
    p = first.get("practice", {})
    row = p.get("row", {})
    check(p.get("menu_opened") is True and row.get("id") == "practice"
          and row.get("text", "").startswith("Luta de treino · ") and row.get("refusal") == "",
          f"{where}: X opens the day's battles, the practice's row last ({row})")
    page = p.get("page", {})
    check(page.get("page") == "practice" and page.get("blue") == [0] and page.get("red") == [1]
          and page.get("fight_disabled") is False,
          f"{where}: A opens the practice's page, the first in Blue and the second in Red ({page})")
    check(p.get("scene_opened") is True and p.get("fighters") == 2 and p.get("farm_hidden") is True,
          f"{where}: Fight opens the battle of two, the farm hidden and waiting ({p.get('hint', '')})")
    screen = p.get("screen", {})
    lines = screen.get("lines", [])
    check(screen.get("visible") is True and screen.get("title") == "Azul venceu!" and len(lines) == 2
          and lines[0].startswith("Azul — ") and lines[1].startswith("Vermelho — ")
          and screen.get("money") == "" and screen.get("honors") == "",
          f"{where}: the result: Blue wins, a line for each team, no money or honors ({screen})")
    check(p.get("finished") is True and p.get("paused_after") is False,
          f"{where}: Continue goes home, the farm's clock running again")
    saved = first.get("saved", {})
    digimon = saved.get("digimon", [])
    check(len(digimon) == 2 and digimon[0].get("battles") == 1 and digimon[0].get("wins") == 1
          and digimon[1].get("battles") == 1 and digimon[1].get("wins") == 0,
          f"{where}: saved with a battle for each and the first's win ({digimon})")
    check(saved.get("money") == p.get("money") == prepared.get("money"),
          f"{where}: no fee and no prize ({prepared.get('money')} -> {saved.get('money')})")
    return {"saved": saved, "lines": lines, "title": screen.get("title")}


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
    print("practice: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


if __name__ == "__main__":
    sys.exit(main())
