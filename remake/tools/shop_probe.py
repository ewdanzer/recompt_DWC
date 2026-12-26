#!/usr/bin/env python3
"""The original's shop (ov017) on the port against the remake's core (docs/desenho-remake-loja.md, "No port").

    python3 -I remake/tools/shop_probe.py --oracle build/dev/remake/shop_oracle --layer SHOP.JSON
                                          [--native N] [--rom R] [--save F]

From the slice save at the base (rank 0), on a copy of it in build/battle/shop: the records on sale; then, in the shop's
Training Goods, food is bought by touch: 5; then ▲ far past what fits; then once more with the stock full; then, the
funds written to 12 and the food to 50, ▲ past what the funds pay. After each, the funds and the food; and the farm's
clock must not have moved from the shop's opening to its end. The core (shop_oracle), on the layer read from the same
ROM, must have the same items on sale and give the same funds and food. Prints "shop: all checks passed" and exits 0;
1 on a difference, 77 without the ROM, the port, the save or the layer.
"""
import argparse
import json
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import battle_probe as bp  # noqa: E402

FUNDS, FOOD, ON_SALE = 0x4D4, 0x2C, 0x2FC  # in the tamer, *(state + 4) (docs/rom-facts.md, "Loja (ov017)")
SHOP_FRAME = 2000  # the base is still by now
DOOR, SHOP, GOODS = (219, 178, 100), (167, 162, 600), (60, 120, 200)
CARD, UP, OK, NOTICE = (130, 75, 120), (198, 49, 10), (85, 127, 200), (128, 94, 120)
ITEMS = os.path.join(bp.ROOT, "remake", "data", "remake", "items.json")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ("--oracle", "--layer"):
        p.add_argument(name, required=True)
    for name in ("--native", "--rom", "--save"):
        p.add_argument(name)
    args = p.parse_args()
    bp.need(args.layer, "the shop's layer (remake-extract)")
    g = bp.open_base(args, "shop")
    try:
        g.run(max(0, SHOP_FRAME - g.frame))
        tamer = g.u32(g.u32(bp.STATE) + 4)

        def now():
            return [g.u32(tamer + FUNDS), int.from_bytes(g.read(tamer + FOOD, 2), "little")]

        with open(ITEMS, encoding="utf-8") as f:
            items = json.load(f)["items"]
        on_sale = [i["id"] for i in items if g.u32(tamer + ON_SALE + 4 * i["record"])]
        start = now()
        g.tap(*DOOR)
        g.tap(*SHOP)
        g.tap(*GOODS)
        clock = g.u32(bp.MINUTES)

        def buy(presses):
            g.tap(*CARD)
            for _ in range(presses):
                g.tap(*UP)
            g.tap(*OK)
            return now()

        port = [buy(4), buy(70), buy(0)]
        g.tap(*NOTICE)  # the full stock's notice
        g.write(tamer + FUNDS, 12)
        g.write(tamer + FOOD, g.u32(tamer + FOOD) & 0xFFFF0000 | 50)  # the other half is the protein
        port.append(buy(10))
        clock_after = g.u32(bp.MINUTES)
    finally:
        g.close()

    def core(money, food, *wanted):
        out = subprocess.run([args.oracle, args.layer, str(money), str(food)] + [str(w) for w in wanted],
                             capture_output=True, text=True, check=True).stdout
        return json.loads(out)

    first, poor = core(*start, 5, 71, 1), core(12, 50, 11)
    failures = 0
    for what, a, b in (("on sale at the start", on_sale, first["on_sale"]),
                       ("5 bought", port[0], first["after"][0]), ("as many as fit", port[1], first["after"][1]),
                       ("with the stock full", port[2], first["after"][2]),
                       ("with 12 bits", port[3], poor["after"][0]),
                       ("the clock in the shop", clock_after, clock)):
        failures += a != b
        print(f"{'ok  ' if a == b else 'FAIL'} {what}: {a}" + ("" if a == b else f", expected {b}"))
    print("shop: all checks passed" if not failures else f"shop: {failures} check(s) failed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
