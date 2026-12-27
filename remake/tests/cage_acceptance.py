#!/usr/bin/env python3
"""The growing farm end to end (docs/plano-remake-fazenda.md, task 6): Godot with a window, from the title screen
(res://tests/cage_acceptance.gd), on the invented layers of tests/mail_layers.gd and tests/cage_layers.gd, with the save
in a folder of this test's own: a cage bought with no space for it, another stored and the new one put in its place, a
Digimon that catches its mate's sickness, the two set apart, and the save opened again.
Checks that, that Godot logged no error, and that the player's own user://save was left as it was.
    cage_acceptance.py <godot> <project folder> <work folder>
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


def main():
    godot = sys.argv[1]
    project, work = pathlib.Path(sys.argv[2]).resolve(), pathlib.Path(sys.argv[3]).resolve()
    if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
        print("skipped: no display")
        return 77
    player_before = listing(player_save_dir())
    shutil.rmtree(work, ignore_errors=True)
    save = work / "save"
    save.mkdir(parents=True)
    first = battle_acceptance.run(godot, project, work, save, "first", "cage_acceptance")
    second = battle_acceptance.run(godot, project, work, save, "second", "cage_acceptance") if first else None
    if first and second:
        story(first, second)
    check(listing(player_save_dir()) == player_before, f"the player's save folder was not touched ({player_save_dir()})")
    print("cages: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


def story(first, second):
    m = first.get("hunt", {})
    check(first.get("layer_error") == "", f"the fixture's layers load ('{first.get('layer_error')}')")
    tab, selected, told, money = m.get("bought", ["", "", "", 0])
    check(tab == "farm" and selected == "cage:beach" and "Sem espaço" in told and money == 9300,
          f"the shop sells the Beach, and it is stored ({m.get('bought')})")
    check("Empty Lot foi guardado" in m.get("stored", ""), f"the Empty Lot is stored ({m.get('stored')!r})")
    check(m.get("chosen") == "beach" and m.get("placed") == "Beach está na fazenda",
          f"the Beach takes its place ({m.get('chosen')}, {m.get('placed')!r})")
    check(m.get("closed") is True, "B closes the shop and the cages")
    check(m.get("beside", "").endswith("doente ao lado"), f"the sheet warns of the sick mate ({m.get('beside')!r})")
    caught, text = m.get("caught", [False, ""])
    check(caught and "adoeceu" in text, f"the mate's sickness is caught, and the farm says so ({text!r})")
    check(m.get("last") == "beach" and m.get("moved") == "Koromon agora mora em Beach", f"set apart ({m.get('moved')!r})")
    check(m.get("in_field") is True, "and it walks in its new cage")
    want = {"homes": ["waiting_room", "beach"], "cages": ["waiting_room", "playground", "mini_infirmary", "beach"],
            "money": 9300}
    for name, run in (("closed", first.get("snapshot", {})), ("opened again", second.get("start", {}))):
        check({k: run.get(k) for k in want} == want, f"{name}: the homes and the cages ({run})")


if __name__ == "__main__":
    sys.exit(main())
