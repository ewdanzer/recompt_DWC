#!/usr/bin/env python3
"""The hunt of the original, read on the port (docs/plano-remake-caca.md, task 7).

    python3 -I remake/tools/hunt_probe.py fee|spawn|home|late|capture [--native N] [--rom R] [--save F] --out FILE.json

All start from the slice save at the base (battle_probe.open_base: continue_to_base.txt), open the Access Menu (the
door icon), Hunt, the gate on the globe and enter Dina Plains, the only gate open on that save.

fee: Dina Plains' fee written to 500 in the gate table (arm9:0x020C9B68 + 0x0C, u16) and the funds (state + 0x1574,
the tamer's +0x4D4) to 100: entering must be refused (no overlay 0) with the funds unchanged; then, in a second run,
with the funds at 600, entering must take 500.

spawn: five entries with a different --rtc (the draw's seed comes from the clock), each reading the wild Digimon the
gate created (ov000:0x021216A4: the struct at 0x02132424, +0x68 the total with the herds, +0x108 the records, 0x1D0
bytes each, species at +0x00) against the list remake-extract wrote for the gate, the season and the night now.

home: the clock (0x02112518), the days counter, the funds and the Digimon's counters (stage clock +0x194, waste counter
+0x198, satiety +0x08, hunger +0x178/+0x17C) at the base; then 1500 frames in the hunt, End Hunt (the square icon, End
Hunt, Yes) and the same numbers right after the base opens again: the minutes the hunt took and what the base did with
them. noon: the same from 13:00 (does the battle's quirk of ov019:0x02118340, which gives 22:00 - the minute left
once fought + left + kept passes 22:00 - left, hold for a hunt?). late: the same with the clock written to 20:00 before entering and the hunt left to run out at 22:00.

capture: in the hunt, every wild record's HP (+0x58) written to 0 and each wild Digimon on screen tapped with the hand
tool; on a capture, End Hunt and the new record on the farm (found by its species and max HP) against the wild one.

The output (JSON) and the screenshots stay in build/hunt/. Exits 77 without the ROM, dwc-native or the slice save.
"""
import argparse
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "remake", "tools"))
import battle_probe as bp  # noqa: E402

MINUTES, STATE = 0x02112518, 0x02103468
FUNDS = 0x1574           # state + 0x1574: the tamer's +0x4D4
DAYS = 0x1B98            # state + 0x1B98: the days counter
GATES, GATE_SIZE = 0x020C9B68, 0x24
SPAWN = 0x02132424       # ov000:0x021216A4's struct: +0x68 total, +0x108 the records
WILD_SIZE = 0x1D0
HUNT_OVERLAY, BASE_OVERLAY, END_SCREEN = 0, 18, 14  # 14: the farm's list after the hunt (Release, capacity, Return)
OUT = os.path.join(ROOT, "build", "hunt")
COUNTERS = {"satiety": 0x08, "stage_clock": 0x194, "since_waste": 0x198, "hunger_timer": 0x178, "hunger": 0x17C,
            "hp": 0x58, "max_hp": 0x60, "renown": 0x20, "nature": 0x18}


def enter_dina(g, wait=600):
    """From the base: the Access Menu, Hunt, the gate, enter. Returns whether the hunt (overlay 0) came."""
    if g.frame < 2000:
        g.run(2000 - g.frame)
    g.tap(219, 178, 100)  # the door icon
    g.tap(167, 130, 600)  # Hunt: the globe (overlay 12)
    g.tap(121, 21, 120)   # the gate icon: the globe turns it to the middle
    g.tap(128, 95, wait)  # enter
    return HUNT_OVERLAY in list(g.overlay())


def end_hunt(g):
    """The square icon, End Hunt, Yes (text 627), then until the base."""
    g.tap(220, 180, 60)
    g.tap(168, 162, 60)
    g.tap(86, 94, 60)
    return bp.until(g, END_SCREEN, 3000)


def back_to_base(g):
    """From the screen after the hunt: Return, until the base opens."""
    g.shot(os.path.join(OUT, "end_screen.png"))
    return bp.until(g, BASE_OVERLAY, 3000, tap=(195, 178))


def farm_records(g):
    lst = g.u32(bp.DIGIMON_LIST)
    count = g.u32(lst + 4) if lst else 0
    return count, g.u32(lst + 0x0C) if count else 0


def numbers(g):
    state = g.u32(STATE)
    count, record = farm_records(g)
    out = {"frame": g.frame, "minutes": g.u32(MINUTES), "days": g.u32(state + DAYS), "funds": g.u32(state + FUNDS),
           "digimon": count, "overlays": list(g.overlay())}
    if record:
        out["first"] = {k: g.u32(record + o) for k, o in COUNTERS.items()}
    return out


def open_game(args, name, options=()):
    return bp.open_base(args, name, options)


def run_fee(args):
    g = open_game(args, "hunt_fee")
    state = g.u32(STATE)
    word = g.u32(GATES + 0x0C)
    g.write(GATES + 0x0C, (word & 0xFFFF0000) | 500)
    g.write(state + FUNDS, 100)
    entered = enter_dina(g, 900)
    refused = {"entered": entered, "funds": g.u32(state + FUNDS), "overlays": list(g.overlay())}
    g.shot(os.path.join(OUT, "fee_refused.png"))
    g.close()
    g = open_game(args, "hunt_fee2")
    state = g.u32(STATE)
    word = g.u32(GATES + 0x0C)
    g.write(GATES + 0x0C, (word & 0xFFFF0000) | 500)
    g.write(state + FUNDS, 600)
    entered = enter_dina(g, 900)
    paid = {"entered": entered, "funds": g.u32(state + FUNDS)}
    g.close()
    ok = not refused["entered"] and refused["funds"] == 100 and paid["entered"] and paid["funds"] == 100
    return {"refused": refused, "paid": paid, "ok": ok}


def layer_list(minutes):
    """The list remake-extract wrote for Dina Plains now, from the extract test's output."""
    path = os.path.join(ROOT, "build", "dev", "remake", "extract-test", "a", "data", "hunt.json")
    gates = json.load(open(path))["gates"]
    day = minutes // 1440
    season = (day // 8) % 4
    minute = minutes % 1440
    # Dina Plains is dark from 11:30 to 19:00 (docs/desenho-remake-caca.md, probed)
    night = 690 <= minute < 1140
    return gates[0]["lists"]["night" if night else "day"][season], season, night


def run_spawn(args):
    names = {}
    path = os.path.join(ROOT, "build", "dev", "remake", "extract-test", "a", "data", "species.json")
    for s in json.load(open(path))["species"]:
        names[s["index"]] = s["id"]
    runs = []
    for second in range(5):
        g = open_game(args, f"hunt_spawn{second}", ["--rtc", f"2000-01-01T00:00:{10 + 7 * second:02d}"])
        entered = enter_dina(g)
        minutes = g.u32(MINUTES)
        total, base = g.u32(SPAWN + 0x68), g.u32(SPAWN + 0x108)
        species = [names.get(g.u32(base + WILD_SIZE * i) & 0xFFFF, "?") for i in range(min(total, 64))]
        lst, season, night = layer_list(minutes)
        allowed = {e["species"] for e in lst["entries"]}
        runs.append({"entered": entered, "minutes": minutes, "season": season, "night": night, "count": lst["count"],
                     "total": total, "species": species, "from_list": all(s in allowed for s in species),
                     "hp": [g.u32(base + WILD_SIZE * i + 0x58) for i in range(min(total, 64))]})
        g.close()
    ok = all(r["entered"] and r["total"] >= r["count"] and r["from_list"] for r in runs)
    return {"runs": runs, "ok": ok}


def run_home(args, late=False, start=None):
    g = open_game(args, "hunt_late" if late else "hunt_home" if start is None else "hunt_noon")
    g.run(2000 - g.frame)
    if late or start is not None:
        g.write(MINUTES, (g.u32(MINUTES) // 1440) * 1440 + (1200 if late else start))
        g.run(30)
    before = numbers(g)
    entered = enter_dina(g)
    start = numbers(g)
    if late:
        came = bp.until(g, END_SCREEN, 4000)
    else:
        g.run(1500)
        inside = numbers(g)
        came = end_hunt(g)
    end_screen = numbers(g)
    home = back_to_base(g)
    after = numbers(g)
    g.run(120)
    settled = numbers(g)
    g.shot(os.path.join(OUT, "late_home.png" if late else "home.png"))
    g.close()
    out = {"entered": entered, "came_home": came and home, "before": before, "hunt_start": start,
           "end_screen": end_screen, "after": after, "settled": settled}
    if not late:
        out["inside"] = inside
    out["ok"] = entered and came
    return out


def run_capture(args):
    g = open_game(args, "hunt_capture")
    entered = enter_dina(g)
    total, base = g.u32(SPAWN + 0x68), g.u32(SPAWN + 0x108)
    wild = [{"species": g.u32(base + WILD_SIZE * i) & 0xFFFF, "max_hp": g.u32(base + WILD_SIZE * i + 0x60)}
            for i in range(min(total, 64))]
    for i in range(min(total, 64)):
        g.write(base + WILD_SIZE * i + 0x58, 0)
    g.run(10)
    g.tap(36, 180, 30)  # the hand tool
    g.shot(os.path.join(OUT, "capture_hand.png"))
    # every 16 px of the field's lower part, a tap with the hand: one may land on a wild Digimon
    taps = 0
    count_before = farm_records(g)[0]
    for y in range(20, 170, 16):
        for x in range(8, 256, 16):
            g.tap(x, y, 8)
            taps += 1
    g.shot(os.path.join(OUT, "capture_after.png"))
    came = end_hunt(g)
    came = came and back_to_base(g)
    g.run(120)
    count, first = farm_records(g)
    found = []
    if count > count_before:
        ram = g.read(0x02000000, 0x400000)
        for w in wild:
            for a in range(0, len(ram) - 0x1D4, 4):
                if int.from_bytes(ram[a:a + 4], "little") == w["species"] and \
                        int.from_bytes(ram[a + 0x60:a + 0x64], "little") == w["max_hp"] and \
                        0x02000000 + a != base:
                    rec = 0x02000000 + a
                    found.append({"address": rec, **{k: g.u32(rec + o) for k, o in COUNTERS.items()}})
    g.close()
    return {"entered": entered, "taps": taps, "came_home": came, "digimon_before": count_before, "digimon": count,
            "wild": wild, "records": found[:8], "ok": count > count_before}


def main():
    p = argparse.ArgumentParser()
    p.add_argument("what", choices=["fee", "spawn", "home", "noon", "late", "capture"])
    p.add_argument("--native")
    p.add_argument("--rom")
    p.add_argument("--save")
    p.add_argument("--out", required=True)
    args = p.parse_args()
    os.makedirs(OUT, exist_ok=True)
    result = {"fee": run_fee, "spawn": run_spawn, "home": run_home, "capture": run_capture,
              "late": lambda a: run_home(a, late=True), "noon": lambda a: run_home(a, start=780)}[args.what](args)
    with open(args.out, "w") as f:
        json.dump(result, f, indent=1)
    print(f"{args.what}: {'ok' if result.get('ok') else 'NOT ok'}")
    return 0 if result.get("ok") else 1


if __name__ == "__main__":
    sys.exit(main())
