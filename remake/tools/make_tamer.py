#!/usr/bin/env python3
"""Draws the people from code: original art, versioned in remake/game/art/tamer/ (the ROM has none to walk about).
Running it again writes the same bytes. crowd.png is the arena's spectators: PEOPLE seen from the front, sitting in the
first row and with their arms up in the second. tamer.png, the tamer of the hunt, has three rows (seen from the front, from the right side and from the
back) of three frames (standing, one step, the other step), each 160x224: 4 pixels to a texel, as the Digimon's sheets.
    python3 -I remake/tools/make_tamer.py [art folder]
"""
import math
import pathlib
import struct
import sys
import zlib

SCALE = 4
WIDE, HIGH = 40, 56  # a frame, in texels: 32 to a metre; the feet stand at y = 54
LINE = 0.75  # the outline, in texels

INK = (38, 30, 44)
SKIN, HAIR = (244, 200, 160), (92, 58, 44)
CAP, BRIM = (232, 116, 52), (196, 84, 40)
COAT, LIGHT = (52, 108, 176), (232, 236, 240)
SHORTS, BOOT = (92, 96, 112), (116, 74, 48)
PACK, FLAP = (214, 172, 76), (176, 132, 54)


def png(path, rows, width, height):
    raw = b"".join(b"\0" + bytes(row) for row in rows)

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


# Each shape is its distance from (x, y): below 0 inside.
def oval(cx, cy, rx, ry):
    return lambda x, y: (math.hypot((x - cx) / rx, (y - cy) / ry) - 1.0) * min(rx, ry)


def limb(ax, ay, bx, by, r):
    dx, dy = bx - ax, by - ay
    long = dx * dx + dy * dy or 1.0

    def far(x, y):
        t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / long))
        return math.hypot(x - ax - t * dx, y - ay - t * dy) - r
    return far


def box(cx, cy, hw, hh, r):
    def far(x, y):
        qx, qy = abs(x - cx) - hw + r, abs(y - cy) - hh + r
        return math.hypot(max(qx, 0.0), max(qy, 0.0)) + min(max(qx, qy), 0.0) - r
    return far


def both(a, b):
    return lambda x, y: max(a(x, y), b(x, y))


def above(line):
    return lambda x, y: y - line


def right_of(line):
    return lambda x, y: line - x


class Frame:
    def __init__(self):
        self.pixels = [[(0, 0, 0, 0)] * (WIDE * SCALE) for _ in range(HIGH * SCALE)]

    def put(self, shape, color, line=LINE, shade=1.4):
        """`shape` in `color`, darker on the side away from the light (up and to the left), with its outline."""
        dark = tuple(int(c * 0.78) for c in color)
        for j, row in enumerate(self.pixels):
            y = (j + 0.5) / SCALE
            for i in range(len(row)):
                x = (i + 0.5) / SCALE
                d = shape(x, y)
                if d <= 0.0:
                    row[i] = (*(dark if shade and shape(x + shade, y + shade) > 0.0 else color), 255)
                elif d <= line:
                    row[i] = (*INK, 255)


def leg(f, x, hip, foot, toe=0.0):
    f.put(limb(x, hip, foot[0], foot[1] - 5.0, 2.3), SKIN)
    f.put(limb(x, hip, x + (foot[0] - x) * 0.4, hip + 4.5, 3.1), SHORTS)
    f.put(box(foot[0] + toe, foot[1] - 2.3, 3.0 + abs(toe), 2.4, 1.8), BOOT)


def arm(f, shoulder, hand):
    f.put(oval(hand[0], hand[1] + 1.4, 2.1, 2.1), SKIN)
    f.put(limb(*shoulder, *hand, 2.3), COAT)


def front(step):
    f = Frame()
    up = -1.0 if step else 0.0  # the body rises on a step
    lift = {0: (0, 0), 1: (3.5, 0), 2: (0, 3.5)}[step]
    for side, x in enumerate((16.4, 23.6)):
        leg(f, x, 41 + up, (x, 54 - lift[side]))
    f.put(box(20, 34 + up, 9.0, 5.5, 3.0), PACK)
    f.put(box(20, 34.5 + up, 6.8, 7.4, 3.4), COAT)
    f.put(limb(20, 31 + up, 20, 40.5 + up, 0.35), LIGHT, line=0, shade=0)
    for x in (15.6, 24.4):
        f.put(limb(x, 28.5 + up, x, 35.5 + up, 0.8), FLAP, line=0.35, shade=0)
    for side, x in enumerate((12.6, 27.4)):
        out = -1.2 if side == 0 else 1.2
        arm(f, (x, 30.5 + up), (x + out, 37 + up - lift[1 - side] * 0.7))
    f.put(oval(20, 18.5 + up, 10.6, 9.6), HAIR)
    f.put(oval(20, 19.4 + up, 8.8, 8.2), SKIN)
    for x in (16.4, 23.6):
        f.put(oval(x, 20.2 + up, 1.15, 1.9), INK, line=0, shade=0)
        f.put(oval(x - 0.35, 19.4 + up, 0.45, 0.6), LIGHT, line=0, shade=0)
    f.put(limb(18.8, 24.4 + up, 21.2, 24.4 + up, 0.35), (168, 92, 80), line=0, shade=0)
    f.put(both(oval(20, 15.5 + up, 11.0, 10.5), above(14.6 + up)), CAP)
    f.put(oval(20, 14.9 + up, 8.6, 2.1), BRIM)
    f.put(oval(20, 9.6 + up, 2.2, 2.2), LIGHT, line=0.4, shade=0)
    return f


def back(step):
    f = Frame()
    up = -1.0 if step else 0.0
    lift = {0: (0, 0), 1: (3.5, 0), 2: (0, 3.5)}[step]
    for side, x in enumerate((16.4, 23.6)):
        leg(f, x, 41 + up, (x, 54 - lift[side]))
    for side, x in enumerate((12.6, 27.4)):
        out = -1.2 if side == 0 else 1.2
        arm(f, (x, 30.5 + up), (x + out, 37 + up - lift[1 - side] * 0.7))
    f.put(box(20, 34.5 + up, 6.8, 7.4, 3.4), COAT)
    f.put(box(20, 34 + up, 6.4, 6.6, 2.6), PACK)
    f.put(box(20, 30.6 + up, 6.4, 3.0, 2.2), FLAP)
    f.put(box(20, 36.8 + up, 3.8, 2.2, 1.0), PACK, line=0.4)
    f.put(oval(20, 18.5 + up, 10.6, 9.6), HAIR)
    f.put(both(oval(20, 15.5 + up, 11.0, 10.5), above(17.6 + up)), CAP)
    f.put(limb(16.5, 17.0 + up, 23.5, 17.0 + up, 0.7), BRIM, line=0.4, shade=0)
    return f


def side(step):
    f = Frame()
    up = -1.0 if step else 0.0
    far, near = {0: (0.8, -0.8), 1: (5.5, -5.0), 2: (-5.0, 5.5)}[step]
    def foot(way):
        return (20 + way, 54 - (1.8 if way < -2 else 0.0))
    arm(f, (20.6, 30.8 + up), (20.6 - far * 0.9, 37 + up))
    leg(f, 20.5, 41 + up, foot(far), 1.0)
    leg(f, 19.5, 41 + up, foot(near), 1.0)
    f.put(box(13.4, 33.6 + up, 4.6, 6.4, 2.6), PACK)
    f.put(box(13.0, 30.2 + up, 4.4, 2.8, 2.0), FLAP)
    f.put(box(20, 34.5 + up, 5.2, 7.4, 3.2), COAT)
    arm(f, (19.6, 30.8 + up), (19.6 - near * 0.9, 37 + up))
    f.put(oval(19.6, 18.5 + up, 10.4, 9.6), HAIR)
    f.put(both(oval(20.6, 19.4 + up, 9.6, 8.3), right_of(18.6)), SKIN)
    f.put(oval(17.8, 20.6 + up, 1.7, 2.1), SKIN, line=0.4, shade=0)
    f.put(oval(25.6, 20.2 + up, 1.05, 1.9), INK, line=0, shade=0)
    f.put(oval(25.9, 19.4 + up, 0.4, 0.6), LIGHT, line=0, shade=0)
    f.put(limb(26.2, 24.4 + up, 28.0, 24.2 + up, 0.35), (168, 92, 80), line=0, shade=0)
    f.put(both(oval(19.6, 15.5 + up, 10.9, 10.5), above(14.9 + up)), CAP)
    f.put(limb(24.0, 14.9 + up, 33.4, 15.6 + up, 1.2), BRIM)
    return f


# (skin, hair, cap or None, coat) of each spectator
PEOPLE = (((244, 200, 160), (92, 58, 44), None, (200, 72, 72)), ((198, 140, 98), (44, 36, 40), None, (240, 190, 70)),
          ((244, 208, 176), (214, 164, 84), None, (96, 168, 96)), ((150, 98, 66), (36, 30, 34), (72, 120, 200), (232, 232, 236)),
          ((244, 200, 160), (150, 72, 44), (212, 76, 92), (84, 92, 160)), ((222, 172, 130), (120, 124, 136), None, (150, 100, 170)))


def spectator(person, up):
    skin, hair, cap, coat = person
    f = Frame()
    for x, out in ((12.6, -1), (27.4, 1)):
        hand = (x + out * 5.2, 12.0) if up else (x + out * 1.2, 40)
        f.put(oval(hand[0], hand[1] + (-1.4 if up else 1.4), 2.3, 2.3), skin)
        f.put(limb(x, 33.5, *hand, 2.5), coat)
    f.put(box(20, 42, 7.4, 12.0, 3.6), coat)
    f.put(oval(20, 20.5, 10.6, 10.0), hair)
    f.put(oval(20, 22.4, 8.8, 8.0), skin)
    for x in (16.4, 23.6):
        f.put(oval(x, 23.0, 1.15, 1.9), INK, line=0, shade=0)
    if up:
        f.put(oval(20, 27.0, 1.7, 1.5), (150, 70, 66), line=0.35, shade=0)
    else:
        f.put(limb(18.8, 27.0, 21.2, 27.0, 0.35), (150, 84, 74), line=0, shade=0)
    if cap:
        f.put(both(oval(20, 17.5, 11.0, 10.5), above(16.8)), cap)
        f.put(oval(20, 17.0, 8.6, 2.0), tuple(int(c * 0.8) for c in cap))
    else:
        f.put(both(oval(20, 18.8, 10.4, 9.0), above(16.2)), hair)
    return f


def main():
    art = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[1] / "game" / "art"
    out = art / "tamer"
    out.mkdir(parents=True, exist_ok=True)
    rows = []
    for view in (front, side, back):
        frames = [view(step).pixels for step in (0, 1, 2)]
        for j in range(HIGH * SCALE):
            rows.append([c for f in frames for p in f[j] for c in p])
    png(out / "tamer.png", rows, WIDE * SCALE * 3, HIGH * SCALE * 3)
    print(out / "tamer.png")
    rows = []
    for up in (False, True):
        frames = [spectator(p, up).pixels for p in PEOPLE]
        for j in range(HIGH * SCALE):
            rows.append([c for f in frames for p in f[j] for c in p])
    png(out / "crowd.png", rows, WIDE * SCALE * len(PEOPLE), HIGH * SCALE * 2)
    print(out / "crowd.png")


if __name__ == "__main__":
    main()
