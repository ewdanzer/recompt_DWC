#!/usr/bin/env python3
"""The battle of the original, read from the melonDS reference (ydie-capture --gdb-port) and from the port.

    python3 -I remake/tools/battle_probe.py hits [--capture C] [--rom R] [--input S ...] [--save F] [--writes W.json]
                                                 [--rtc T] [--frames N] [--port P] [--out FILE.jsonl]
    python3 -I remake/tools/battle_probe.py hits --suite [--capture C] [--rom R] [--rtc T]
    python3 -I remake/tools/battle_probe.py check --out FILE.jsonl
    python3 -I remake/tools/battle_probe.py moves [--rom R] --out FILE.jsonl
    python3 -I remake/tools/battle_probe.py menu [--native N] [--rom R] [--save F] [--species S] [--team 1|3]
                                                 [--record SCRIPT] [--shot F.png] --out FILE.json
    python3 -I remake/tools/battle_probe.py rewards [--native N] [--rom R] [--save F] [--species S] --out FILE.json
    python3 -I remake/tools/battle_probe.py levels|timeup|clock|anims [--native N] [--rom R] [--save F] [--species S]
                                                 [--hp P/PMAX:O/OMAX] --out FILE.json[l]
    python3 -I remake/tools/battle_probe.py event [--native N] [--rom R] [--save F] [--species S] --out FILE.json

hits: runs ydie-capture with melonDS's GDB stub and gdb-multiarch with remake/tools/battle_gdb.py; every call of the
damage function, ov019:0x0211C468 [A], becomes one JSON line (the fighters, the move, the field, the adjustment, the
channel-216 draws and the target's HP after). Then each line is checked against the reading of the function in
docs/rom-facts.md, "Luta (ov019)", written again below in a few lines: this checks the reading, it is not a second
core. Without --input it plays the route to the first battle (tests/scenarios: boot_to_hub, hub_to_hunt,
hunt_to_battle). With --suite it runs the route's battle six times, three at a time, with the writes of HIT_SUITE
(levels moved, defense at the top, the field for and against, the adjustment at 150, buffs), into
build/battle/hits_<name>.jsonl: the cases the core's damage is checked on (remake/core/tests/battle_oracle.cpp).

check: only the check, on a file hits wrote. moves: each move the battle used, its index in the move table
(arm9:0x020D13C4, 0x68 bytes a record; docs/rom-facts.md, "Golpes (ov019)") and where its bytes are in the ROM, checked
against the bytes the battle had in RAM (all but the word +0x1C, which the game fills in).

menu: on the port (dwc-native --control), from the slice save at the base (continue_to_base.txt) through the match
menu to the start of a free battle, 1 vs 1 or 3 vs 3, against the first team of the day, with one Digimon. --species
writes the first Digimon's species first: the free battle wants one of stage 2 or more. Writes the day's teams, the
battle kind and prize the game set and the teams the battle has; --record writes the taps as an input script, to
play after continue_to_base.txt (tests/scenarios/base_to_free_battle.txt was written so).

levels: writes the nine attributes (attack 999, the AP 13 and 11 among them) into the first Digimon at the base, goes to the start
of a free battle and checks its nine levels, at the base, in the match menu and at the start, against the rule read in
arm9:0x020636A8 (docs/rom-facts.md, "Luta (ov019)"): the largest row n of 0..24 of the table at arm9:0x020CA60C whose
column is at most the attribute. timeup: one free battle where no move does damage (attack level 0, defense and AP
levels 24 on both sides) with the HP of --hp written, to the end of the clock. clock: a short battle (the opponent at
HP 1) and then a harmless one, to compare the farm clock and the units the base adds to the counters when it opens
again (state + 0xC4, docs/rom-facts.md "Os minutos da luta") with each battle's length. anims: a free battle sampled every
2 frames: each fighter's state (+0x17C, +0x168, +0x84), HP and the animation sequence its sprite shows, found by
matching the animation banks in RAM with the fighter's own digimon/<base>_main.nanr.

event (docs/plano-remake-campeonato.md, task 9): from the slice save, autumn's fifth day at 8:00 of year 0 and the
classification 1 written (*(state + 4) + 0x4D8), the match menu's Championship face to the qualifiers' round 0, won
against opponents that cannot hurt and fall at a hit. HP 100 and TP 2 written at the base: the battle starts with the
HP full and the TP as it was (as every battle: a free battle does the same). At the screen between the rounds (ov010)
it checks the recovery of HP and TP, 3 x (max / 10) up to the max (the max HP raised to 5000 once the battle has
filled the HP, so the HP's is seen too: below its max the Digimon also heals itself with its SP, +300 a time), the renown (+3), the round (+0xCEC = 1) and that the teams of rounds 0 and 1
are those of one of the opponent records 71..76 and 77..82 (arm9:0x020EEE64). Prints "event: all checks passed" and
exits 0 when everything matches.

The tables the check needs (levels, critical chances, fields) come from the game's RAM, in the output's first line;
the output stays in build/. Exits 77 without the ROM, ydie-capture or gdb-multiarch; 1 if a call does not match.
"""
import argparse
import json
import os
import shutil
import subprocess
import struct
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ROUTE = ("boot_to_hub.txt", "hub_to_hunt.txt", "hunt_to_battle.txt")
ROUTE_FRAMES = 38400
OV019 = os.path.join(ROOT, "extract", "arm9_overlays", "ov019.bin")
# the AP level a resistance buff raises, for elements 1..5 (the target's +0x160)
RESIST_BUFF = {1: 5, 2: 6, 3: 8, 4: 9, 5: 7}
HEALS = {0xE: 300, 0xF: 900, 0x10: 2100, 0x11: 200, 0x12: 600, 0x13: 1400}  # support +0x5C


def tdiv(a, b):
    """C division: truncates toward zero."""
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b > 0) else -q


def tables_of(raw):
    rows = bytes.fromhex(raw["levels"])
    levels = [(int.from_bytes(rows[16 * n:16 * n + 2], "little"), int.from_bytes(rows[16 * n + 4:16 * n + 6], "little"),
               int.from_bytes(rows[16 * n + 8:16 * n + 10], "little")) for n in range(27)]
    fields = [b - 256 if b > 127 else b for b in bytes.fromhex(raw["fields"])]
    return {"levels": levels, "crit": raw["crit"], "fields": fields}


def expected(hit, t):
    """The target's HP after the call, by the reading; None for the paths the reading leaves out."""
    a, d, m = hit["attacker"], hit["target"], hit["move"]
    hp, max_hp = d["hp"], d["max_hp"]
    if hp < 1 or m["class"] not in (0, 1, 2):
        return hp, "nothing"
    if m["class"] == 2:
        heal = HEALS.get(m["status"], 0)
        return min(hp + heal, max_hp) if heal else None, "support"
    if d["state"] == 0x17 and d["reaction"] not in (0, 1, 2, 9, 10, 11, 12):
        return hp, "untouchable"
    if 0 <= d["x17c"] - 0x12 < 4:
        return hp, "untouchable"
    lv = t["levels"]
    attack = a["levels"][0] + (1 if a["buff"] == 1 or a["buff2"] == 1 else 0)
    A = lv[min(attack, 26)][0]
    e = m["element"]
    if 1 <= e <= 5:
        D = lv[min(d["levels"][3 + e] + (1 if d["buff"] == RESIST_BUFF[e] else 0), 26)][1]
    else:
        D = lv[min(d["levels"][1] + (1 if d["buff"] == 2 else 0), 26)][2]
    x = tdiv(((A * 5) // 2 - D) * m["power"], 100)
    x = tdiv(x * hit["adjust"], 100)
    f = t["fields"]
    if f[hit["field"] + a["type"] * 11] > 0:
        x = tdiv(x * 120, 100)
    if f[hit["field"] + d["type"] * 11] < 0:
        x = tdiv(x * 120, 100)
    how = "no_damage"
    if x >= 1:
        if len(hit["draws"]) < 2:
            return None, "draws missing"
        c = min(d["crit_level"] + (1 if d["buff"] == 4 else 0), 3)
        how = "damage"
        if hit["draws"][0] < t["crit"][c]:
            x = tdiv(x * 15, 10)
            how = "critical"
        r = hit["draws"][1]
        x += tdiv(x * (r - tdiv(r, 100) * 100), 1000)
    elif hit["draws"][:1] and hit["draw_sites"][0] in ("crit", "variation"):
        return None, "draws on no damage"
    if m["kind"] == 5:
        return hp, "kind5"
    hp -= x
    if hp < 1:
        hp = 0
    return min(hp, max_hp), how


def need(path, what):
    if not path or not os.path.exists(path):
        print(f"battle_probe: no {what} ({path})", file=sys.stderr)
        sys.exit(77)


# The writes of hits --suite (invented numbers): record offsets +0x8C.. the nine levels (attack, defense, wisdom,
# speed, heat, cold, darkness, light, thunder); the battle state's +0x1F14C the field and +0x4846C the adjustment; the
# fighter's +0x160 the buff (1 attack, 2 defense, 4 critical) and +0x158 the second one (1 attack).
def level_writes(side, levels):
    return [{"side": side, "offset": 0x8C + 4 * k, "value": v} for k, v in enumerate(levels) if v is not None]


HIT_SUITE = {
    "base": [],
    "levels": level_writes("player", [22, 5, None, None, 20, 2, 14, 7, 11]) +
              level_writes("opponent", [9, 8, None, None, 3, 6, 9, 12, 15]),
    "defense_top": level_writes("all", [None, 24, None, None, 24, 24, 24, 24, 24]),
    "field": [{"at": "state", "side": "all", "offset": 0x1F14C, "value": 2}],
    "adjust": [{"at": "state", "side": "all", "offset": 0x4846C, "value": 150},
               {"at": "state", "side": "all", "offset": 0x1F14C, "value": 1},
               {"at": "fighter", "side": "player", "offset": 0x158, "value": 1},
               {"at": "fighter", "side": "opponent", "offset": 0x160, "value": 2}],
    "buffs": [{"at": "fighter", "side": "player", "offset": 0x160, "value": 1},
              {"at": "fighter", "side": "opponent", "offset": 0x160, "value": 4}],
}


def run_suite(args):
    """The six battles of HIT_SUITE, three at a time (each its own GDB port, 3340 to 3390: a port just closed may
    still be taken), each checked as hits is."""
    os.makedirs(os.path.join(ROOT, "build", "battle"), exist_ok=True)
    jobs, codes = [], {}
    names = list(HIT_SUITE)
    for k, name in enumerate(names):
        writes = os.path.join(ROOT, "build", "battle", f"hits_{name}.writes.json")
        with open(writes, "w") as f:
            json.dump(HIT_SUITE[name], f)
        cmd = [sys.executable, "-I", os.path.abspath(__file__), "hits", "--writes", writes, "--rtc", args.rtc,
               "--port", str(3340 + 10 * k), "--out", os.path.join(ROOT, "build", "battle", f"hits_{name}.jsonl")]
        for flag, value in (("--capture", args.capture), ("--rom", args.rom)):
            if value:
                cmd += [flag, value]
        jobs.append((name, cmd))
    running = []
    while jobs or running:
        while jobs and len(running) < 3:
            name, cmd = jobs.pop(0)
            running.append((name, subprocess.Popen(cmd, stdout=open(cmd[-1] + ".log", "w"), stderr=subprocess.STDOUT)))
        time.sleep(2)
        for name, proc in list(running):
            if proc.poll() is not None:
                codes[name] = proc.returncode
                running.remove((name, proc))
                print(f"{name}: exit {proc.returncode}; " + open(os.path.join(ROOT, "build", "battle",
                                                                             f"hits_{name}.jsonl.log")).read()
                      .strip().splitlines()[-1], flush=True)
    if any(c == 77 for c in codes.values()):
        return 77
    return 1 if any(codes.values()) else 0


def run_hits(args):
    capture = args.capture or os.path.join(ROOT, "build", "capture", "ydie-capture")
    rom = args.rom or os.path.join(ROOT, "rom", "YDIE.nds")
    need(capture, "ydie-capture")
    need(rom, "ROM")
    need(OV019, "extracted ov019 (dsd rom extract)")
    gdb = shutil.which("gdb-multiarch")
    if not gdb:
        print("battle_probe: no gdb-multiarch", file=sys.stderr)
        sys.exit(77)
    inputs = args.input or [os.path.join(ROOT, "tests", "scenarios", s) for s in ROUTE]
    frames = args.frames or ROUTE_FRAMES
    out = args.out or os.path.join(ROOT, "build", "battle", "hits.jsonl")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(OV019, "rb") as f:
        probe = int.from_bytes(f.read(4), "little")
    cfg = {"port": args.port, "out": out, "probe_word": probe,
           "writes": json.load(open(args.writes)) if args.writes else []}
    cmd = [capture, "--rom", rom, "--frames", str(frames), "--gdb-port", str(args.port), "--rtc", args.rtc]
    for s in inputs:
        cmd += ["--input", s]
    if args.save:
        cmd += ["--save", args.save]
    log = open(out + ".capture.log", "w")
    cap = subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT)
    try:
        time.sleep(1.0)
        script = os.path.join(ROOT, "remake", "tools", "battle_gdb.py")
        with open(out + ".gdb.log", "w") as glog:
            subprocess.run([gdb, "-batch", "-ex", "python BATTLE_CFG = %s" % json.dumps(cfg), "-x", script],
                           stdout=glog, stderr=subprocess.STDOUT, timeout=3600)
        cap.wait(timeout=3600)
    finally:
        if cap.poll() is None:
            cap.terminate()
            cap.wait()
    return check(out)


def check(path):
    tables, hits, summary = None, [], {}
    for line in open(path):
        doc = json.loads(line)
        if "tables" in doc:
            tables = tables_of(doc["tables"])
        elif "hit" in doc:
            hits.append(doc["hit"])
        elif "summary" in doc:
            summary = doc["summary"]
    kinds, bad, skipped = {}, 0, 0
    for i, h in enumerate(hits):
        want, how = expected(h, tables)
        kinds[how] = kinds.get(how, 0) + 1
        if want is None:
            skipped += 1
            print(f"skip  hit {i}: {how} (class {h['move']['class']}, +0x5C {h['move']['status']})")
        elif want != h["hp_after"]:
            bad += 1
            print(f"WRONG hit {i}: HP {h['target']['hp']} -> {h['hp_after']}, reading says {want} ({how}); "
                  f"move power {h['move']['power']} element {h['move']['element']} draws {h['draws']}")
    print(f"{len(hits)} calls: {kinds}; {bad} wrong, {skipped} not read; summary {summary}")
    return 1 if bad or not hits else 0


MOVES, MOVE_SIZE, MOVE_COUNT = 0x020D13C4, 0x68, 596  # arm9: the move table, read by ov019:0x0211B848
ARM9_BASE = 0x02000000
# menu: the slice save at the base (remake/tools/care_probe.py) and the global state's battle fields
STATE, DIGIMON_LIST, BASE_FRAME = 0x02103468, 0x0211247C, 1801
MATCH_MENU, BATTLE, RESULT, BASE_OVERLAY = 10, 19, 8, 18  # overlays
TEAMS, TEAM_SIZE = 0x160, 0x4C
SPECIES_TABLE, SPECIES_SIZE = 0x020C1978, 0x84  # +0x04: the sprite's base name
LEVEL_TABLE, LEVEL_ROWS = 0x020CA60C, 25        # 0x10 bytes a row
# record attribute -> (its level's index in +0x8C.., the table column): attack, defense, wisdom, speed, the five AP
LEVEL_RULE = [(0x68, 0, 4), (0x6C, 1, 6), (0x70, 2, 8), (0x74, 3, 10)] + [(0x78 + 4 * k, 4 + k, 12) for k in range(5)]                         # the battle's teams in the global state
LINEUP, LINEUP_BASE = 0x134, 0x1C8                     # the day's free-battle teams: bytes, template = byte + 0x1C8
MINUTES, LEVELS = 0x02112518, 0x8C                     # the date in minutes; the record's 9 battle levels
BATTLE_STATE = 0x02139AC0                              # ov019: the battle state's pointer (literal ov019:0x0211D140)


def run_moves(args):
    rom = args.rom or os.path.join(ROOT, "rom", "YDIE.nds")
    need(rom, "ROM")
    with open(rom, "rb") as f:
        header = f.read(0x30)
        arm9_rom = int.from_bytes(header[0x20:0x24], "little")
        seen = {}
        for line in open(args.out):
            doc = json.loads(line)
            if "hit" in doc:
                h = doc["hit"]
                seen.setdefault(h["move"]["address"], (h["attacker"]["species"], h["attacker"]["player"], h["move"]))
        bad = 0
        for address, (species, player, m) in sorted(seen.items()):
            index, rest = divmod(address - MOVES, MOVE_SIZE)
            in_table = rest == 0 and 0 <= index < MOVE_COUNT
            f.seek(arm9_rom + address - ARM9_BASE)
            rom_bytes = f.read(MOVE_SIZE)
            ram = bytes.fromhex(m["bytes"])[:MOVE_SIZE]
            same = rom_bytes[:0x1C] == ram[:0x1C] and rom_bytes[0x20:] == ram[0x20:]
            bad += not (in_table and same)
            print(f"0x{address:08X} record {index if in_table else '-'} rom 0x{arm9_rom + address - ARM9_BASE:07X} "
                  f"{'same' if same else 'DIFFERENT'}; used by species {species} ({'player' if player else 'opponent'}): "
                  f"class {m['class']} power {m['power']} element {m['element']} effect {m['status']} "
                  f"TP {int.from_bytes(ram[0x48:0x4A], 'little')}")
    print(f"{len(seen)} moves; {bad} outside the table or different from the ROM")
    return 1 if bad or not seen else 0


def until(g, overlay, frames, tap=None):
    """Runs until `overlay` is in the slot, tapping at `tap` every 100 frames. Returns whether it came."""
    end = g.frame + frames
    while g.frame < end:
        if overlay in g.overlay():
            return True
        g.tap(*tap, 94) if tap else g.run(100)
    return False


def teams_of(g, state):
    """The teams the battle was set up with: global state + 0x160, 0x4C a team; +0x1C the slots' records, +0x44 which
    slots are filled (arm9:0x02091C88)."""
    out = []
    for k in range(4):
        team = state + TEAMS + k * TEAM_SIZE
        mask = g.u32(team + 0x44)
        records = [g.u32(team + 0x1C + 4 * s) for s in range(3) if mask >> s & 1]
        if records and all(0x02000000 <= r < 0x02400000 for r in records):
            out.append({"team": k, "species": [g.u32(r) for r in records]})
    return out


def s32(word):
    return word - (1 << 32) if word >> 31 else word


def open_base(args, name, options=()):
    """The slice save at the base on the port, on a copy of the save in build/battle/<name>, with more dwc-native
    options if given. Returns the Game."""
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    from player import Game  # noqa: E402
    rom = args.rom or os.path.join(ROOT, "rom", "YDIE.nds")
    native = args.native or os.path.join(ROOT, "build", "dev", "dwc-native")
    save = args.save or os.path.join(ROOT, "build", "dev", "remake", "slice.sav")
    for path, what in ((rom, "ROM"), (native, "dwc-native"), (save, "the slice save")):
        need(path, what)
    work = os.path.join(ROOT, "build", "battle", name)
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    shutil.copy(save, os.path.join(work, "game.sav"))
    g = Game(save=os.path.join(work, "game.sav"), rom=rom, native=native,
             options=["--input", os.path.join(ROOT, "tests", "scenarios", "continue_to_base.txt")] + list(options))
    g.run(BASE_FRAME - g.frame)
    return g


def first_record(g):
    return g.u32(g.u32(DIGIMON_LIST) + 0x0C)


def levels_of(g, record):
    return list(struct.unpack("<9i", g.read(record + LEVELS, 36)))


ENTRY_TAPS = ((86, 136, 150),                                   # start it: Yes
              (48, 130, 120), (128, 85, 130),                  # the podium, the team's first place
              (70, 97, 60), (202, 96, 130),                    # the first Digimon, OK
              (208, 178, 130), (128, 178, 100))                # Return, Battle


def started(g, seen):
    state = g.u32(STATE)
    seen["started"] = until(g, BATTLE, 1000)
    seen.update({"minutes_at_start": g.u32(MINUTES), "battle_kind": g.u32(state + 0xCE0),
                 "title": s32(g.u32(state + 0xCE8)), "prize": g.u32(state + 0xCDC), "rounds": g.u32(state + 0xCF0),
                 "teams": teams_of(g, state), "levels_at_start": levels_of(g, first_record(g))})
    if seen["started"]:
        battle = g.u32(BATTLE_STATE)
        seen.update({"field": s32(g.u32(battle + 0x1F14C)), "adjust": s32(g.u32(battle + 0x4846C))})
    return seen


def start_title(g):
    """From the base through the match menu to the start of the first title of the day (the cube's Title Match face,
    the list's first entry), with the first Digimon."""
    seen = {"minutes_at_base": g.u32(MINUTES)}
    g.tap(219, 178, 100)                                      # the door icon
    g.tap(86, 145, 100)                                       # Battle
    seen["menu"] = until(g, MATCH_MENU, 1000)
    g.run(150)
    for x, y, wait in ((90, 120, 150), (90, 120, 250),        # the Title Match face
                       (128, 96, 150), (128, 96, 200)) + ENTRY_TAPS:  # the first title of the list
        g.tap(x, y, wait)
    return started(g, seen)


def start_free_battle(g, team=1):
    """From the base through the match menu to the start of a free battle against the day's first team, with the
    first Digimon. Returns what was seen on the way."""
    state = g.u32(STATE)
    raw = g.read(state + LINEUP, 0x2B)
    seen = {"lineup": {"singles": [LINEUP_BASE + b for b in raw[1:1 + raw[0]]],
                       "triples": [[LINEUP_BASE + b for b in raw[0x0C + 3 * i:0x0F + 3 * i]]
                                   for i in range(raw[0x0B])]},
            "minutes_at_base": g.u32(MINUTES)}
    g.tap(219, 178, 100)                                      # the door icon
    g.tap(86, 145, 100)                                       # Battle
    seen["menu"] = until(g, MATCH_MENU, 1000)
    seen["levels_at_menu"] = levels_of(g, first_record(g))
    g.run(150)
    g.drag(60, 150, 200, 150, 20, 120)                        # turns the cube to Free Battle
    g.tap(105, 85, 150)
    g.tap(105, 85, 250)
    g.run(100)
    g.tap(74 if team == 1 else 180, 68, 150)                  # 1 VS 1 or 3 VS 3
    g.tap(74 if team == 1 else 180, 68, 200)
    g.run(150)
    for x, y, wait in ((128, 93, 150), (128, 93, 200)) + ENTRY_TAPS:   # the first team
        g.tap(x, y, wait)
    return started(g, seen)


def run_menu(args):
    """From the slice save at the base to the start of a free battle against the day's first team."""
    g = open_base(args, "menu-work")
    try:
        if args.species is not None:
            g.write(first_record(g), args.species)
        g.run(300)
        doc = start_free_battle(g, args.team)
        if args.shot:
            g.shot(args.shot)
    finally:
        code = g.close(args.record)
    with open(args.out, "w") as f:
        f.write(json.dumps(doc) + "\n")
    print(json.dumps(doc))
    print("the game ended with", code)
    return 0 if doc["started"] and code == 0 else 1


def records_of(g, state, team):
    t = state + TEAMS + team * TEAM_SIZE
    mask = g.u32(t + 0x44)
    return [g.u32(t + 0x1C + 4 * s) for s in range(3) if mask >> s & 1]


# The global state's words for the time away (docs/rom-facts.md, "Os minutos da luta"): the units the base adds to the
# counters when it opens (ov019:0x02118340) and the minute of the day the farm was left at (ov018:0x021175D8); the
# base's pass (arm9:0x02083064) zeroes both.
AWAY_UNITS, LEFT_AT = 0xC4, 0xC8


def until_home(g, frames, tap):
    """until(g, BASE_OVERLAY, frames, tap), the same taps on the same frames, which also reads sheet() right after the
    base's pass over the counters (state + LEFT_AT back to 0), looked at every 4 frames: before the base's first tick,
    which comes some 50 frames later. Returns (whether the base came, the sheet then or None)."""
    state = g.u32(STATE)
    end, home = g.frame + frames, None

    def look():
        nonlocal home
        if home is None and g.u32(state + LEFT_AT) == 0:
            home = sheet(g)

    while g.frame < end:
        look()
        if BASE_OVERLAY in g.overlay():
            return True, home
        g.event(6, f"TOUCH {tap[0]} {tap[1]}", 0)             # g.tap(*tap, 94), in steps
        for step in (4,) * 23 + (2,):
            g.run(step)
            look()
    return False, home


def fight(g, hp=None, harmless=False, frames=12000):
    """The free battle that just started, to its result and home. hp: {team: (HP, max HP)} written into the fighters'
    records; harmless: attack level 0, defense and the five AP levels 24 on both sides, so that no move does damage.
    Returns the frames, the farm clock and the records at the start, at the result and at home, the units kept for the
    base and the minute the farm was left at (read at the result), and the sheet when the base's pass has run."""
    state = g.u32(STATE)
    out = {"frame_start": g.frame, "minutes_start": g.u32(MINUTES)}
    for team in (0, 1):
        for record in records_of(g, state, team):
            if hp and team in hp:
                g.write(record + 0x60, hp[team][1])
                g.write(record + 0x58, hp[team][0])
            if harmless:
                g.write(record + LEVELS, 0)
                for k in [1] + list(range(4, 9)):
                    g.write(record + LEVELS + 4 * k, 24)
    mine = first_record(g)
    before = {"battles": g.u32(mine + 0x24), "wins": g.u32(mine + 0x28)}
    out["injury_chance_start"] = g.u32(mine + 0x48)
    out["result"] = until(g, RESULT, frames)
    out["injury_chance_result"] = g.u32(mine + 0x48)
    out.update({"frame_result": g.frame, "minutes_result": g.u32(MINUTES), "won_flag": g.u32(state + 0xCF4),
                "hp_result": {team: [g.u32(r + 0x58) for r in records_of(g, state, team)] for team in (0, 1)},
                "tp_result": {team: [g.u32(r + 0x5C) for r in records_of(g, state, team)] for team in (0, 1)},
                "sheet_result": sheet(g), "away_units": g.u32(state + AWAY_UNITS), "left_at": g.u32(state + LEFT_AT)})
    out["home"], out["sheet_home"] = until_home(g, 5000, (128, 90))
    g.run(200)
    out.update({"minutes_home": g.u32(MINUTES), "battles": g.u32(mine + 0x24) - before["battles"],
                "wins": g.u32(mine + 0x28) - before["wins"], "injured": g.u32(mine + 0x13C),
                "injury_chance": g.u32(mine + 0x48), "byte_45": g.read(mine + 0x45, 1)[0],
                "sick": g.u32(mine + 0x140), "hp_home": g.u32(mine + 0x58), "tp_home": g.u32(mine + 0x5C)})
    return out


# rewards: the first Digimon's record and the state around a battle (docs/rom-facts.md, "Depois da luta", "Títulos e
# campeonato"): money state + 0x1574, the rank the u16 *(state + 4) + 0xAF4, a title won *(state + 4) + 0xCC + 8 n
SHEET = {"renown": 0x20, "battles": 0x24, "wins": 0x28, "stress": 0x48, "hp": 0x58, "tp": 0x5C, "max_hp": 0x60,
         "max_tp": 0x64, "injured": 0x13C, "sick": 0x140, "stage_clock": 0x194, "since_waste": 0x198, "satiety": 0x08,
         "cage": 0x14, "since_meal": 0x17C, "hunger_phase": 0x178}
ACE_OF_SPRING = 8  # a title of spring's third day, group 0, one Digimon (titles.json: title_8)


def sheet(g):
    record, state = first_record(g), g.u32(STATE)
    extra = g.u32(state + 4)
    out = {k: s32(g.u32(record + o)) for k, o in SHEET.items()}
    out.update({"species": g.u32(record), "care_mistakes": g.read(record + 0x45, 1)[0],
                "money": g.u32(state + 0x1574), "minutes": g.u32(MINUTES), "rank": g.u32(extra + 0xAF4) & 0xFFFF,
                "ace_won": g.u32(extra + 0xCC + 8 * ACE_OF_SPRING)})
    return out


# rewards' third case: the hunger already running when the farm is left (+0x17C at 240, +0x178 at 10): the free
# battle's 113 units are fewer than the 240 - +0x178 left, and the satiety goes to 0 (rom-facts "Os minutos da luta")
HUNGRY = {0x17C: 240, 0x178: 10}


def run_rewards(args):
    """rewards: from the slice save with a Rookie written (--species, 50 by default), a free battle against the day's
    first team, in a second session the Ace of Spring, with the date written as spring's third day at 10:00, and in a
    third the free battle again with the hunger running (HUNGRY). For each, the record and the state before, at the
    result, when the base's pass has run and at home, the winner, the kind and the teams: what
    remake/core/tests/battle_oracle.cpp rewards gives finish."""
    doc = {}
    for case in ("free", "title", "hungry"):
        g = open_base(args, "rewards-" + case)
        try:
            g.write(first_record(g), args.species if args.species is not None else 50)
            if case == "title":
                g.write(MINUTES, 2 * 1440 + 600)
            g.run(300)
            if case == "hungry":
                for offset, value in HUNGRY.items():
                    g.write(first_record(g) + offset, value)
            before = sheet(g)
            seen = start_title(g) if case == "title" else start_free_battle(g, 1)
            out = {"before": before, "started": seen["started"], "battle_kind": seen.get("battle_kind"),
                   "title": seen.get("title"), "prize": seen.get("prize"), "rounds": seen.get("rounds"),
                   "teams": seen.get("teams"), "lineup": seen.get("lineup"), "field": seen.get("field"),
                   "minutes_at_start": seen.get("minutes_at_start")}
            if seen["started"]:
                out.update(fight(g))
                out["after"] = sheet(g)
        finally:
            out["exit"] = g.close()
        doc[case] = out
        print(json.dumps({case: {k: out.get(k) for k in ("started", "battle_kind", "title", "won_flag", "home")}}),
              flush=True)
    with open(args.out, "w") as f:
        f.write(json.dumps(doc) + "\n")
    return 0 if all(d.get("home") and d.get("exit") == 0 for d in doc.values()) else 1


# event: the classification (*(state + 4) + 0x4D8), the opponent records and the models they point at (battle_tables.cpp)
CLASSIFICATION = 0x4D8
OPPONENTS, OPPONENT_SIZE, MODELS, MODEL_SIZE, EMPTY_MODEL = 0x020EEE64, 0x14, 0x020E5564, 0x44, 228
EVENT_DAY = (2 * 8 + 4) * 1440 + 480  # autumn's fifth day at 8:00 (ov010:0x02119950)


def opponent_species(arm9, record):
    """The species of the models of an opponent record, in order, without the empty places."""
    out = []
    for k in range(3):
        model = struct.unpack_from("<I", arm9, OPPONENTS - 0x02000000 + OPPONENT_SIZE * record + 4 * k)[0]
        species = arm9[MODELS - 0x02000000 + MODEL_SIZE * model]
        if species != EMPTY_MODEL:
            out.append(species)
    return out


def run_event(args):
    """event: the qualifiers' round 0 on the port and the screen between the rounds (above)."""
    arm9 = arm9_bytes(args)
    g = open_base(args, "event")
    doc = {}
    try:
        state = g.u32(STATE)
        extra = g.u32(state + 4)
        mine = first_record(g)
        g.write(mine, args.species if args.species is not None else 50)
        g.write(MINUTES, EVENT_DAY)
        g.write(extra + CLASSIFICATION, 1)
        g.run(300)
        g.write(mine + 0x58, 100)                             # HP 100 of 320 and TP 2, before the battle loads
        g.write(mine + 0x5C, 2)
        renown_before = s32(g.u32(mine + 0x20))
        g.tap(219, 178, 100)                                  # the door icon
        g.tap(86, 145, 100)                                   # Battle
        doc["menu"] = until(g, MATCH_MENU, 1000)
        g.run(150)
        g.drag(200, 150, 60, 150, 20, 120)                    # turns the cube to Championship
        g.run(60)
        g.tap(105, 85, 150)
        g.tap(105, 85, 250)
        for x, y, wait in ENTRY_TAPS:                         # "enter the championship?" Yes, the team, Battle
            g.tap(x, y, wait)
        seen = started(g, {})
        doc.update({k: seen.get(k) for k in ("started", "battle_kind", "title", "prize", "rounds", "teams")})
        if not seen["started"]:
            raise RuntimeError("the qualifiers did not start")
        team0 = records_of(g, state, 0)
        doc["hp_loaded"] = s32(g.u32(team0[0] + 0x58))
        doc["max_hp_start"] = s32(g.u32(team0[0] + 0x60))
        for r in team0:
            g.write(r + LEVELS, 24)                           # attack level 24; defense and AP 24: nothing hurts it
            for k in [1] + list(range(4, 9)):
                g.write(r + LEVELS + 4 * k, 24)
        for r in records_of(g, state, 1):
            g.write(r + 0x60, 1)
            g.write(r + 0x58, 1)
            for k in [0, 1] + list(range(4, 9)):              # no attack, no defense
                g.write(r + LEVELS + 4 * k, 0)
        # the HP goes to the max when the battle begins (some 600 frames after the overlay); the max is raised after
        # (raised with the fill itself, the battle fills to the new max: 200 frames later it does not)
        raised_max = 5000
        start, hp_start, filled, hp_end, tp_end, overlays = g.frame, None, None, None, None, []
        while g.frame < start + 12000:
            rnd = g.u32(state + 0xCEC)
            if rnd == 0:
                hp_end, tp_end = s32(g.u32(team0[0] + 0x58)), s32(g.u32(team0[0] + 0x5C))
                if hp_start is None and hp_end != doc["hp_loaded"]:
                    hp_start, filled = hp_end, g.frame
                if filled is not None and g.frame >= filled + 200 and s32(g.u32(team0[0] + 0x60)) != raised_max:
                    g.write(team0[0] + 0x60, raised_max)
            here = list(g.overlay())
            if not overlays or overlays[-1] != here:
                overlays.append(here)
            if rnd == 1 and BATTLE not in here:
                break
            g.run(4)
        g.run(300)                                            # the screen between the rounds sets the next team
        r = team0[0]
        doc.update({"overlays": overlays, "hp_start": hp_start, "hp_end": hp_end, "tp_end": tp_end, "hp": s32(g.u32(r + 0x58)),
                    "max_hp": s32(g.u32(r + 0x60)), "tp": s32(g.u32(r + 0x5C)), "max_tp": s32(g.u32(r + 0x64)),
                    "renown": s32(g.u32(mine + 0x20)) - renown_before, "round": g.u32(state + 0xCEC),
                    "won_flag": g.u32(state + 0xCF4), "teams_between": teams_of(g, state),
                    "between_overlay": list(g.overlay())})
    finally:
        doc["exit"] = g.close()
    recover = lambda value, top: min(top, value + 3 * (top // 10))  # noqa: E731 (ov019:0x02115C90)
    team = lambda teams, k: next((t["species"] for t in teams or [] if t["team"] == k), None)  # noqa: E731
    sets = lambda first, last: [opponent_species(arm9, n) for n in range(first, last + 1)]  # noqa: E731
    checks = {
        "qualifiers set up (kind 0, rounds 3, prize 50000)":
            (doc.get("battle_kind"), doc.get("rounds"), doc.get("prize")) == (0, 3, 50000),
        "the battle starts with the HP full (100 written at the base) and the TP as it was":
            doc.get("hp_loaded") == 100 and doc.get("hp_start") == doc.get("max_hp_start") and doc.get("tp_end") == 2,
        "round 0 won, to the screen between the rounds (ov010)":
            doc.get("round") == 1 and MATCH_MENU in doc.get("between_overlay", []),
        "HP: 3 x (max / 10)": doc.get("hp_end") is not None and doc.get("hp_end") < doc.get("max_hp", 0) and
            doc.get("hp") == recover(doc["hp_end"], doc.get("max_hp", 0)),
        "TP: 3 x (max / 10)": doc.get("tp_end") is not None and doc.get("tp") ==
            recover(doc["tp_end"], doc.get("max_tp", 0)),
        "renown +3": doc.get("renown") == 3,
        "round 0's team is one of records 71..76": team(doc.get("teams"), 1) in sets(71, 76),
        "round 1's team is one of records 77..82": team(doc.get("teams_between"), 1) in sets(77, 82),
        "the game ended well": doc.get("exit") == 0,
    }
    doc["checks"] = checks
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w") as f:
        f.write(json.dumps(doc) + "\n")
    for name, ok in checks.items():
        print(("ok    " if ok else "FAIL  ") + name)
    if all(checks.values()):
        print("event: all checks passed")
        return 0
    print(json.dumps(doc))
    return 1


def hp_spec(text):
    """"P/PMAX:O/OMAX" -> {0: (P, PMAX), 1: (O, OMAX)}"""
    sides = [tuple(int(v) for v in side.split("/")) for side in text.split(":")]
    return {0: sides[0], 1: sides[1]}


def run_fights(args):
    """timeup: one harmless battle with the HP written, to the end of the clock. clock: a short battle (the opponent at
    HP 1) and then a harmless one to the end, to compare the farm clock with the battle's length."""
    g = open_base(args, "fights-" + os.path.splitext(os.path.basename(args.out))[0])
    docs = []
    try:
        g.write(first_record(g), args.species if args.species is not None else 50)
        g.run(300)
        plans = [(hp_spec(args.hp), True)] if args.mode == "timeup" else [({1: (1, 1)}, False), (None, True)]
        for hp, harmless in plans:
            seen = start_free_battle(g, args.team)
            doc = {"started": seen["started"], "minutes_at_base": seen["minutes_at_base"], "hp": hp,
                   "harmless": harmless}
            if seen["started"]:
                doc.update(fight(g, hp, harmless))
            docs.append(doc)
            print(json.dumps(doc), flush=True)
    finally:
        code = g.close()
    with open(args.out, "w") as f:
        for doc in docs:
            f.write(json.dumps(doc) + "\n")
    print("the game ended with", code)
    return 0 if all(d.get("home") for d in docs) and code == 0 else 1


def arm9_bytes(args):
    path = os.path.join(ROOT, "extract", "arm9", "arm9.bin")
    need(path, "extract/arm9/arm9.bin")
    with open(path, "rb") as f:
        return f.read()


def level_of(arm9, column, value):
    rows = [struct.unpack_from("<H", arm9, LEVEL_TABLE - ARM9_BASE + 0x10 * n + column)[0] for n in range(LEVEL_ROWS)]
    return max(n for n in range(LEVEL_ROWS) if rows[n] <= value) if rows[0] <= value else 0


def expected_levels(g, arm9, record):
    out = [0] * 9
    for offset, index, column in LEVEL_RULE:
        out[index] = level_of(arm9, column, s32(g.u32(record + offset)))
    return out


# attack 999 (above the last row), defense 14 (row 1), wisdom 150 (between rows 15 and 16), speed 310 (row 24), the AP
# 13, 11 (below row 1), 309 (just below row 24), 9 (below row 0) and 66 (row 9)
LEVEL_WRITES = [(0x68, 999), (0x6C, 14), (0x70, 150), (0x74, 310), (0x78, 13), (0x7C, 11), (0x80, 309), (0x84, 9),
                (0x88, 66)]


def run_levels(args):
    """Attributes written at the base (LEVEL_WRITES); the levels at the base, in the match menu and at the start."""
    arm9 = arm9_bytes(args)
    g = open_base(args, "levels-work")
    try:
        record = first_record(g)
        g.write(record, args.species if args.species is not None else 50)
        for offset, value in LEVEL_WRITES:
            g.write(record + offset, value)
        g.run(300)
        doc = {"levels_at_base": levels_of(g, record), "expected": expected_levels(g, arm9, record),
               "attributes": [s32(g.u32(record + o)) for o, _, _ in LEVEL_RULE]}
        doc.update(start_free_battle(g, args.team))
        doc["expected_at_start"] = expected_levels(g, arm9, record)
    finally:
        code = g.close()
    doc["menu_follows_rule"] = doc["levels_at_menu"] == doc["expected"]
    doc["start_follows_rule"] = doc["levels_at_start"] == doc["expected_at_start"]
    doc["base_unchanged"] = doc["levels_at_base"] != doc["expected"]
    with open(args.out, "w") as f:
        f.write(json.dumps(doc) + "\n")
    print(json.dumps({k: doc[k] for k in ("attributes", "levels_at_base", "levels_at_menu", "levels_at_start",
                                          "expected", "menu_follows_rule", "start_follows_rule")}))
    print("the game ended with", code)
    return 0 if doc["menu_follows_rule"] and doc["start_follows_rule"] and code == 0 else 1


def nanr_fields(raw, ram_base=None, size=None):
    """The fields of an animation bank that loading does not relocate: per sequence its first 12 bytes, per frame its
    duration, and the frame data to the end of the file. raw: the file (ram_base None) or the bank in RAM at ram_base
    (offsets made absolute; size: the file's size)."""
    knba = 0x10
    nseq, nframes = struct.unpack_from("<HH", raw, knba + 8)
    seq, frames, data = struct.unpack_from("<III", raw, knba + 0x0C)
    if ram_base is not None:
        seq, frames, data = seq - ram_base, frames - ram_base, data - ram_base
    else:
        seq, frames, data = seq + knba + 8, frames + knba + 8, data + knba + 8
    size = size or len(raw)
    if not (0 <= seq < size and 0 <= frames < size and 0 <= data < size <= len(raw)):
        return None
    out = b"".join(raw[seq + 16 * k:seq + 16 * k + 12] for k in range(nseq))
    out += b"".join(raw[frames + 8 * k + 4:frames + 8 * k + 6] for k in range(nframes))
    return (nseq, out + raw[data:size])


def run_anims(args):
    """A free battle sampled every 2 frames: state, HP and the animation sequence of each fighter."""
    g = open_base(args, "anims-work")
    log, fighters, holders = [], [], {}
    try:
        g.write(first_record(g), args.species if args.species is not None else 50)
        g.run(300)
        seen = start_free_battle(g, args.team)
        g.run(600)
        battle = g.u32(BATTLE_STATE)
        ram = b"".join(g.read(0x02000000 + o, 0x10000) for o in range(0, 0x400000, 0x10000))
        for k in range(6):
            f = g.u32(battle + 0x5E50 + 4 * k)
            if not 0x02000000 <= f < 0x02400000:
                continue
            species = (g.u32(f + 0x14) - SPECIES_TABLE) // SPECIES_SIZE
            name_at = g.u32(SPECIES_TABLE + SPECIES_SIZE * species + 4)
            base = g.read(name_at, 32).split(b"\0")[0].decode()
            with open(os.path.join(ROOT, "extract", "files", "digimon", base + "_main.nanr"), "rb") as fh:
                raw = fh.read()
            fighters.append({"slot": k, "at": f, "species": species, "sprite": base, "want": nanr_fields(raw),
                             "size": len(raw),
                             "player": g.u32(f + 0x10) == first_record(g)})
        banks = {}
        p = ram.find(b"RNAN")
        while p >= 0:
            if ram[p + 0x10:p + 0x14] == b"KNBA":
                matched = [fi for fi in fighters if nanr_fields(ram[p:p + fi["size"]], 0x02000000 + p, fi["size"])
                           == fi["want"]]
                if len(matched) == 1:  # a bank two fighters share would tell neither apart
                    seq = struct.unpack_from("<I", ram, p + 0x10 + 0x0C)[0]
                    banks[seq] = (matched[0]["slot"], matched[0]["want"][0])
            p = ram.find(b"RNAN", p + 4)
        for o in range(0, len(ram) - 3, 4):
            w = struct.unpack_from("<I", ram, o)[0]
            for seq, (slot, nseq) in banks.items():
                if seq <= w < seq + 16 * nseq and (w - seq) % 16 == 0:
                    holders.setdefault(slot, []).append((0x02000000 + o, seq))
        end = g.frame + 9000
        while g.frame < end:
            g.run(2)
            row = {"frame": g.frame, "count": s32(g.u32(battle + 0x5EC8)), "phase": g.u32(battle + 0x5ECC),
                   "minutes": g.u32(MINUTES)}
            for fi in fighters:
                f, record = fi["at"], g.u32(fi["at"] + 0x10)
                anims = []
                for at, seq in holders.get(fi["slot"], []):
                    w = g.u32(at)
                    anims.append((w - seq) // 16 if seq <= w < seq + 0x1000 else None)
                row[fi["slot"]] = {"state": s32(g.u32(f + 0x17C)), "action": s32(g.u32(f + 0x168)),
                                   "reaction": s32(g.u32(f + 0x84)), "anims": anims,
                                   "hp": s32(g.u32(record + 0x58)) if 0x02000000 <= record < 0x02400000 else None}
            log.append(row)
            if RESULT in g.overlay():
                break
    finally:
        code = g.close()
    for fi in fighters:
        fi.pop("want")
        fi.pop("size")
    doc = {"seen": seen, "fighters": fighters, "holders": {str(k): v for k, v in holders.items()}, "log": log}
    with open(args.out, "w") as f:
        json.dump(doc, f)
    summary = anim_summary(doc)
    print(json.dumps(summary, indent=1))
    print("the game ended with", code)
    return 0 if all(fi["slot"] in holders for fi in fighters) and code == 0 else 1


def anim_summary(doc):
    """Per fighter and holder: which animation each state showed (counts), and the anims right after a hit and at the
    end."""
    out = []
    log = doc["log"]
    for fi in doc["fighters"]:
        slot = fi["slot"]
        n = len(doc["holders"].get(str(slot), []))
        for h in range(n):
            by_state, hits, last = {}, [], None
            for i, row in enumerate(log):
                r = row[str(slot)] if str(slot) in row else row[slot]
                a = r["anims"][h]
                key = "%d/%d" % (r["state"], r["action"])
                by_state.setdefault(key, {}).setdefault(str(a), 0)
                by_state[key][str(a)] += 1
                if last is not None and r["hp"] is not None and last["hp"] is not None and r["hp"] < last["hp"]:
                    hits.append({"frame": row["frame"], "damage": last["hp"] - r["hp"], "state": r["state"],
                                 "anim": a})
                last = r
            end = log[-1][str(slot)] if log and str(slot) in log[-1] else (log[-1][slot] if log else None)
            out.append({"slot": slot, "species": fi["species"], "sprite": fi["sprite"], "player": fi["player"],
                        "holder": h, "by_state": by_state, "hits": hits[:8], "end": end})
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("mode", choices=["hits", "check", "moves", "menu", "levels", "timeup", "clock", "anims",
                                    "rewards", "event"])
    p.add_argument("--hp", default="30000/30000:30000/30000")
    p.add_argument("--native")
    p.add_argument("--species", type=int)
    p.add_argument("--team", type=int, choices=[1, 3], default=1)
    p.add_argument("--record")
    p.add_argument("--shot")
    p.add_argument("--capture")
    p.add_argument("--rom")
    p.add_argument("--input", action="append")
    p.add_argument("--save")
    p.add_argument("--writes")
    p.add_argument("--rtc", default="2000-01-01T00:00:00")
    p.add_argument("--frames", type=int)
    p.add_argument("--port", type=int, default=3333)
    p.add_argument("--out")
    p.add_argument("--suite", action="store_true")
    args = p.parse_args()
    if args.mode == "hits" and args.suite:
        sys.exit(run_suite(args))
    if args.mode == "check":
        sys.exit(check(args.out))
    if args.mode == "moves":
        sys.exit(run_moves(args))
    if args.mode == "menu":
        sys.exit(run_menu(args))
    if args.mode == "levels":
        sys.exit(run_levels(args))
    if args.mode == "anims":
        sys.exit(run_anims(args))
    if args.mode == "rewards":
        sys.exit(run_rewards(args))
    if args.mode == "event":
        sys.exit(run_event(args))
    if args.mode in ("timeup", "clock"):
        sys.exit(run_fights(args))
    sys.exit(run_hits(args))


if __name__ == "__main__":
    main()
