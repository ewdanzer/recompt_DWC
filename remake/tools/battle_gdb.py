"""Runs inside gdb-multiarch, attached to ydie-capture --gdb-port (melonDS's stub): one JSON line per call of the
battle's damage function, ov019:0x0211C468 [A] (docs/rom-facts.md, "Luta (ov019)").

remake/tools/battle_probe.py starts it with BATTLE_CFG set:
    {"port": 3333, "out": "build/battle/hits.jsonl", "probe_word": <first word of ov019 in the slot>,
     "writes": [{"at": "record"|"fighter"|"state", "side": "player"|"opponent"|"all", "offset": <offset>,
                 "value": <word>}, ...]}
A record write (the default) goes into each Digimon's record the first time the damage function sees it; a fighter
write into the fighter's battle object, and a state write into the battle state (*0x02139AC0), at every call, just
before it is read (the field is state + 0x1F14C, the adjustment state + 0x4846C, the buffs fighter + 0x160 and
+ 0x158).
The probe word is read from the player's extract/ at run time; nothing of the game is written here. The first line of
the output holds the battle's tables as the game has them in RAM ("tables"); each later line is one call ("hit").

Each call is read at its entry (the two fighters, the move, the field and the adjustment), the channel-216 draws are
read where each of the four calls of arm9:0x0204265C inside it returns, and the target's HP where the caller gets
control back. Every breakpoint first checks that ov019 is the overlay in the slot.
"""
import json

import gdb  # noqa: F401  (provided by gdb)

SLOT = 0x02112D80
DAMAGE = 0x0211C468
# return addresses of the calls of arm9:0x0204265C(216) inside the damage function, in the order they run
DRAW_SITES = {0x0211C77C: "crit", 0x0211C7A8: "variation", 0x0211CCE0: "reaction", 0x0211CE48: "status"}
CALLER_RETURNS = (0x0212446C, 0x02125520, 0x0212553C)  # after each `bl 0x0211C468` of ov019
# literals of the damage function: the battle state's holder and the tables
STATE_HOLDER, LEVELS, CRIT, FIELDS, STATUS_ALT, STATUS = 0x0211D140, 0x0211D134, 0x0211D14C, 0x0211D148, 0x0211D174, 0x0211D178
SPECIES_TABLE, SPECIES_SIZE = 0x020C1978, 0x84
GAME = 0x02103468  # the global state: +0xCE0 the battle kind (1 title, 2 free battle), +0xCE8 the title

CFG = BATTLE_CFG  # noqa: F821  (set by battle_probe.py before this file runs)
inferior = gdb.selected_inferior()
out = open(CFG["out"], "w")
pending = []          # calls entered and not returned yet
written = set()       # record addresses the writes were applied to
counts = {"hits": 0, "unknown_caller": 0}


def mem(address, size):
    return inferior.read_memory(address, size).tobytes()


def u32(address):
    return int.from_bytes(mem(address, 4), "little")


def s32(address):
    value = u32(address)
    return value - (1 << 32) if value & 0x80000000 else value


def u8(address):
    return mem(address, 1)[0]


def reg(name):
    return int(gdb.parse_and_eval("$" + name)) & 0xFFFFFFFF


def resident():
    return u32(SLOT) == CFG["probe_word"]


def state():
    return u32(u32(STATE_HOLDER))


def player_side(record):
    """The player's team in the game's global state: the first record's HP is at *0x02103468 + 0x1E21C
    (tests/check_title.py), records are 0x1D4 bytes (docs/rom-facts.md, "Ficha do Digimon"), three of them."""
    team = u32(0x02103468) + 0x1E21C - 0x58
    return team <= record < team + 3 * 0x1D4


def write_word(address, value):
    inferior.write_memory(address, int(value & 0xFFFFFFFF).to_bytes(4, "little"))


def apply_writes(record, f):
    side = "player" if player_side(record) else "opponent"
    first = record not in written
    written.add(record)
    for w in CFG.get("writes", []):
        if w["side"] not in (side, "all"):
            continue
        at = w.get("at", "record")
        if at == "record" and first:
            write_word(record + w["offset"], w["value"])
        elif at == "fighter":
            write_word(f + w["offset"], w["value"])


def fighter(f):
    record, species = u32(f + 0x10), u32(f + 0x14)
    apply_writes(record, f)
    return {"fighter": f, "record": record, "player": player_side(record),
            "species": (species - SPECIES_TABLE) // SPECIES_SIZE, "stage": s32(species + 0x0C),
            "type": s32(species + 0x44), "crit_level": u8(species + 0x3B),
            "levels": [s32(record + 0x8C + 4 * i) for i in range(9)],
            "buff": s32(f + 0x160), "buff2": s32(f + 0x158), "state": s32(f + 0x168), "reaction": s32(f + 0x84),
            "flag150": u8(f + 0x150), "x17c": s32(f + 0x17C),
            "hp": s32(record + 0x58), "tp": s32(record + 0x5C), "max_hp": s32(record + 0x60)}


def write_tables():
    out.write(json.dumps({"tables": {
        "levels": mem(u32(LEVELS), 27 * 16).hex(),
        "crit": [s32(u32(CRIT) + 4 * i) for i in range(4)],
        "fields": mem(u32(FIELDS), 32 * 11).hex(),
        "status": mem(u32(STATUS), 9 * 8).hex(),
        "status_alt": mem(u32(STATUS_ALT), 9 * 8).hex(),
    }}) + "\n")


class Entry(gdb.Breakpoint):
    def stop(self):
        if not resident():
            return False
        if counts["hits"] == 0 and not pending:
            write_tables()
        target, action = reg("r0"), reg("r1")
        attacker, move = u32(action + 0xE4), u32(action + 0x20)
        s = state()
        for w in CFG.get("writes", []):
            if w.get("at") == "state":
                write_word(s + w["offset"], w["value"])
        pending.append({
            "lr": reg("lr") & ~1,
            "target": fighter(target), "attacker": fighter(attacker),
            "move": {"address": move, "bytes": mem(move, 0x80).hex(), "kind": s32(move + 0x14),
                     "x18": s32(move + 0x18), "x46": s32(move + 0x46) & 0xFF, "power": u32(move + 0x4A) & 0xFFFF,
                     "class": s32(move + 0x50), "element": s32(move + 0x58), "status": s32(move + 0x5C)},
            "field": s32(s + 0x1F14C), "adjust": s32(s + 0x4846C), "battle_kind": s32(u32(GAME) + 0xCE0),
            "title": s32(u32(GAME) + 0xCE8), "draws": [], "draw_sites": []})
        return False


class Draw(gdb.Breakpoint):
    def stop(self):
        if resident() and pending:
            site = DRAW_SITES[reg("pc")]
            pending[-1]["draws"].append(reg("r0"))
            pending[-1]["draw_sites"].append(site)
            if site == "status":  # compared with r4, the chance from the table (ov019:0x0211CE48 [A])
                pending[-1]["status_chance"] = reg("r4")
        return False


class Return(gdb.Breakpoint):
    def stop(self):
        if not resident() or not pending:
            return False
        pc = reg("pc")
        while pending and pending[-1]["lr"] != pc:
            pending.pop()
            counts["unknown_caller"] += 1
        if pending:
            hit = pending.pop()
            hit["returned"] = reg("r0")
            hit["hp_after"] = s32(hit["target"]["record"] + 0x58)
            hit["tp_after"] = s32(hit["target"]["record"] + 0x5C)
            del hit["lr"]
            out.write(json.dumps({"hit": hit}) + "\n")
            out.flush()
            counts["hits"] += 1
        return False


gdb.execute("set pagination off")
gdb.execute("set confirm off")
gdb.execute("set architecture armv5te")
gdb.execute("set arm fallback-mode arm")
gdb.execute("set arm force-mode arm")
gdb.execute("target remote :%d" % CFG["port"])
Entry("*0x%08X" % DAMAGE, internal=True)
for site in DRAW_SITES:
    Draw("*0x%08X" % site, internal=True)
for site in CALLER_RETURNS:
    Return("*0x%08X" % site, internal=True)
try:
    gdb.execute("continue")
except gdb.error:
    pass  # the capture ran its frames and closed the connection
out.write(json.dumps({"summary": counts}) + "\n")
out.close()
