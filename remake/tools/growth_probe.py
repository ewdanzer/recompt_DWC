#!/usr/bin/env python3
"""Growth in the recompiled game: the experiments behind docs/rom-facts.md, "Evolução (ov018)" and "Treino (ov018)"
(with the HP and TP between battles and the infirmary).

Each experiment starts the slice save at the base (care_probe.Base: a temporary copy of the save, dwc-native
--control) and checks one documented fact. The expected values are the examples the design quotes
(docs/desenho-remake-ciclo-treino.md); tables of the game are never written here: extension_table compares the
running game with the base layer the player's remake-extract wrote (--base).

    python3 -I remake/tools/growth_probe.py --check [--native N] [--rom R] [--save S] [--base DIR] [--only NAME]
    python3 -I remake/tools/growth_probe.py --list

Exits 77 without the ROM, dwc-native or the save; 1 if a fact does not hold.
"""
import argparse
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import care_probe as cp  # noqa: E402
from care_probe import Base, Checks, MINUTES  # noqa: E402

ROOT = cp.ROOT
# record offsets (docs/rom-facts.md, "Evolução"): the 11 affinity counters start at +0x108 in the game's category
# order; Holy is category 8, Dark category 10
HOLY, DARK, HP, X48, STAGE_CLOCK, SINCE_WASTE = 0x128, 0x130, 0x58, 0x48, 0x194, 0x198
TP, HP_MAX, TP_MAX, CAGE, TICKS = 0x5C, 0x60, 0x64, 0x14, 0x1A4  # CAGE: the type of the cage the Digimon lives in
MINI_ICE, MINI_INFIRMARY = 35, 15
BOTAMON, KOROMON, TOKOMON, PAGUMON = 14, 21, 24, 26
RANK_STAGE_LIMIT, RANK_STRIDE = 0x020E324C, 0x24  # arm9: the most stage each of the 8 ranks allows
EXTENSION = 0x0212FEDC  # ov018: the deadline an extension sets, by the current stage (filled at run time)
MORNING = 450  # 07:30


def species(b):
    """The slice Digimon's species, or None once its record is gone."""
    record = b.record()
    return b.g.u32(record) if record else None


def to_the_morning(b):
    """From the base: 21:40, the night, the calendar; back at the base the next morning."""
    b.g.write(MINUTES, 1300)
    b.run_until(lambda: b.scene() == 15, 1000)
    b.pass_calendar()


def until_species_changes(b, limit, step=6):
    start = species(b)
    b.run_until(lambda: species(b) != start, limit, step=step)
    return species(b)


def exp_evolve_branch(args, c):
    """With the deadline at 30, the first of the Botamon's candidates whose requirements are met wins after the night:
    Holy 20 -> Tokomon (24), Dark 20 -> Pagumon (26), both -> Tokomon (table order), Holy 19 -> the default, Koromon."""
    cases = [({HOLY: 20}, TOKOMON), ({DARK: 20}, PAGUMON), ({HOLY: 20, DARK: 20}, TOKOMON), ({HOLY: 19}, KOROMON)]
    for writes, want in cases:
        b = Base(args)
        try:
            for offset, value in writes.items():
                b.write(offset, value)
            b.write_species_field(0x28, 4, 30)
            to_the_morning(b)
            got = until_species_changes(b, 3000)
            label = " and ".join(f"+0x{o:03X} {v}" for o, v in writes.items())
            c.check(f"{label}, deadline 30", got == want, f"species {got} (expected {want})")
        finally:
            b.close()


def exp_evolve_early(args, c):
    """Once a base entry the game looks for a candidate with requirements only: Holy 20 makes the Botamon a Tokomon the
    next morning, far from its deadline (1440). Without it, still a Botamon at 07:30."""
    for holy, want in ((20, TOKOMON), (0, BOTAMON)):
        b = Base(args)
        try:
            b.write(HOLY, holy)
            to_the_morning(b)
            b.run_until(lambda: species(b) != BOTAMON or b.minutes() % 1440 >= MORNING, 3000, step=6)
            got, minute = species(b), b.minutes() % 1440
            c.check(f"Holy {holy}, deadline as it is", got == want and minute <= MORNING,
                    f"species {got} at {minute // 60:02d}:{minute % 60:02d} (expected {want} by 07:30)")
        finally:
            b.close()


def exp_stage_clock(args, c):
    """The deadline is compared with the stage clock (+0x194): 1500 in the morning makes a Koromon at once; 1400 makes
    one when it passes 1440, 40 ticks (80 minutes) later."""
    for clock, limit in ((1500, 600), (1400, 3000)):
        b = Base(args)
        try:
            b.write(STAGE_CLOCK, clock)
            start = b.g.frame
            got = until_species_changes(b, limit)
            c.check(f"+0x194 {clock}", got == KOROMON, f"species {got} after {b.g.frame - start} frames")
        finally:
            b.close()


def exp_evolve_carry(args, c):
    """At the frame the species changes, the stage clock (+0x194) and the waste counter (+0x198) are back at 0."""
    b = Base(args)
    try:
        b.write(HOLY, 19)
        b.write_species_field(0x28, 4, 30)
        to_the_morning(b)
        got = until_species_changes(b, 3000, step=2)
        clocks = (b.field(STAGE_CLOCK), b.field(SINCE_WASTE))
        c.check("evolved", got == KOROMON, f"species {got}")
        c.check("+0x194 and +0x198 at 0", clocks == (0, 0), f"{clocks}")
    finally:
        b.close()


def exp_egg_rank(args, c):
    """With every rank's stage limit written as 1, the Botamon cannot become a Koromon: the morning after its deadline
    it leaves the farm (the game says "... is lost") and the farm has no record."""
    b = Base(args)
    try:
        for rank in range(8):
            b.g.write(RANK_STAGE_LIMIT + RANK_STRIDE * rank, 1)
        b.write_species_field(0x28, 4, 30)
        to_the_morning(b)
        start = b.g.frame
        gone = b.run_until(lambda: b.record() == 0, 1200)
        c.check("record gone", gone, f"after {b.g.frame - start} frames, minute {b.minutes() % 1440}")
    finally:
        b.close()


def exp_hp_regen(args, c):
    """HP (+0x58) comes back max / 100 every 22 played minutes (3 for the slice's 320), up to its maximum, and max / 30
    over the night (10); +0x48 stays."""
    b = Base(args)
    try:
        b.write(HP, 100)
        b.write(X48, 50)
        b.g.run(600)  # 48 minutes
        c.check("48 minutes of the day", b.field(HP) == 106, f"HP {b.field(HP)} (expected 106)")
        b.g.write(MINUTES, 1300)
        b.run_until(lambda: b.scene() == 15, 1000)
        evening = b.field(HP)
        b.pass_calendar()
        c.check("the night", b.field(HP) == evening + 10, f"HP {evening} -> {b.field(HP)}")
        c.check("+0x48 stays", b.field(X48) == 50, f"+0x48 {b.field(X48)}")
    finally:
        b.close()


def evening_to_morning(b):
    """21:40, the calendar (the night is counted when the base loads again), 07:10. Returns the record's (HP, TP) at
    the calendar."""
    b.g.write(MINUTES, 1300)
    b.run_until(lambda: b.scene() == 15, 1000)
    evening = (b.field(HP), b.field(TP))
    b.pass_calendar()
    b.run_until(lambda: b.minutes() % 1440 >= 430, 2000)
    return evening


def exp_hp_regen_high(args, c):
    """HP comes back max / 100 every 11 ticks of 2 minutes (ov018:0x0211CBD8) and max / 30 over the night: with max 3000
    and HP 100, 160 after 48 minutes (two steps of 30) and +100 over the night. The slice's 320 gives +3 a step, the 106
    of hp_regen."""
    b = Base(args)
    try:
        b.write(HP_MAX, 3000)
        b.write(HP, 100)
        b.g.run(600)  # 48 minutes
        c.check("48 minutes, max 3000", b.field(HP) == 160, f"HP {b.field(HP)} (expected 160)")
        evening = evening_to_morning(b)
        c.check("the night, max 3000", b.field(HP) == evening[0] + 100, f"HP {evening[0]} -> {b.field(HP)}")
    finally:
        b.close()


def exp_tp_regen(args, c):
    """TP does not come back during the day; the night fills it: max 200 and TP 0 stay 0 for 48 minutes and are 200
    the next morning."""
    b = Base(args)
    try:
        b.write(TP_MAX, 200)
        b.write(TP, 0)
        b.g.run(600)
        c.check("48 minutes", b.field(TP) == 0, f"TP {b.field(TP)} (expected 0)")
        evening = evening_to_morning(b)
        c.check("the night fills it", b.field(TP) == 200, f"TP {evening[1]} -> {b.field(TP)} (expected 200)")
    finally:
        b.close()


def exp_infirmary(args, c):
    """The cage is the record's +0x14 (a cage type), read when the base builds the Digimon (ov018:0x02118CB8), which
    also takes the cage's timed effects: the Mini Infirmary (15) has HP +8 every 2 ticks and +0x1C -1 every 6. With
    +0x14 written as 15 the Digimon wakes up in it; with max 3000, HP 100 and TP 0: 48 minutes give 12 x 8 + 2 x 30
    (256), TP stays 0, the night gives max / 30 plus 8 for about every 4 ticks of the night (~1100), and the Digimon
    is still there."""
    b = Base(args)
    try:
        b.write(HP_MAX, 3000)
        b.write(TP_MAX, 200)
        b.write(CAGE, MINI_INFIRMARY)
        evening_to_morning(b)
        c.check("in the infirmary in the morning", b.field(CAGE) == MINI_INFIRMARY, f"+0x14 {b.field(CAGE)}")
        b.write(HP, 100)
        b.write(TP, 0)
        b.g.run(600)
        c.check("48 minutes", (b.field(HP), b.field(TP)) == (256, 0),
                f"HP {b.field(HP)}, TP {b.field(TP)} (expected 256, 0)")
        evening = evening_to_morning(b)
        gain = b.field(HP) - evening[0] - 3000 // 30
        c.check("the night", gain % 8 == 0 and 1080 <= gain <= 1110 and b.field(TP) == 200,
                f"HP {evening[0]} -> {b.field(HP)} (+100 and 8 x {gain / 8:g}), TP {b.field(TP)}")
        c.check("still there", b.field(CAGE) == MINI_INFIRMARY, f"+0x14 {b.field(CAGE)}")
    finally:
        b.close()


def exp_extension_table(args, c):
    """The extension deadlines of the running game (ov018:0x0212FEDC, stages 0..6; the 8th word starts another table)
    are the base layer's extension_by_stage."""
    b = Base(args)
    try:
        running = [b.g.u32(EXTENSION + 4 * i) for i in range(7)]
    finally:
        b.close()
    rules = os.path.join(args.base, "data", "rules.json") if args.base else None
    if not rules or not os.path.exists(rules):
        print(f"  (no base layer: extension by stage {running})")
        return
    with open(rules, encoding="utf-8") as f:
        extracted = json.load(f)["extension_by_stage"]
    c.check("stages 0..6", extracted == running, f"extracted {extracted}, running {running}")


EXPERIMENTS = {"evolve_branch": exp_evolve_branch, "evolve_early": exp_evolve_early, "stage_clock": exp_stage_clock,
               "evolve_carry": exp_evolve_carry, "egg_rank": exp_egg_rank, "hp_regen": exp_hp_regen,
               "hp_regen_high": exp_hp_regen_high, "tp_regen": exp_tp_regen, "infirmary": exp_infirmary,
               "extension_table": exp_extension_table}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--check", action="store_true")
    p.add_argument("--list", action="store_true")
    p.add_argument("--only", choices=sorted(EXPERIMENTS))
    p.add_argument("--native", default=os.path.join(ROOT, "build", "dev", "dwc-native"))
    p.add_argument("--rom", default=os.path.join(ROOT, "rom", "YDIE.nds"))
    p.add_argument("--save", default=os.path.join(ROOT, "build", "dev", "remake", "slice.sav"))
    p.add_argument("--base", help="the extracted remake layer (remake-extract's output directory)")
    args = p.parse_args()
    if args.list:
        for name, fn in EXPERIMENTS.items():
            print(f"{name}: {fn.__doc__}")
        return 0
    for path in (args.native, args.rom, args.save):
        if not os.path.exists(path):
            print(f"skipped: {path} not found")
            return 77
    c = Checks()
    for name, fn in EXPERIMENTS.items():
        if args.only and name != args.only:
            continue
        print(f"{name}:", flush=True)
        fn(args, c)
    if c.failed:
        print(f"growth facts: {len(c.failed)} of {c.count} failed: {', '.join(c.failed)}")
        return 1
    print(f"growth facts: {c.count} checked")
    return 0


if __name__ == "__main__":
    sys.exit(main())
