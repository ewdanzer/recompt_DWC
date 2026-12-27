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
sys.path.insert(0, os.path.join(ROOT, "remake", "tests"))
from shots import read_png  # noqa: E402

SCENE, MINUTES, STATE, DIGIMON_LIST = 0x0210CEB0, 0x02112518, 0x02103468, 0x0211247C
BASE_FRAME = 1801  # the slice save at the base, with the first record loaded (continue_to_base.txt)
FOOD_TOOL, WASTE_TOOL = (65, 183), (118, 183)
FLOOR = (108, 108)  # an empty spot of the floor near the Digimon at the slice's start
# record offsets
SATIETY, DAY_TICKS, SINCE_MEAL, HUNGER_CLOCK, SINCE_WASTE, BITES = 0x08, 0x0C, 0x17C, 0x194, 0x198, 0x19C
HUNGER_PHASE = 0x178  # counts only while +0x17C is at 240; at 120 satiety drops 1 and it goes back to 0
WASTE_SLOTS, WASTE_SLOT_SIZE, WASTE_KIND = 41, 24, 0x23
# health (docs/rom-facts.md, "Saúde e estresse")
STRESS, BOND, FATIGUE, HP, MAX_HP = 0x1C, 0x20, 0x48, 0x58, 0x60
INJURED, SICK, NEAR_DEATH, UNTREATED, DYING = 0x13C, 0x140, 0x144, 0x188, 0x190
BANDAGE_TOOL, MEDICINE_TOOL = (144, 183), (171, 183)
# cages (docs/rom-facts.md, "Cercados e fazenda"): of the record, of the base's state, of a cage, of the object of those
# who live in it, and of a kind's entry
NATURE, CROWDED, ALONE, CRAMPED = 0x18, 0x1AC, 0x1B0, 0x1BC
CAGES, CAGE_SIZE, CAGE_OBJECT, EXCESS = 0x84, 0x08, 0x38, 0x410  # CAGE_SIZE: the second byte is its capacity
STAGE = 0x0C  # of the species entry
CAGE_KINDS, CAGE_KIND_SIZE, LIKES, FAMILIES = 0x020C92C0, 0x28, 0x14, 0x18  # FAMILIES: of the species entry
SPECIES_TABLE, SPECIES_SIZE = 0x020C1978, 0x84  # arm9: the species table (docs/rom-facts.md, "Registro da espécie")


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

    def species_entry(self):
        return SPECIES_TABLE + SPECIES_SIZE * self.field(0x00)

    def species_field(self, offset, size):
        word = self.g.u32(self.species_entry() + (offset & ~3))
        return (word >> (8 * (offset & 3))) & ((1 << (8 * size)) - 1)

    def write_species_field(self, offset, size, value):
        """Writes a byte, half-word or word of this Digimon's species entry, keeping the bytes around it."""
        address = self.species_entry() + (offset & ~3)
        shift, mask = 8 * (offset & 3), ((1 << (8 * size)) - 1) << (8 * (offset & 3))
        self.g.write(address, (self.g.u32(address) & ~mask & 0xFFFFFFFF) | ((value << shift) & mask))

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

    def find_digimon(self):
        """Where the slice's Botamon, the only dark thing on the floor, is on the touch screen; None unseen."""
        path = os.path.join(self.work, "look.png")
        self.g.shot(path)
        _, _, ch, rows = read_png(path)
        seen = [(x, y) for y in range(10, 150) for x in range(20, 175)
                if max(rows[192 + y][x * ch:x * ch + 3]) < 48]
        if not seen:
            return None
        return sorted(x for x, _ in seen)[len(seen) // 2], sorted(y for _, y in seen)[len(seen) // 2]

    def use(self, tool, stock, done, limit):
        """Takes a care item from the bar to the Digimon until done(), at most `limit` items; how many it took."""
        first = self.stock()[stock]
        for _ in range(12 * limit):
            if done() or first - self.stock()[stock] >= limit:
                break
            self.g.tap(*tool, wait=30)
            at = self.find_digimon()
            if at:
                self.g.tap(*at, wait=60)
        return first - self.stock()[stock]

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


def meal_end(b):
    """Waits for a meal to start (+0x17C back to 0) and to end; returns the minute it ended."""
    b.run_until(lambda: b.field(SINCE_MEAL) == 0, 1500, step=6)
    b.run_until(lambda: b.field(SINCE_MEAL) != 0, 2500, step=6)
    return b.minutes()


def exp_species_max_satiety(args, c):
    """The species entry's byte +0x1C is the most satiety its Digimon eats up to (6 for Botamon): one portion from
    satiety 2 stops at the written value, with food left on the floor."""
    for written, expected in ((None, 6), (4, 4)):
        b = Base(args)
        try:
            c.check("Botamon's +0x1C", b.species_field(0x1C, 1) == 6, f"{b.species_field(0x1C, 1)}")
            if written is not None:
                b.write_species_field(0x1C, 1, written)
            b.g.run(60)
            b.write(SATIETY, 2)
            b.feed()
            meal_end(b)
            c.check(f"+0x1C {written or 6}: a portion from 2 stops at {expected}", b.field(SATIETY) == expected,
                    f"satiety {b.field(SATIETY)} at minute {b.minutes()}")
        finally:
            b.close()


def exp_species_life(args, c):
    """The species entry's half-words +0x20 and +0x22 (360 and 420 for Botamon) are the range of the record's life
    +0x180 at birth (arm9:0x020618E8: +0x20 plus a draw below +0x22 - +0x20): 374 in the slice. They are not the
    hunger: with +0x20 at 200, the first drop after a meal still comes 720 minutes later."""
    for written in (None, 200):
        b = Base(args)
        try:
            low, high, life = b.species_field(0x20, 2), b.species_field(0x22, 2), b.field(0x180)
            c.check("Botamon's life range", (low, high) == (360, 420) and low <= life < high,
                    f"+0x20 {low}, +0x22 {high}, record +0x180 {life}")
            if written is not None:
                b.write_species_field(0x20, 2, written)
            b.g.run(60)
            b.feed()
            ended = meal_end(b)
            sat = b.field(SATIETY)
            b.run_until(lambda: b.field(SATIETY) != sat or b.minutes() >= 1318, 12000, step=12)
            took = b.minutes() - ended
            c.check(f"+0x20 {written or 360}: first drop still 720 minutes after the meal",
                    b.field(SATIETY) == sat - 1 and abs(took - 720) <= 3,
                    f"meal ended at {ended} with satiety {sat}; {b.field(SATIETY)} at {b.minutes()} ({took} minutes)")
        finally:
            b.close()


def exp_species_evolve(args, c):
    """The species entry's word +0x28 (1440 for Botamon) is when it evolves: with 30 written, the Botamon of the slice
    is a Koromon (species 21, stage 2) after the night. What it is compared with in the record was not seen."""
    b = Base(args)
    try:
        c.check("Botamon's +0x28", b.species_field(0x28, 4) == 1440, f"{b.species_field(0x28, 4)}")
        b.write_species_field(0x28, 4, 30)
        b.g.write(MINUTES, 1300)
        b.run_until(lambda: b.scene() == 15, 1000)
        b.pass_calendar()
        b.run_until(lambda: b.scene() == 3 and b.minutes() % 1440 >= 430, 3000, step=6)
        got = (b.field(0x00), b.species_field(0x0C, 4))
        c.check("+0x28 30: a Koromon after the night", got == (21, 2), f"species, stage {got}")
    finally:
        b.close()


def observe_day(args, write=None):
    """A played day from the base, then the night: (minute, satiety, +0x17C, +0x178, waste, stage, species) every 12
    frames while something changes, after writing `write` = (offset, size, value) in the species entry."""
    b = Base(args)
    trace = []
    try:
        if write:
            b.write_species_field(*write)
        def sample():
            row = (b.field(SATIETY), b.field(SINCE_MEAL), b.field(HUNGER_PHASE), len(b.waste()), b.field(0x00),
                   b.species_field(0x0C, 4))
            if not trace or trace[-1][1:] != row:
                trace.append((b.minutes(),) + row)
        while b.scene() == 3 and b.minutes() % 1440 < 1318:
            sample()
            b.g.run(12)
        b.run_until(lambda: b.scene() == 15, 1000)
        b.pass_calendar()
        b.run_until(lambda: b.scene() == 3 and b.minutes() % 1440 >= 430, 3000, step=6)
        sample()
        return trace
    finally:
        b.close()


def species_unknown(offset, size, value):
    def exp(args, c):
        control = observe_day(args)
        written = observe_day(args, (offset, size, value))
        same = control == written
        first = next((i for i, (a, w) in enumerate(zip(control, written)) if a != w), None)
        detail = "the same day" if same else f"differs from {control[first] if first is not None else control[-1]} " \
                                            f"-> {written[first] if first is not None else written[-1]}"
        c.check(f"+0x{offset:02X} = {value}", True, detail)
    exp.__doc__ = f"Explores the species entry's +0x{offset:02X}: a day with {value} written, against a day without."
    return exp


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


def exp_health(args, c):
    """Stress 100 makes it sick; untreated or with little HP it is near death; the bandage and the medicine cure."""
    b = Base(args)
    try:
        b.g.run(20)
        b.write(BOND, 50)
        b.write(FATIGUE, 70)
        b.write(STRESS, 100)
        b.g.run(60)
        c.check("sick at stress 100", b.field(SICK) == 1 and b.field(BOND) == 45,
                f"+0x140 {b.field(SICK)}, +0x20 {b.field(BOND)}, +0x1C {b.field(STRESS)}")
        b.write(INJURED, 1)
        b.write(UNTREATED, 1195)
        b.run_until(lambda: b.field(NEAR_DEATH) == 1, 1000)  # when it chooses its next action
        c.check("1200 ticks untreated: near death", b.field(NEAR_DEATH) == 1 and 1200 <= b.field(UNTREATED) <= 1220,
                f"+0x144 {b.field(NEAR_DEATH)}, +0x188 {b.field(UNTREATED)}, +0x190 {b.field(DYING)}")
        tries = b.use(BANDAGE_TOOL, 3, lambda: b.field(INJURED) == 0, 1)
        c.check("a bandage heals the injury and the fatigue", tries == 1 and b.field(FATIGUE) == 0,
                f"{tries} used, +0x48 {b.field(FATIGUE)}")
        b.run_until(lambda: b.field(NEAR_DEATH) == 0, 1000)
        c.check("treated, it leaves near death", b.field(NEAR_DEATH) == 0 and b.field(UNTREATED) < 1200,
                f"+0x144 {b.field(NEAR_DEATH)}, +0x188 {b.field(UNTREATED)}")
        tries = b.use(MEDICINE_TOOL, 2, lambda: b.field(SICK) == 0, 10)
        c.check("a medicine, sometimes after others, heals the sickness and the stress",
                0 < tries <= 10 and b.field(STRESS) <= 1, f"{tries} used, +0x1C {b.field(STRESS)}")
        b.write(HP, b.field(MAX_HP) // 10)
        b.run_until(lambda: b.field(NEAR_DEATH) == 1, 1000)
        c.check("a tenth of the HP is near death too", b.field(NEAR_DEATH) == 1, f"HP {b.field(HP)}/{b.field(MAX_HP)}")
        b.write(HP, 1)
        b.write(DYING, 1435)
        gone = b.run_until(lambda: b.record() == 0 or b.g.u32(b.g.u32(DIGIMON_LIST) + 4) == 0, 1500)
        c.check("past 1440 ticks near death it is gone", bool(gone), f"minute {b.minutes()}")
    finally:
        b.close()


def until_reset(b, offset, start, limit=2000):
    """Writes a cage counter near its end and plays until it goes back to 0; the stress and bond gained."""
    b.write(STRESS, 10)
    b.write(BOND, 10)
    b.write(offset, start)
    b.run_until(lambda: b.field(offset) < start, limit, step=5)
    return b.field(offset), b.field(STRESS) - 10, b.field(BOND) - 10


def exp_cages(args, c):
    """Who lives with whom (docs/rom-facts.md, "Cercados e fazenda"): overcrowding, cramped, alone, and a liked cage."""
    b = Base(args)
    try:
        cage = b.g.u32(b.state + CAGES)  # the first: the Waiting Room, with the slice's one Digimon
        living = b.g.u32(cage + CAGE_OBJECT)
        b.write(NATURE, 0)
        b.g.write(living + EXCESS, 2)
        at, stress, _ = until_reset(b, CROWDED, 176)
        c.check("2 more than fit: stress +2 past 180 ticks", at <= 5 and stress == 2, f"+0x1AC {at}, stress +{stress}")
        b.g.write(living + EXCESS, 0xFFFFFFF9)  # 1 - 8
        b.write(CROWDED, 50)
        b.g.run(100)
        c.check("with room the counter falls", b.field(CROWDED) < 50, f"+0x1AC {b.field(CROWDED)}")
        b.write(NATURE, 7)
        at, stress, _ = until_reset(b, ALONE, 176)
        c.check("a coward alone: stress +1 past 180 ticks", at <= 5 and stress >= 1, f"+0x1B0 {at}, stress +{stress}")
        b.write(NATURE, 0)
        size = b.g.u32(cage + CAGE_SIZE)
        stage = b.species_field(STAGE, 4)
        b.g.write(cage + CAGE_SIZE, (size & 0xFFFF00FF) | 0x0200)
        b.write_species_field(STAGE, 4, 5)
        at, stress, _ = until_reset(b, CRAMPED, 176)
        c.check("an Ultimate where only 2 fit: stress +1 past 180 ticks", at <= 5 and stress == 1,
                f"+0x1BC {at}, stress +{stress}")
        b.g.write(cage + CAGE_SIZE, size)
        b.write_species_field(STAGE, 4, stage)
        for kind in range(37):
            b.g.write(CAGE_KINDS + CAGE_KIND_SIZE * kind + LIKES, 0xFF)
        b.write_species_field(FAMILIES, 4, 0xFF)
        b.write(STRESS, 50)
        ticks = b.field(HUNGER_CLOCK)
        b.run_until(lambda: b.field(STRESS) < 50, 4000)
        c.check("a cage its family likes takes stress away", b.field(STRESS) < 50,
                f"stress {b.field(STRESS)} after {b.field(HUNGER_CLOCK) - ticks} ticks")
    finally:
        b.close()


EXPERIMENTS = {"health": exp_health, "cages": exp_cages,
               "counters": exp_counters, "day": exp_day, "feed": exp_feed, "leftover": exp_leftover,
               "clean": exp_clean, "phase": exp_phase, "night": exp_night,
               "species_max_satiety": exp_species_max_satiety, "species_life": exp_species_life,
               "species_evolve": exp_species_evolve}
# Exploration only (not run by --check): the species entry's fields with no known meaning yet.
EXPLORE = {"species_x24": species_unknown(0x24, 2, 2),
           "species_x26": species_unknown(0x26, 2, 2), "species_x28": species_unknown(0x28, 4, 30)}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--check", action="store_true")
    p.add_argument("--list", action="store_true")
    p.add_argument("--only", choices=sorted(EXPERIMENTS))
    p.add_argument("--explore", choices=sorted(EXPLORE))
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
    if args.explore:
        print(f"{args.explore}:", flush=True)
        EXPLORE[args.explore](args, c)
        return 0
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
