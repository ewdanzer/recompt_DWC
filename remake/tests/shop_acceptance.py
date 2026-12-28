#!/usr/bin/env python3
"""The shop and the hunt's items end to end (docs/plano-remake-loja.md, task 9): Godot with a window, from the title
screen (res://tests/shop_acceptance.gd), on the invented layers of the hunt's fixture, with the save in a folder of this
test's own. Twice over, in two folders, with the same result (the seed of the save):
  Continue; Start opens the shop; 2 food, 10 shots and 1 meat bought; the kit has the new shot and the meat; the
  gates; in the field a wild Digimon eats the meat put down for it (docs/plano-remake-itens-chao.md), is brought down with the shots alone and scanned; the hunt ends; the save has the money, the food, the shots
  left and the new Digimon. Then the save is opened again.
This script checks that, that Godot logged no error, and that the player's own user://save was left as it was.
    shop_acceptance.py <godot> <project folder> <work folder>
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

FOOD, SHOT, MEAT = 10, 37, 44  # the fixture's prices (hunt_layers.gd shop_layer: 10 + the record's index)


def one_pass(godot, project, work):
    """The two runs in `work`; what they did, or None."""
    shutil.rmtree(work, ignore_errors=True)
    save = work / "save"
    save.mkdir(parents=True)
    where = work.name
    first = battle_acceptance.run(godot, project, work, save, "first", "shop_acceptance")
    if first is None:
        return None
    check(first.get("layer_error") == "", f"{where}: the fixture's layers load ('{first.get('layer_error')}')")
    money = first.get("start", {}).get("money", -1)
    h = first.get("hunt", {})
    shop = h.get("shop", {})
    food, shot = shop.get("food", {}), shop.get("shot", {})
    check(shop.get("opened") is True and food.get("selected") == "food" and food.get("quantity") == 2,
          f"{where}: Start opens the shop on the food, right makes it 2 ({food})")
    check(shop.get("food_bought", {}).get("money") == f"{money - 2 * FOOD:.0f} bits",
          f"{where}: A buys them ({shop.get('food_bought')})")
    check(shot.get("tab") == "hunt" and shot.get("selected") == "stunshot_b" and shot.get("quantity") == 10,
          f"{where}: R1, down and right choose 10 shots ({shot})")
    left = money - 2 * FOOD - 10 * SHOT - MEAT
    meat = shop.get("meat_bought", {})
    check(meat.get("selected") == "normal_meat" and meat.get("money") == f"{left:.0f} bits",
          f"{where}: further down, one meat ({meat})")
    check(shop.get("closed") is True and shop.get("money") == left, f"{where}: B closes; {left:.0f} bits left ({shop})")
    check(shop.get("kit") == [["shot_a", 20], ["stunshot_b", 10], ["normal_meat", 11]],
          f"{where}: the new shot and the meat are in the kit")
    check(h.get("menu", {}).get("kit_text") == "Kit 3/5", f"{where}: the gates show it")
    c = h.get("capture", {})
    uses = c.get("uses", 0)
    check(c.get("meat") == 1 and c.get("eaten") is True, f"{where}: a wild one came to the meat and ate it ({c})")
    check(c.get("fights") == 0 and uses > 0 and c.get("downed", -1) >= 0 and c.get("card") == [c.get("downed")],
          f"{where}: a wild one down by the shots alone, and scanned ({c})")
    check(h.get("finished") is True, f"{where}: back on the farm")
    saved = h.get("saved", {})
    check(saved.get("version") == 15 and saved.get("money") == left and saved.get("food") == 52
          and saved.get("kit") == ["shot_a", "stunshot_b", "normal_meat"]
          and saved.get("items") == {k: v for k, v in {"memory_card_32": 1, "shot_a": 20, "normal_meat": 10,
                                                       "stunshot_b": 10 - uses}.items() if v},
          f"{where}: the save has the money, the food and the shots left ({saved})")
    check(len(saved.get("digimon", [])) == 2, f"{where}: and the new Digimon ({saved.get('digimon')})")
    second = battle_acceptance.run(godot, project, work, save, "second", "shop_acceptance")
    if second is None:
        return None
    check(second.get("start", {}).get("digimon") == saved.get("digimon")
          and second.get("start", {}).get("money") == left, f"{where}: opened again as saved ({second.get('start')})")
    # not the steps nor the minute: which frame the menus close on moves them by one from run to run
    saved.pop("minutes", None)
    return {"saved": saved, "downed": c.get("downed"), "uses": uses}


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
    print("shop: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


if __name__ == "__main__":
    sys.exit(main())
