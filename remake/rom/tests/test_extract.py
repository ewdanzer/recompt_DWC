#!/usr/bin/env python3
"""remake-extract's output for the slice's Digimon: the base layer data/species.json, the sheet in 1x and in xBRZ 4x, anim.json; the same
bytes on every run; a changed ROM refused.
    test_extract.py <remake-extract> <rom> <work folder>
"""
import json
import pathlib
import shutil
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from png_rgb import read_png  # noqa: E402

failures = 0


def check(ok, what):
    global failures
    print(("PASS " if ok else "FAIL ") + what)
    failures += not ok


FIELD = {"bom_flash": 5, "bom_nomal": 5, "bom_sleep": 5, "bom_stun": 5, "bullet_nomal": 3, "bullet_sleep": 3, "bullet_stun": 3,
         "decoy": 3, "decoy2": 3, "digicach": 5, "digilight": 1, "digilight2": 1, "digiprison": 8, "hugemine": 5,
         "niku_big": 5, "niku_nomal": 5, "niku_poison": 5, "niku_stun": 5, "smallmine": 5}  # animations of each


def main():
    extract, rom, work = sys.argv[1], pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3])
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    runs = []
    for name in ("a", "b"):
        out = work / name
        r = subprocess.run([extract, str(rom), str(out), "--species", "m007_botamon"], capture_output=True, text=True)
        check(r.returncode == 0, f"run {name} exits 0 ({r.stderr.strip()[:200]})")
        runs.append(out)
    a, b = runs
    sprite = a / "sprites" / "m007_botamon"
    layers = [a / "data" / f"{n}.json" for n in ("species", "evolutions", "facilities", "rules", "battle", "titles",
                                                         "hunt", "shop", "letters")]
    icons = sorted((a / "icons").glob("*.png"))
    looks_of = [a / "field" / n / f for n in FIELD for f in ("sheet.png", "sheet_hd.png", "anim.json")]
    files = layers + icons + looks_of + [sprite / "sheet.png", sprite / "sheet_hd.png", sprite / "anim.json"]
    check(all(f.is_file() for f in files),
          "data/{species,evolutions,facilities,rules,battle,titles,hunt,shop,letters}.json, sheet.png, sheet_hd.png and anim.json exist")
    check(not (a / "species.json").exists(), "no species.json of the old format at the top")
    if not all(f.is_file() for f in files):
        return 1

    layer = json.loads((a / "data" / "species.json").read_text())
    head = {k: layer.get(k) for k in ("layer", "format", "extractor")}
    check(head == {"layer": "base", "format": 1, "extractor": 12}, f"a base layer of format 1, extractor 12 ({head})")
    species = layer.get("species", [])
    check(len(species) == 228, f"data/species.json lists the 228 entries ({len(species)})")
    botamon = {"id": "botamon", "index": 14, "name": "BOTAMON", "sprite_base": "m007_botamon", "stage": 1,
               "care": {"max_satiety": 6}, "deadline": 1440, "size": 12,
               "stat_levels": {"hp": 1, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0,
                               "heat": 1, "cold": 0, "thunder": 0, "light": 0, "darkness": 0}}
    check(len(species) > 14 and species[14] == botamon, f"entry 14 is Botamon ({species[14] if species else None})")

    heads = {n: {k: json.loads(f.read_text()).get(k) for k in ("layer", "extractor")}
             for n, f in zip(("evolutions", "facilities", "rules", "battle", "titles", "hunt", "shop", "letters"), layers[1:])}
    check(all(h == {"layer": "base", "extractor": 12} for h in heads.values()),
          f"evolutions, facilities, rules, battle, titles, hunt, shop and letters are base layers of extractor 12 ({heads})")
    evolutions = json.loads(layers[1].read_text()).get("evolutions", [])
    from_botamon = [(e["to"], e["priority"], e["default"]) for e in evolutions if e["from"] == "botamon"]
    check(len(evolutions) == 477 and from_botamon == [("tokomon", 30, False), ("pagumon", 20, False), ("koromon", 10, True)],
          f"477 evolutions; Botamon's are Tokomon, Pagumon, then Koromon by default ({len(evolutions)}, {from_botamon})")
    facilities = json.loads(layers[2].read_text()).get("facilities", [])
    check(len(facilities) == 37 and [facilities[k]["id"] for k in (0, 28, 35)] == ["empty_lot", "infirmary", "waiting_room"],
          f"37 facility kinds under their own names ({len(facilities)})")
    infirmary = facilities[15] if len(facilities) > 15 else {}
    check(infirmary.get("timed") == [{"every": 2, "kind": "hp", "amount": 8},
                                         {"every": 6, "kind": "stress", "amount": -1}],
          f"the Mini Infirmary heals 8 HP every 2 ticks and takes 1 of stress every 6 ({infirmary.get('timed')})")
    battle = json.loads(layers[4].read_text())
    check(len(battle.get("levels", [])) == 27 and len(battle.get("support", [])) == 30,
          "battle: 27 level rows and 30 SP")
    titles = json.loads(layers[5].read_text())
    check(len(titles.get("titles", [])) == 62 and len(titles.get("free_battle", {}).get("models", [])) == 120,
          "titles: 62 titles and 120 free battle models")
    events = titles.get("events", [])
    check([e.get("id") for e in events] == ["event_qualifiers", "event_championship"] and
          [len(e["rounds"]) for e in events] == [3, 5], "titles: the qualifiers (3 rounds) and the championship (5)")
    with_battle = [s["id"] for s in species if "battle" in s]
    check("botamon" not in with_battle and "koromon" in with_battle and "agumon" in with_battle,
          f"the species with moves have battle; Botamon has none ({len(with_battle)})")
    rules = json.loads(layers[3].read_text())
    check(rules.get("extension_by_stage", [None] * 2)[1] == 5760 and len(rules.get("stat_table", [])) == 25,
          "rules: an extended Baby I gets 5760, 25 rows of stats")

    records = json.loads(layers[7].read_text())["records"]
    check([f.name for f in icons] == [f"{r['index']:03d}.png" for r in records], f"an icon for each of the shop's records ({len(icons)})")
    looks = {f.name: read_png(f) for f in icons}
    groups = {(r["group"], r["sub"] == 4 and r["group"] == 2): set() for r in records}
    for r in records:
        groups[(r["group"], r["sub"] == 4 and r["group"] == 2)].add(looks[f"{r['index']:03d}.png"][:2])
    check(all(len(sizes) == 1 for sizes in groups.values()), f"the icons of a group have one size ({groups})")
    check(len({f.read_bytes() for f in icons}) == len(icons), "no two icons are the same")
    check(all(any(row[i] for row in p[3] for i in range(3, len(row), 4)) and p[2] == 4 for p in looks.values()), "none is empty")

    field = {d.name: d for d in (a / "field").glob("*")}
    check(sorted(field) == sorted(FIELD), f"what the hunt's items look like on the field ({sorted(field)})")
    for name, d in field.items():
        look = json.loads((d / "anim.json").read_text())
        w, h, _, _ = read_png(d / "sheet.png")
        size = read_png(d / "sheet_hd.png")[:2]
        good = (len(look["animations"]) == FIELD.get(name) and size == (4 * w, 4 * h) and "battle" not in look
                and all(c["x"] + c["w"] <= w and c["y"] + c["h"] <= h for c in look["cells"]))
        if not good:
            check(False, f"field/{name}")

    w, h, _, _ = read_png(sprite / "sheet.png")
    hw, hh, channels, rows = read_png(sprite / "sheet_hd.png")
    check((hw, hh) == (4 * w, 4 * h), f"sheet_hd is 4x the sheet ({w}x{h} -> {hw}x{hh})")
    alphas = {row[i] for row in rows for i in range(3, len(row), 4)} if channels == 4 else set()
    check(alphas == {0, 255}, f"sheet_hd's alpha is only 0 and 255 ({sorted(alphas)[:6]})")

    anim = json.loads((sprite / "anim.json").read_text())
    check(anim.get("scale_hd") == 4, "anim.json: scale_hd 4")
    check(anim.get("battle") == {"idle": 0, "walk": 2, "attack": 3, "special": 8, "hurt": 5, "down": 15, "win": 30},
          f"anim.json: the battle's animations ({anim.get('battle')})")
    cells, animations = anim.get("cells", []), anim.get("animations", [])
    check(len(cells) == 65 and len(animations) == 40, f"anim.json: 65 cells, 40 animations ({len(cells)}, {len(animations)})")
    inside = all(c["x"] + c["w"] <= w and c["y"] + c["h"] <= h for c in cells)
    check(inside and all({"x", "y", "w", "h", "origin_x", "origin_y"} <= c.keys() for c in cells),
          "every cell has x, y, w, h, origin_x, origin_y inside the sheet")
    check(animations and animations[0]["frames"][0] == {"cell": 0, "duration": 31},
          f"the first animation starts with cell 0 for 31 frames ({animations[0]['frames'][0] if animations else None})")

    same = all((a / f.relative_to(a)).read_bytes() == (b / f.relative_to(a)).read_bytes() for f in files)
    check(same, "two runs write the same bytes")

    # An egg has two animations and never fights: poses it does not have would make the game refuse its art.
    subprocess.run([extract, str(rom), str(a.parent / "egg"), "--species", "e001_digitama"], capture_output=True)
    egg = json.loads((a.parent / "egg" / "sprites" / "e001_digitama" / "anim.json").read_text())
    check(len(egg["animations"]) == 2 and "battle" not in egg, f"an egg has no battle animations ({egg.get('battle')})")

    # The icons are written once: a later run, for another sprite, only fills in what is missing.
    before = {f: f.stat().st_mtime_ns for f in icons[1:]}
    first = icons[0].read_bytes()
    icons[0].unlink()
    subprocess.run([extract, str(rom), str(a), "--species", "m007_botamon"], capture_output=True)
    check(icons[0].is_file() and icons[0].read_bytes() == first and all(f.stat().st_mtime_ns == t for f, t in before.items()),
          "a later run writes only the icon that is missing")

    # Another process reads the cache while it is written again (the farm extracts in the background): always whole files.
    whole = {f: f.read_bytes() for f in files}
    torn, reads = set(), 0
    for _ in range(4):
        run = subprocess.Popen([extract, str(rom), str(a), "--species", "m007_botamon"], stdout=subprocess.DEVNULL)
        while run.poll() is None:
            for f, data in whole.items():
                reads += 1
                if f.read_bytes() != data:
                    torn.add(f.name)
    left = sorted(f.name for f in a.rglob("*") if f.is_file() and f not in whole)
    check(reads > 0 and not torn, f"files are whole while they are written again ({reads} reads, torn: {sorted(torn)})")
    check(not left, f"and nothing else is left in the cache ({left})")

    bad = work / "changed.nds"
    shutil.copy(rom, bad)
    with open(bad, "r+b") as f:
        f.seek(0x20)
        arm9 = int.from_bytes(f.read(4), "little")
        f.seek(arm9 + 0x1000)
        byte = f.read(1)[0]
        f.seek(arm9 + 0x1000)
        f.write(bytes([byte ^ 0xFF]))
    r = subprocess.run([extract, str(bad), str(work / "c"), "--species", "m007_botamon"], capture_output=True, text=True)
    bad.unlink()
    check(r.returncode == 2 and "ARM9" in r.stderr, f"a changed ARM9 is refused with code 2 ({r.returncode}: {r.stderr.strip()[:120]})")
    check(not (work / "c" / "species.json").exists(), "nothing is written for a refused ROM")

    print("extract: " + ("all checks passed" if not failures else f"{failures} check(s) failed"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
