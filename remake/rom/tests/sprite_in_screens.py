#!/usr/bin/env python3
"""The sprite decoder against the recompiled game: decodes every cell of m007_botamon (remake-extract cells), takes
60 shots of the base in a row (the slice save continued by tests/scenarios/continue_to_base.txt, frames 1951 to
2010, through dwc-native --control) and looks for a cell that appears in a shot exactly: every opaque pixel equal in
5 bits a channel, mirrored or not.
    sprite_in_screens.py <dwc-native> <rom> <slice.sav> <remake-extract> <work folder> [sprite base]
(another sprite base, of a Digimon that is not on the farm, shows that the check can fail.)
Exit 0: a cell was found; 1: none; 77: no slice save (skipped).
"""
import os
import pathlib
import shutil
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from png_rgb import read_png  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[3]


def five_bit_pixels(path):
    """The opaque pixels of a cell as (x, y, (r, g, b)) in 5 bits, and its size."""
    width, height, channels, rows = read_png(path)
    pixels = []
    for y, row in enumerate(rows):
        for x in range(width):
            p = row[x * channels:(x + 1) * channels]
            if channels == 4 and p[3] == 0:
                continue
            pixels.append((x, y, (p[0] >> 3, p[1] >> 3, p[2] >> 3)))
    return width, height, pixels


def screen(path):
    width, height, channels, rows = read_png(path)
    grid = [[(row[x * channels] >> 3, row[x * channels + 1] >> 3, row[x * channels + 2] >> 3) for x in range(width)]
            for row in rows]
    where = {}
    for y, line in enumerate(grid):
        for x, c in enumerate(line):
            where.setdefault(c, []).append((x, y))
    return width, height, grid, where


def find(cell, shot):
    width, height, pixels = cell
    sw, sh, grid, where = shot
    if len(pixels) < 16:
        return None  # too small to mean anything
    for mirrored in (False, True):
        points = [((width - 1 - x) if mirrored else x, y, c) for x, y, c in pixels]
        ax, ay, color = points[0]
        for x, y in where.get(color, ()):
            left, top = x - ax, y - ay
            if left < 0 or top < 0 or left + width > sw or top + height > sh:
                continue
            if all(grid[top + py][left + px] == c for px, py, c in points):
                return left, top, mirrored
    return None


def main():
    dwc_native, rom, save, extract, work = sys.argv[1:6]
    global SPECIES
    SPECIES = sys.argv[6] if len(sys.argv) > 6 else "m007_botamon"
    work = pathlib.Path(work)
    if not os.path.isfile(save):
        print(f"skipped: no slice save at {save}")
        return 77
    shutil.rmtree(work, ignore_errors=True)
    (work / "shots").mkdir(parents=True)
    subprocess.run([extract, "cells", rom, SPECIES, str(work / "cells")], check=True)
    cells = {p.name: five_bit_pixels(p) for p in sorted((work / "cells").glob("*.png"))}

    shutil.copy(save, work / "save.sav")  # the game writes to its save: never the original
    game = subprocess.Popen([dwc_native, rom, "--headless", "--control", "--save", str(work / "save.sav"),
                             "--input", str(ROOT / "tests" / "scenarios" / "continue_to_base.txt")],
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)

    def ask(line):
        game.stdin.write(line + "\n")
        game.stdin.flush()
        while True:
            reply = game.stdout.readline()
            if not reply:
                raise RuntimeError(f"dwc-native ended while answering {line!r}")
            if reply.startswith("> "):
                if reply.startswith("> error"):
                    raise RuntimeError(reply.strip())
                return reply[2:].strip()

    try:
        frame = ask("run 1950")
        for i in range(60):
            path = work / "shots" / f"{i:02d}.png"
            ask(f"shot {path}")
            shot = screen(path)
            for name, cell in cells.items():
                hit = find(cell, shot)
                if hit:
                    print(f"{SPECIES} {name} in shot {i} ({frame}) at {hit[:2]}{' mirrored' if hit[2] else ''}")
                    return 0
            frame = ask("run 1")
    finally:
        game.stdin.close()
        game.wait(timeout=30)
    print(f"no cell of {SPECIES} found in 60 shots")
    return 1


if __name__ == "__main__":
    sys.exit(main())
