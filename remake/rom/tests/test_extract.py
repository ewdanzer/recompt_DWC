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
    layers = [a / "data" / f"{n}.json" for n in ("species", "evolutions", "facilities", "rules")]
    files = layers + [sprite / "sheet.png", sprite / "sheet_hd.png", sprite / "anim.json"]
    check(all(f.is_file() for f in files),
          "data/{species,evolutions,facilities,rules}.json, sheet.png, sheet_hd.png and anim.json exist")
    check(not (a / "species.json").exists(), "no species.json of the old format at the top")
    if not all(f.is_file() for f in files):
        return 1

    layer = json.loads((a / "data" / "species.json").read_text())
    head = {k: layer.get(k) for k in ("layer", "format", "extractor")}
    check(head == {"layer": "base", "format": 1, "extractor": 3}, f"a base layer of format 1, extractor 3 ({head})")
    species = layer.get("species", [])
    check(len(species) == 228, f"data/species.json lists the 228 entries ({len(species)})")
    botamon = {"id": "botamon", "index": 14, "name": "BOTAMON", "sprite_base": "m007_botamon", "stage": 1,
               "care": {"max_satiety": 6}, "deadline": 1440, "size": 12,
               "stat_levels": {"hp": 1, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0,
                               "heat": 1, "cold": 0, "thunder": 0, "light": 0, "darkness": 0}}
    check(len(species) > 14 and species[14] == botamon, f"entry 14 is Botamon ({species[14] if species else None})")

    heads = {n: {k: json.loads(f.read_text()).get(k) for k in ("layer", "extractor")}
             for n, f in zip(("evolutions", "facilities", "rules"), layers[1:])}
    check(all(h == {"layer": "base", "extractor": 3} for h in heads.values()),
          f"evolutions, facilities and rules are base layers of extractor 3 ({heads})")
    evolutions = json.loads(layers[1].read_text()).get("evolutions", [])
    from_botamon = [(e["to"], e["priority"], e["default"]) for e in evolutions if e["from"] == "botamon"]
    check(len(evolutions) == 477 and from_botamon == [("tokomon", 30, False), ("pagumon", 20, False), ("koromon", 10, True)],
          f"477 evolutions; Botamon's are Tokomon, Pagumon, then Koromon by default ({len(evolutions)}, {from_botamon})")
    facilities = json.loads(layers[2].read_text()).get("facilities", [])
    check(len(facilities) == 37 and facilities[0]["id"] == "empty_lot",
          f"37 facility kinds, the first is empty_lot ({len(facilities)})")
    rules = json.loads(layers[3].read_text())
    check(rules.get("extension_by_stage", [None] * 2)[1] == 5760 and len(rules.get("stat_table", [])) == 25,
          "rules: an extended Baby I gets 5760, 25 rows of stats")

    w, h, _, _ = read_png(sprite / "sheet.png")
    hw, hh, channels, rows = read_png(sprite / "sheet_hd.png")
    check((hw, hh) == (4 * w, 4 * h), f"sheet_hd is 4x the sheet ({w}x{h} -> {hw}x{hh})")
    alphas = {row[i] for row in rows for i in range(3, len(row), 4)} if channels == 4 else set()
    check(alphas == {0, 255}, f"sheet_hd's alpha is only 0 and 255 ({sorted(alphas)[:6]})")

    anim = json.loads((sprite / "anim.json").read_text())
    check(anim.get("scale_hd") == 4, "anim.json: scale_hd 4")
    cells, animations = anim.get("cells", []), anim.get("animations", [])
    check(len(cells) == 65 and len(animations) == 40, f"anim.json: 65 cells, 40 animations ({len(cells)}, {len(animations)})")
    inside = all(c["x"] + c["w"] <= w and c["y"] + c["h"] <= h for c in cells)
    check(inside and all({"x", "y", "w", "h", "origin_x", "origin_y"} <= c.keys() for c in cells),
          "every cell has x, y, w, h, origin_x, origin_y inside the sheet")
    check(animations and animations[0]["frames"][0] == {"cell": 0, "duration": 31},
          f"the first animation starts with cell 0 for 31 frames ({animations[0]['frames'][0] if animations else None})")

    same = all((a / f.relative_to(a)).read_bytes() == (b / f.relative_to(a)).read_bytes() for f in files)
    check(same, "two runs write the same bytes")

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
