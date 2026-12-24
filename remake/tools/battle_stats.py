"""The battle's statistics on the port (docs/plano-remake-batalha.md, task 15; docs/desenho-remake-batalha.md,
"Movimento, alvo e ritmo"): six match-ups with numbers invented here, each fought from the slice save with 20 seeds
against the day's first team of the format. A seed is the starting place of draw channel 216, the battle's only one
(docs/rom-facts.md "Sorteio"), written when the battle opens: the clock's seed (--rtc) does not reach the battle,
which drew the same with the clock at 00:00:01, 00:00:02 and 00:00:03. The player's Digimon is written as the ToyAgumon (50) at the base; when
the battle opens, both sides' records get the nine battle levels, HP, TP and the nature, the fighters the strategy and
the battle state the field. For each battle: the winner and the counter's frames (battle state + 0x5EC8 when it
stopped, "Tempo"), the teams as the battle had them (species, SP, slot) and every change of a record's HP, seen every
5 frames as [counter, side, slot, change] (for the calibration: when the first hit lands and how often). remake/core/tests/battle_stats.cpp fights
the same match-ups in the core and compares.

    python3 -I remake/tools/battle_stats.py [--native N] [--rom R] [--save F] [--seeds 20] [--only NAME] [--jobs 3]
                                             [--out build/battle/stats_port.json]

Exits 77 without the ROM, dwc-native or the slice save; 1 if a battle did not start or end.
"""
import argparse
import json
import os
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "remake", "tools"))
import battle_probe as bp  # noqa: E402

FIGHTERS, COUNTER, FIELD = 0x5E50, 0x5EC8, 0x1F14C  # battle state: fighter pointers (12 per side, 4 per slot),
# the counter and the field (rom-facts "Luta"; the pointer table found by scanning the RAM for the records' addresses)
STRATEGY, SP = 0x18, (0x134, 0x138)                 # the fighter's strategy; the record's two SP
# the draws' state (arm9:0x0204265C: the struct at *0x020426BC holds the channels' places at +4 and bases at +8);
# channel 216's place, 0 to 102, is the index into the fixed table of 103 numbers
CHANNEL_216_PLACE = 0x0210CAE4 + 4 * 216
TOYAGUMON = 50
# The day's list depends on the seed (it is drawn from the clock's draws): the first single and the first triple are
# written at the base so that every seed meets the same teams, the slice's with the default clock (templates 468 and
# 463, 465, 465: a Tunomon; a Mochimon and two Pagumon). rom-facts "Luta livre": the list's bytes are template - 456.
FIRST_SINGLE, FIRST_TRIPLE = 468, (463, 465, 465)


def fighter(levels=(12, 12, 12, 12, 6, 6, 6, 6, 6), hp=1500, tp=200, strategy=1, nature=0):
    """One side's Digimon: the nine levels in the record's order (attack, defense, wisdom, speed, then the AP of heat,
    cold, darkness, light and thunder), HP and TP (also the maxima), the strategy as the original numbers it (0 more
    specials, 1 more normals, 2 more SP; rom-facts "Escolha da ação") and the nature (0 to 7)."""
    return {"levels": list(levels), "hp": hp, "tp": tp, "strategy": strategy, "nature": nature}


# The field: 0 is neutral for every type (rom-facts "Luta", the field table); 6 favours type 6, the ToyAgumon's, and
# leaves type 1, the day's first single's (the Tunomon of the slice save), alone.
MATCHUPS = [
    {"name": "mirror", "format": 1, "field": 0, "player": [fighter()], "opponents": [fighter()]},
    {"name": "attack_up", "format": 1, "field": 0, "strong": "player",
     "player": [fighter(levels=(18, 12, 12, 12, 6, 6, 6, 6, 6))], "opponents": [fighter()]},
    {"name": "one_against_three", "format": 3, "field": 0,
     "player": [fighter(levels=(16, 16, 14, 12, 8, 8, 8, 8, 8), hp=3600, tp=400)],
     "opponents": [fighter(hp=1200), fighter(hp=1200), fighter(hp=1200)]},
    {"name": "special_vs_normal", "format": 1, "field": 0,
     "player": [fighter(tp=600, strategy=0)], "opponents": [fighter(tp=600, strategy=1)]},
    {"name": "field_for", "format": 1, "field": 6, "strong": "player", "player": [fighter()],
     "opponents": [fighter()]},
    {"name": "long", "format": 1, "field": 0,
     "player": [fighter(levels=(8, 24, 12, 12, 24, 24, 24, 24, 24), hp=3000)],
     "opponents": [fighter(levels=(8, 24, 12, 12, 24, 24, 24, 24, 24), hp=3000)]},
]


def fighters_of(g, battle):
    """The fighters' addresses by side and slot (0 where the slot is empty)."""
    return [[g.u32(battle + FIGHTERS + 12 * side + 4 * slot) for slot in range(3)] for side in (0, 1)]


def write(g, f, spec):
    record = g.u32(f + 0x10)
    for k, level in enumerate(spec["levels"]):
        g.write(record + bp.LEVELS + 4 * k, level)
    g.write(record + 0x60, spec["hp"])
    g.write(record + 0x58, spec["hp"])
    g.write(record + 0x64, spec["tp"])
    g.write(record + 0x5C, spec["tp"])
    g.write(record + 0x18, spec["nature"])
    g.write(f + STRATEGY, spec["strategy"])
    return record


def write_byte(g, address, value):
    word = g.u32(address & ~3)
    shift = 8 * (address & 3)
    g.write(address & ~3, word & ~(0xFF << shift) | (value & 0xFF) << shift)


def same_teams(g):
    lineup = g.u32(bp.STATE) + bp.LINEUP
    write_byte(g, lineup + 1, FIRST_SINGLE - bp.LINEUP_BASE)
    for k, template in enumerate(FIRST_TRIPLE):
        write_byte(g, lineup + 0x0C + k, template - bp.LINEUP_BASE)


def one(args, matchup, seed):
    """One battle of a match-up with one seed: what the core needs to fight it again, and how it ended."""
    name = f"stats-{matchup['name']}-{seed}"
    g = bp.open_base(args, name)
    out = {"seed": seed}
    try:
        g.write(bp.first_record(g), TOYAGUMON)
        same_teams(g)
        g.run(300)
        seen = bp.start_free_battle(g, matchup["format"])
        out["started"] = seen["started"]
        if not seen["started"]:
            return out
        battle = g.u32(bp.BATTLE_STATE)
        for _ in range(60):  # the fighters exist some frames after the overlay
            slots = fighters_of(g, battle)
            if any(slots[0]) and any(slots[1]):
                break
            g.run(5)
        # the opening (rom-facts "Tempo") keeps the counter still: the writes land before the strategy is settled
        teams, watched = [], []
        for side, specs in ((0, matchup["player"]), (1, matchup["opponents"])):
            present = [(slot, f) for slot, f in enumerate(slots[side]) if f]
            if len(present) != len(specs):
                out["error"] = f"side {side}: {len(present)} fighters, the match-up has {len(specs)}"
                return out
            team = []
            for (slot, f), spec in zip(present, specs):
                record = write(g, f, spec)
                team.append({"slot": slot, "species": g.u32(record), "sp": [g.u32(record + o) for o in SP]})
                watched.append([side, slot, record, spec["hp"]])
            teams.append(team)
        g.write(battle + FIELD, matchup["field"])
        g.write(CHANNEL_216_PLACE, seed * 5 % 103)
        out["teams"] = teams
        out["counter_at_start"] = g.u32(battle + COUNTER)
        counter, changes = 0, []
        for k in range(2000):  # the clock's 7 200 frames, the opening and the fall, in steps of 5
            if k % 5 == 0 and bp.BATTLE not in g.overlay():
                break
            now = g.u32(battle + COUNTER)
            counter = max(counter, now)
            for w in watched:
                hp = g.u32(w[2] + 0x58)
                if hp != w[3]:
                    changes.append([now, w[0], w[1], hp - w[3]])
                    w[3] = hp
            g.run(5)
        out["changes"] = changes
        out["result"] = bp.until(g, bp.RESULT, 3000)
        out["won"] = g.u32(g.u32(bp.STATE) + 0xCF4) != 0
        out["counter"] = counter
    finally:
        out["exit"] = g.close()
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--native")
    p.add_argument("--rom")
    p.add_argument("--save")
    p.add_argument("--seeds", type=int, default=20)
    p.add_argument("--only")
    p.add_argument("--jobs", type=int, default=3)  # at most three games at a time
    p.add_argument("--out", default=os.path.join(ROOT, "build", "battle", "stats_port.json"))
    args = p.parse_args()
    rom = args.rom or os.path.join(ROOT, "rom", "YDIE.nds")
    native = args.native or os.path.join(ROOT, "build", "dev", "dwc-native")
    save = args.save or os.path.join(ROOT, "build", "dev", "remake", "slice.sav")
    for path in (rom, native, save):
        if not os.path.exists(path):
            print("skipped:", path, "not found")
            sys.exit(77)
    chosen = [m for m in MATCHUPS if not args.only or m["name"] == args.only]
    jobs = [(m, s) for m in chosen for s in range(1, args.seeds + 1)]
    with ThreadPoolExecutor(max_workers=max(1, min(args.jobs, 3))) as pool:
        results = list(pool.map(lambda job: one(args, *job), jobs))
    doc = {"matchups": []}
    bad = 0
    for m in chosen:
        runs = [r for (mm, _), r in zip(jobs, results) if mm is m]
        bad += sum(1 for r in runs if not r.get("result") or r.get("error"))
        won = sum(1 for r in runs if r.get("won"))
        counters = sorted(r.get("counter", 0) for r in runs)
        print(f"{m['name']}: {len(runs)} battles, the player won {won}; median counter "
              f"{counters[len(counters) // 2] if counters else 0}", flush=True)
        doc["matchups"].append(dict(m, runs=runs))
    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    with open(args.out, "w") as f:
        json.dump(doc, f)
        f.write("\n")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
