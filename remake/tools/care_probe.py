#!/usr/bin/env python3
"""Care at the base in the recompiled game: the experiments behind docs/rom-facts.md, "Cuidado na base".

Each experiment starts the slice save (a temporary copy: the game saves by itself at the end of each day) at the base,
with dwc-native --control (tools/player.py), and checks one documented fact.

    python3 -I remake/tools/care_probe.py --check [--native N] [--rom R] [--save S] [--only NAME]
    python3 -I remake/tools/care_probe.py --list

Exits 77 without the ROM, dwc-native or the save; 1 if a fact does not hold.
"""
import argparse
import os
import shutil
import struct
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from player import Game  # noqa: E402

SCENE, MINUTES, STATE, DIGIMON_LIST = 0x0210CEB0, 0x02112518, 0x02103468, 0x0211247C
BASE_FRAME = 1801  # the slice save at the base, with the first record loaded (continue_to_base.txt)
FOOD_TOOL, WASTE_TOOL = (65, 183), (118, 183)
FLOOR = (108, 108)  # an empty spot of the floor near the Digimon at the slice's start
# record offsets
SATIETY, DAY_TICKS, SINCE_MEAL, HUNGER_CLOCK, SINCE_WASTE, BITES = 0x08, 0x0C, 0x17C, 0x194, 0x198, 0x19C
HUNGER_PHASE = 0x178  # counts only while +0x17C is at 240; at 120 satiety drops 1 and it goes back to 0
WASTE_SLOTS, WASTE_SLOT_SIZE, WASTE_KIND = 41, 24, 0x23


class Base:
    """The slice save at the base, ready to play, on a temporary copy of the save."""

    def __init__(self, args):
        self.work = tempfile.mkdtemp(prefix="care-probe-")
        save = os.path.join(self.work, "slice.sav")
        shutil.copy(args.save, save)
        self.g = Game(save=save, rom=args.rom, native=args.native,
                      options=["--input", os.path.join(ROOT, "tests", "scenarios", "continue_to_base.txt")])
        self.g.run(BASE_FRAME)
        self.state = self.g.u32(STATE)

    def close(self):
        self.g.close()
        shutil.rmtree(self.work, ignore_errors=True)

    def record(self):
        lst = self.g.u32(DIGIMON_LIST)
        return self.g.u32(lst + 0x0C) if lst and self.g.u32(lst + 4) else 0

    def field(self, offset):
        return self.g.u32(self.record() + offset)

    def write(self, offset, value):
        self.g.write(self.record() + offset, value)

    def minutes(self):
        return self.g.u32(MINUTES)

    def scene(self):
        return self.g.u32(SCENE)

    def days(self):
        return self.g.u32(self.state + 0x1B98)

    def stock(self):
        return struct.unpack("<4H", self.g.read(self.state + 0x10CC, 8))

    def waste(self):
        table, out = self.g.u32(self.state + 0x9C), []
        raw = self.g.read(table, WASTE_SLOTS * WASTE_SLOT_SIZE)
        for i in range(WASTE_SLOTS):
            kind, x, y, _, active, species = struct.unpack_from("<6I", raw, i * WASTE_SLOT_SIZE)
            if active:
                out.append((kind, x >> 12, y >> 12, species))
        return out

    def run_until(self, done, limit, step=25):
        """Runs `step` frames at a time until done() or `limit` frames; returns done()."""
        end = self.g.frame + limit
        while not done() and self.g.frame < end:
            self.g.run(step)
        return done()

    def feed(self):
        self.g.tap(*FOOD_TOOL, wait=200)
        self.g.tap(*FLOOR, wait=4)

    def pass_calendar(self, limit=60):
        """The calendar (scene 15) waits for the player; returns the touches it took to leave it."""
        for i in range(limit):
            if self.scene() != 15:
                return i
            self.g.tap(128, 96, wait=40)
        return None


class Checks:
    def __init__(self):
        self.count, self.failed = 0, []

    def check(self, name, ok, detail):
        self.count += 1
        print(f"  {'ok ' if ok else 'BAD'} {name}: {detail}", flush=True)
        if not ok:
            self.failed.append(name)


def exp_counters(args, c):
    """+0x0C, +0x17C, +0x194 and +0x198 count played time: one every 2 game minutes (25 frames)."""
    b = Base(args)
    try:
        c.check("base", b.scene() == 3 and b.minutes() == 518, f"scene {b.scene()}, minute {b.minutes()}")
        before = {o: b.field(o) for o in (DAY_TICKS, SINCE_MEAL, HUNGER_CLOCK, SINCE_WASTE)}
        m0 = b.minutes()
        b.g.run(500)
        m1 = b.minutes()
        for o, v in before.items():
            d = b.field(o) - v
            c.check(f"+0x{o:03X} per 2 minutes", d in (19, 20) and m1 - m0 in (39, 40),
                    f"+{d} in {m1 - m0} minutes")
    finally:
        b.close()


def exp_day(args, c):
    """A whole day with no input: the first satiety drop, the first waste, 22:00 and the calendar, the night."""
    b = Base(args)
    try:
        sat0, clock0 = b.field(SATIETY), b.field(HUNGER_CLOCK)
        c.check("slice satiety and hunger clock", (sat0, clock0) == (4, 13), f"satiety {sat0}, +0x194 {clock0}")
        # waste: +0x198 counts from the last waste; the Digimon makes one some minutes after it reaches 180
        b.run_until(lambda: b.waste(), 7000)
        w, since = b.waste(), b.field(SINCE_WASTE)
        c.check("first waste", len(w) == 1 and w[0][0] == WASTE_KIND and w[0][3] == 14 and since <= 2
                and 840 <= b.minutes() <= 880, f"minute {b.minutes()}, {w}, +0x198 now {since}")
        # hunger: satiety -1 when +0x194 reaches 360
        b.run_until(lambda: b.field(SATIETY) != sat0, 6000)
        c.check("first satiety drop", b.field(SATIETY) == sat0 - 1 and b.field(HUNGER_CLOCK) == 360,
                f"satiety {b.field(SATIETY)} at minute {b.minutes()}, +0x194 {b.field(HUNGER_CLOCK)}")
        # 22:00: the day's ticks go back to 0, the calendar comes
        b.run_until(lambda: b.minutes() % 1440 >= 1320 or b.scene() == 15, 2000)
        clock_end = b.field(HUNGER_CLOCK)
        b.run_until(lambda: b.scene() == 15, 600)
        c.check("22:00", b.scene() == 15 and b.field(DAY_TICKS) == 0, f"scene {b.scene()}, +0x0C {b.field(DAY_TICKS)}")
        touches = b.pass_calendar()
        c.check("calendar passes with touches", touches is not None, f"{touches} touches, scene {b.scene()}")
        b.run_until(lambda: b.scene() == 3 and b.days() == 1, 1500)
        m = b.minutes()
        c.check("next day", b.days() == 1 and 1440 + 420 <= m <= 1440 + 430, f"days {b.days()}, minute {m}")
        # the night counts 540 on the hunger clock (one per minute of the night, not per 2)
        c.check("night on the hunger clock", b.field(HUNGER_CLOCK) - clock_end - (m - 1860) // 2 in range(539, 543),
                f"+0x194 {clock_end} at 22:00, {b.field(HUNGER_CLOCK)} at minute {m}")
        c.check("waste after the night", len(b.waste()) == 3, f"{len(b.waste())} waste at minute {m}")
        c.check("satiety 3 after this night (its floor)", b.field(SATIETY) == sat0 - 1, f"satiety {b.field(SATIETY)}")
        # later drops in a day: every 240 minutes
        drops = []
        for _ in range(2):
            now = b.field(SATIETY)
            b.run_until(lambda: b.field(SATIETY) != now, 6000)
            drops.append(b.minutes())
        c.check("drops every 240 minutes", drops == [1876, 2116], f"drops at minutes {drops}")
    finally:
        b.close()


def exp_feed(args, c):
    """One portion: the stock goes down at once; the Digimon eats it bite by bite, 4 points of satiety at most."""
    for start, expected in ((0, 4), (3, 6), (4, 6)):
        b = Base(args)
        try:
            b.write(SATIETY, start)
            b.g.run(60)
            food = b.stock()[0]
            b.feed()
            c.check(f"feed from {start}: stock", b.stock()[0] == food - 1, f"{food} -> {b.stock()[0]}")
            b.run_until(lambda: b.field(SINCE_MEAL) == 0, 600)  # eating starts: +0x17C back to 0
            started = b.minutes()
            b.run_until(lambda: b.field(SINCE_MEAL) != 0, 2500)  # eating ends
            took = b.minutes() - started
            per_point = took / max(1, expected - start)
            c.check(f"feed from {start}: satiety", b.field(SATIETY) == expected and 16 <= per_point <= 20,
                    f"{start} -> {b.field(SATIETY)} in {took} minutes")
            if start == 4:
                # hunger comes back 720 minutes after the end of a meal
                ended = b.minutes()
                b.run_until(lambda: b.field(SATIETY) != expected or b.minutes() >= 1320, 12000, step=50)
                c.check("first drop 720 minutes after a meal", b.minutes() - ended in range(718, 723),
                        f"meal ended at {ended}, satiety {b.field(SATIETY)} at {b.minutes()}")
        finally:
            b.close()


def exp_leftover(args, c):
    """A portion is 4 points: what the Digimon cannot eat stays on the floor and is eaten while satiety is below 6."""
    b = Base(args)
    try:
        b.g.run(60)
        b.feed()
        b.run_until(lambda: b.field(SINCE_MEAL) == 0, 600)
        b.run_until(lambda: b.field(SINCE_MEAL) != 0, 2500)
        c.check("portion stops at 6", b.field(SATIETY) == 6, f"satiety {b.field(SATIETY)} at {b.minutes()}")
        b.write(SATIETY, 3)
        b.run_until(lambda: b.field(SATIETY) == 5, 1500)
        c.check("leftover eaten later", b.field(SATIETY) == 5, f"satiety {b.field(SATIETY)} at {b.minutes()}")
        b.run_until(lambda: b.field(SINCE_MEAL) != 0, 1500)
        c.check("nothing left after it", b.field(SATIETY) == 5, f"satiety {b.field(SATIETY)} at {b.minutes()}")
    finally:
        b.close()


def exp_clean(args, c):
    """The waste tool, then a touch on the waste (the slot's coordinates), removes it."""
    b = Base(args)
    try:
        b.write(SINCE_WASTE, 200)
        b.run_until(lambda: b.waste(), 600)
        w = b.waste()
        c.check("waste after +0x198 >= 180", len(w) == 1, f"{w} at minute {b.minutes()}")
        if w:
            b.g.tap(*WASTE_TOOL, wait=60)
            b.g.tap(w[0][1], w[0][2], wait=90)
            c.check("clean", b.waste() == [], f"{b.waste()}")
    finally:
        b.close()


def exp_phase(args, c):
    """The hunger phase +0x178 times the drops: it counts only once +0x17C is at 240 (and keeps its value until then);
    at 120 satiety drops 1. The first bite of a meal puts both back to 0."""
    for since_meal, phase, ticks in ((240, 60, 60), (200, 110, 50)):
        b = Base(args)
        try:
            b.write(SINCE_MEAL, since_meal)
            b.write(HUNGER_PHASE, phase)
            start, sat = b.minutes(), b.field(SATIETY)
            b.run_until(lambda: b.field(SATIETY) != sat, 6000, step=6)
            took = b.minutes() - start
            c.check(f"drop with +0x17C {since_meal}, +0x178 {phase}",
                    b.field(SATIETY) == sat - 1 and abs(took - 2 * ticks) <= 3 and b.field(HUNGER_PHASE) <= 1,
                    f"after {took} minutes (expected {2 * ticks}), +0x178 now {b.field(HUNGER_PHASE)}")
        finally:
            b.close()
    b = Base(args)
    try:
        b.g.run(60)
        b.write(SINCE_MEAL, 240)
        b.write(HUNGER_PHASE, 40)
        b.write(SATIETY, 3)
        b.feed()
        b.run_until(lambda: b.field(SINCE_MEAL) == 0, 1500, step=6)
        c.check("the first bite resets the phase", b.field(SINCE_MEAL) == 0 and b.field(HUNGER_PHASE) == 0,
                f"minute {b.minutes()}, +0x17C {b.field(SINCE_MEAL)}, +0x178 {b.field(HUNGER_PHASE)}")
    finally:
        b.close()


def exp_night(args, c):
    """The night: +0x17C to 240, +0x178 + 540 (mod 120), and satiety loses the drops those 540 bring minus 2 (2 points
    with +0x178 below 60 at 22:00, 3 from 60 on), never below 3 (raised to 3 when lower)."""
    for satiety, phase, morning in ((6, 40, 4), (6, 55, 3), (1, 40, 3)):
        b = Base(args)
        try:
            b.g.write(MINUTES, 1300)
            b.write(SATIETY, satiety)
            b.write(SINCE_MEAL, 240)
            b.write(HUNGER_PHASE, phase)
            b.run_until(lambda: b.scene() == 15, 1000)
            evening = b.field(HUNGER_PHASE)
            b.pass_calendar()
            b.run_until(lambda: b.scene() == 3 and b.minutes() % 1440 >= 423, 2000, step=6)
            got = (b.field(SATIETY), b.field(SINCE_MEAL), b.field(HUNGER_PHASE))
            want = (morning, 240, (evening + 540) % 120)
            c.check(f"night from satiety {satiety}, +0x178 {evening} at 22:00", got == want,
                    f"morning satiety, +0x17C, +0x178 {got} (expected {want})")
        finally:
            b.close()


EXPERIMENTS = {"counters": exp_counters, "day": exp_day, "feed": exp_feed, "leftover": exp_leftover,
               "clean": exp_clean, "phase": exp_phase, "night": exp_night}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--check", action="store_true")
    p.add_argument("--list", action="store_true")
    p.add_argument("--only", choices=sorted(EXPERIMENTS))
    p.add_argument("--native", default=os.path.join(ROOT, "build", "dev", "dwc-native"))
    p.add_argument("--rom", default=os.path.join(ROOT, "rom", "YDIE.nds"))
    p.add_argument("--save", default=os.path.join(ROOT, "build", "dev", "remake", "slice.sav"))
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
        print(f"care facts: {len(c.failed)} of {c.count} failed: {', '.join(c.failed)}")
        return 1
    print(f"care facts: {c.count} checked")
    return 0


if __name__ == "__main__":
    sys.exit(main())
