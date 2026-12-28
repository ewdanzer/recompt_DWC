#!/usr/bin/env python3
"""The comfort end to end (docs/plano-remake-conforto.md, task 7): Godot with a window, three times, from the title screen
(res://tests/comfort_acceptance.gd), with the controller only and the saves and settings in a folder of this test's own:
the clock's speed and Skip, the options over the farm, a button changed and used, the title and a new game in the second
slot; then everything as it was left; then a save copied and deleted, and the language.
Checks that, that Godot logged no error, and that the player's own saves and settings were left as they were.
    comfort_acceptance.py <godot> <project folder> <work folder>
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


def player_files():
    settings = player_save_dir().parent / "settings.cfg"
    return listing(player_save_dir()), settings.read_bytes() if settings.is_file() else None


def main():
    godot = sys.argv[1]
    project, work = pathlib.Path(sys.argv[2]).resolve(), pathlib.Path(sys.argv[3]).resolve()
    if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
        print("skipped: no display")
        return 77
    before = player_files()
    shutil.rmtree(work, ignore_errors=True)
    save = work / "save"
    save.mkdir(parents=True)
    first = battle_acceptance.run(godot, project, work, save, "first", "comfort_acceptance")
    second = battle_acceptance.run(godot, project, work, save, "second", "comfort_acceptance") if first else None
    third = battle_acceptance.run(godot, project, work, save, "third", "comfort_acceptance") if second else None
    if first and second and third:
        story(first, second, save)
        care(third)
    check(player_files() == before, "the player's saves and settings were not touched")
    print("comfort: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


def story(m, again, save):
    check(m.get("first_dir") == str(save), f"the first new game is in the folder of always ({m.get('first_dir')})")
    check(m.get("speed") == [4, "4×"], f"right twice: 4x ({m.get('speed')})")
    check(m.get("held") == [0, "Parado"], f"down holds the clock ({m.get('held')})")
    kinds, minutes, told = m.get("skipped", [[], 0, ""])
    check(bool(kinds) and "" not in kinds and minutes > 0, f"Skip ran {minutes} minutes until {kinds} ({told!r})")
    check(m.get("options") == [True, True], f"B opens the options and the clock waits ({m.get('options')})")
    check(m.get("look") == ["Tamanho do texto: Maior", True, False], f"larger text, safe colours and no orders ({m.get('look')})")
    check(m.get("waiting") == "open_shop" and m.get("given") == ["L", "L3"], f"the shop on L3 ({m.get('given')})")
    check(m.get("old_button") is False and m.get("new_button") is True, "only the new button opens the shop")
    check(m.get("title") is True and "Continuar" in m.get("continue", ""), f"the title again ({m.get('continue')!r})")
    lines = m.get("slots", {}).get("lines", ["", "", ""])
    check("Digimon: 1" in lines[0] and "Vazio" in lines[1] and "Vazio" in lines[2], f"the three saves ({lines})")
    check(m.get("second_dir") == str(save / "slot_2"), f"the new game is in the second slot ({m.get('second_dir')})")
    check((save / "farm.json").is_file() and (save / "slot_2" / "farm.json").is_file(), "both are on the disk")
    check(again.get("settings") == [4, 2, True, False], f"opened again: the settings ({again.get('settings')})")
    check(again.get("dir") == str(save / "slot_2") and again.get("speed") == "4×" and again.get("new_button") is True,
          f"Continue opens the last saved, at 4x, the shop on L3 ({again})")


def care(m):
    copied, there = m.get("copied", [{}, False])
    check(m.get("before", {}).get("care") == ["Copiar", "Apagar"], f"what a slot can do ({m.get('before')})")
    check(there is True and "Digimon: 1" in copied.get("lines", ["", "", ""])[2], f"the copy in the third slot ({copied})")
    check(m.get("asked") is True, "deleting asks first")
    deleted, still = m.get("deleted", [{}, True])
    check(still is False and deleted.get("care") == ["Recuperar"], f"deleted, and it can be recovered ({deleted})")
    check(m.get("language") == ["Language: English", "New game"], f"the title in English ({m.get('language')})")


if __name__ == "__main__":
    sys.exit(main())
