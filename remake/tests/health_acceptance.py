#!/usr/bin/env python3
"""Sickness and its cure end to end (docs/plano-remake-cuidado-completo.md, task 5): Godot with a window, from the title
screen (res://tests/health_acceptance.gd), on the invented layers of tests/mail_layers.gd, with the save in a folder of
this test's own: a hurt Koromon falls sick beside spoiled food and gets near death; the medicine is bought and used
until it works; the bandage, the petting and the cleaning; and the save opened again.
Checks that, that Godot logged no error, and that the player's own user://save was left as it was.
    health_acceptance.py <godot> <project folder> <work folder>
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
    first = battle_acceptance.run(godot, project, work, save, "first", "health_acceptance")
    second = battle_acceptance.run(godot, project, work, save, "second", "health_acceptance") if first else None
    if first and second:
        story(first, second)
    check(listing(player_save_dir()) == player_before, f"the player's save folder was not touched ({player_save_dir()})")
    print("health: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


def story(first, second):
    m = first.get("hunt", {})
    check(first.get("layer_error") == "", f"the fixture's layers load ('{first.get('layer_error')}')")
    text, stress = m.get("sick", ["", 0])
    check("adoeceu" in text and stress == 100, f"it falls sick at 100 of stress, and the farm says so ({text!r})")
    check("à beira da morte" in m.get("near_death", ""), f"left alone it is near death ({m.get('near_death')!r})")
    none = m.get("none_left", {})
    check(none.get("medicine") == ["Remédio (0)", "Acabaram os remédios: a loja vende", True]
          and none.get("bandage", [0, 0, 1])[2] is False, f"without medicine the panel says where to buy it ({none})")
    check(m.get("closed") is True, "B closes the panel and then the sheet")
    bought = m.get("bought", {})
    check(bought == {"selected": "medicine", "closed": True, "medicine": 10}, f"the shop sells ten ({bought})")
    check(m.get("bandage", {}).get("result") == "Funcionou!", f"the bandage works ({m.get('bandage')})")
    used, panel = m.get("medicine", [0, {}])
    check(1 <= used <= 10 and panel.get("result") == "Funcionou!"
          and panel.get("status", "").startswith("Saudável · Estresse 0 · Cansaço 0"),
          f"the medicine works at the try {used}, and it is well ({panel})")
    check(m.get("pet", {}).get("result") == "Koromon gostou", f"the petting ({m.get('pet')})")
    sheet = m.get("sheet", {})
    check(sheet.get("state") == "Saudável" and sheet.get("waste") == "0", f"the sheet, once clean ({sheet})")
    want = {"sick": False, "injured": False, "near_death": False, "stress": 0, "fatigue": 0, "rotten": False}
    for name, run in (("closed", first.get("snapshot", {})), ("opened again", second.get("start", {}))):
        check({k: run.get(k) for k in want} == want and run.get("stock", {}).get("medicine") == 10 - used
              and run.get("stock", {}).get("bandages") == 9, f"{name}: well, with the items spent ({run})")


if __name__ == "__main__":
    sys.exit(main())
