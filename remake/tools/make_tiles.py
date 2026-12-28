#!/usr/bin/env python3
"""Draws the farm's pixel art from code, with a fixed seed: original art, versioned in remake/game/art/ (nothing here
comes from the ROM). Running it again writes the same bytes. 32x32 tiles go to art/tiles/, the particles' sprites
(an 8x8 leaf, a 4x4 firefly) to art/particles/.
    python3 -I remake/tools/make_tiles.py [art folder]
"""
import pathlib
import random
import struct
import sys
import zlib

SIZE = 32


def png(path, pixels):
    """pixels: rows of (r, g, b, a)."""
    raw = b"".join(b"\0" + bytes(c for p in row for c in p) for row in pixels)
    width, height = len(pixels[0]), len(pixels)

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    data = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
    path.write_bytes(data)


def hexcolor(h):
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), 255)


def grid(color):
    return [[color] * SIZE for _ in range(SIZE)]


def grass(rng):
    shades = [hexcolor(h) for h in ("4f8a3a", "5a9a40", "66a847", "47803a")]
    px = grid(shades[1])
    for y in range(SIZE):
        for x in range(SIZE):
            r = rng.random()
            px[y][x] = shades[0] if r < 0.18 else shades[2] if r < 0.30 else shades[3] if r < 0.36 else shades[1]
    light, dark = hexcolor("8cc95a"), hexcolor("3b6b30")
    for _ in range(14):  # blades: a light tip over a dark base, wrapping so the tile repeats
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        px[y][x] = light
        px[(y + 1) % SIZE][x] = shades[2]
        px[(y + 2) % SIZE][x] = dark
    for _ in range(3):  # tiny flowers
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        px[y][x] = hexcolor(rng.choice(("f4e36b", "f2f2f2", "e98bb5")))
    return px


def dirt(rng):
    shades = [hexcolor(h) for h in ("8a6440", "96704a", "7c5a3a", "a37c55")]
    px = grid(shades[1])
    for y in range(SIZE):
        for x in range(SIZE):
            r = rng.random()
            px[y][x] = shades[0] if r < 0.25 else shades[2] if r < 0.35 else shades[3] if r < 0.45 else shades[1]
    for _ in range(9):  # pebbles: a light top and a dark shadow
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        px[y][x] = hexcolor("c2a27c")
        px[y][(x + 1) % SIZE] = hexcolor("b08e68")
        px[(y + 1) % SIZE][x] = hexcolor("5e4430")
        px[(y + 1) % SIZE][(x + 1) % SIZE] = hexcolor("5e4430")
    return px


def grey(v):
    return (v, v, v, 255)


def sand(rng):
    """In greys, as stone, snow and leaves: the hunt's field gives each theme's colour. Fine grain and wind ripples."""
    px = grid(grey(206))
    for y in range(SIZE):
        for x in range(SIZE):
            r = rng.random()
            px[y][x] = grey(196 if r < 0.14 else 216 if r < 0.28 else 206)
    for row in (3, 14, 24):
        start, length = rng.randrange(SIZE), rng.randrange(12, 20)
        for i in range(length):
            x, y = (start + i) % SIZE, row + (1 if i % 11 > 5 else 0)
            px[y][x] = grey(224)
            px[y + 1][x] = grey(184)
    return px


def stone(rng):
    """Slabs of rock: the nearest of a few points, with a dark crack where two meet and a light upper edge."""
    points = [(rng.randrange(SIZE), rng.randrange(SIZE), rng.choice((190, 200, 208, 216))) for _ in range(9)]

    def near(x, y):
        def far(p):
            dx, dy = abs(p[0] - x) % SIZE, abs(p[1] - y) % SIZE
            return min(dx, SIZE - dx) ** 2 + min(dy, SIZE - dy) ** 2
        return min(points, key=far)

    px = grid(grey(200))
    for y in range(SIZE):
        for x in range(SIZE):
            here = near(x, y)
            if near((x + 1) % SIZE, y) != here or near(x, (y + 1) % SIZE) != here:
                px[y][x] = grey(158)
            elif near(x, (y - 1) % SIZE) != here:
                px[y][x] = grey(226)
            else:
                px[y][x] = grey(here[2] + (-8 if rng.random() < 0.15 else 0))
    return px


def snow(rng):
    px = grid(grey(226))
    for _ in range(26):  # soft hollows
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        for i in range(rng.randrange(2, 5)):
            px[y][(x + i) % SIZE] = grey(200)
    for _ in range(10):
        px[rng.randrange(SIZE)][rng.randrange(SIZE)] = grey(246)
    return px


def leaves(rng):
    """Tufts one over another: a light top, a dark foot."""
    px = grid(grey(182))
    for _ in range(46):
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        for dy, (width, tone) in enumerate(((2, 236), (4, 214), (4, 198), (2, 150))):
            for i in range(width):
                px[(y + dy) % SIZE][(x + i - width // 2) % SIZE] = grey(tone)
    return px


def fence(rng):
    """Wooden planks running across, for the posts and rails."""
    light, mid, dark, line = (hexcolor(h) for h in ("c99a62", "b3854f", "946a3c", "5c3f22"))
    px = grid(mid)
    for y in range(SIZE):
        plank = y // 8
        for x in range(SIZE):
            if y % 8 == 7:
                px[y][x] = line
            elif y % 8 == 0:
                px[y][x] = light
            else:
                r = rng.random()
                px[y][x] = dark if r < 0.12 else light if r < 0.2 else mid
        if y % 8 == 3:  # grain
            start = (plank * 11) % SIZE
            for x in range(start, start + 9):
                px[y][x % SIZE] = dark
    for plank in range(4):  # nails
        x = 3 + plank * 7
        px[plank * 8 + 3][x] = hexcolor("3a3a3a")
        px[plank * 8 + 3][(x + 16) % SIZE] = hexcolor("3a3a3a")
    return px


def roof(rng):
    """Rows of red clay tiles, each row offset by half a tile."""
    light, mid, dark, edge = (hexcolor(h) for h in ("d8624a", "c04f3a", "9c3b2c", "6e2620"))
    px = grid(mid)
    for y in range(SIZE):
        row, in_row = y // 8, y % 8
        for x in range(SIZE):
            in_tile = (x + (4 if row % 2 else 0)) % 8
            if in_row == 7 or in_tile == 0:
                px[y][x] = edge
            elif in_row == 6:
                px[y][x] = dark
            elif in_row <= 1 and in_tile <= 4:
                px[y][x] = light
            else:
                px[y][x] = dark if rng.random() < 0.08 else mid
    return px


CLEAR = (0, 0, 0, 0)


def leaf(_rng):
    """A light leaf, tinted per particle (the particles multiply it by a colour)."""
    shape = ["....##..",
             "...#oo#.",
             "..#oOo#.",
             ".#oOo#..",
             ".#oO#...",
             "#oo#....",
             "#o#.....",
             ".#......"]
    colors = {"#": hexcolor("9a9a8a"), "o": hexcolor("e6e6d2"), "O": hexcolor("ffffff"), ".": CLEAR}
    return [[colors[c] for c in row] for row in shape]


def firefly(_rng):
    """A glowing dot: a bright 2x2 core in a dimmer ring."""
    shape = [".oo.", "oOOo", "oOOo", ".oo."]
    colors = {"O": (255, 255, 255, 255), "o": hexcolor("a0a0a0"), ".": CLEAR}
    return [[colors[c] for c in row] for row in shape]


def main():
    art = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[1] / "game" / "art"
    for folder, items in (("tiles", (("grass", grass, 1), ("dirt", dirt, 2), ("fence", fence, 3), ("roof", roof, 4),
                                     ("sand", sand, 7), ("stone", stone, 8), ("snow", snow, 9), ("leaves", leaves, 10))),
                          ("particles", (("leaf", leaf, 5), ("firefly", firefly, 6)))):
        out = art / folder
        out.mkdir(parents=True, exist_ok=True)
        for name, draw, seed in items:
            png(out / f"{name}.png", draw(random.Random(seed)))
            print(out / f"{name}.png")


if __name__ == "__main__":
    main()
