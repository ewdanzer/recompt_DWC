#!/usr/bin/env python3
"""Pictures of the remake's scenes through Godot's movie writer (needs a display), and what the tests measure in them.
    shots.py farm|sky|post|menu|battle <godot> <project folder> <work folder>
battle: the day's battles, the team, the battle at three moments, the result and its replay on the ROM's own layers,
      then the championship's panel between the rounds and its finale (res://tests/battle_shots.tscn saves them as PNGs
      in the work folder): eleven 1920x1080 pictures, each different from the one before, the menu's, the orders', the
      result's and the round's panels inside the picture. Exit 77 without the ROM.
menu: the Digimon's sheet open (--open-status, --report-ui) at 1920x1080, with its Train, Guide, Care, Feed, Clean and
      Rest buttons.
post: tilt-shift (--no-tilt-shift), the glow around a lamp at 21:30 (--no-glow, --report-lamps), no shadow of the
      lamp's own pole, fireflies at night
and none at noon (--no-fireflies).
sky: the light at 07:00, 12:00, 18:00 and 21:30 (--minute), and the Digimon's shadow at noon (--no-shadows).
farm: the farm scene without the game (-- --offline) twice, with the Digimon and without it (--hide-digimon); the
last frame of each must be
1920x1080, and every pixel that differs must lie in the middle third of the picture. Exit 77 without a display.
"""
import os
import pathlib
import shutil
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "rom" / "tests"))
from png_rgb import read_png  # noqa: E402

failures = 0


def check(ok, what):
    global failures
    print(("PASS " if ok else "FAIL ") + what, flush=True)
    failures += not ok


def movie(godot, project, scene, out, frames=120, args=(), keep=(), log=None):
    """Runs `scene` for `frames` frames at a fixed 60 fps and returns the path of the last picture; the frames whose
    numbers are in `keep` stay too (frame<NNNNNNNN>.png). `log`: a list that receives Godot's standard output lines.
    A run whose window is closed ends well but early, on a picture of the loading: it is made again, once."""
    # --render-1080p: the screen here cannot fit a 1920x1080 window, and the movie writer would scale a smaller render.
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080", "--write-movie", str(out / "frame.png"),
           "--fixed-fps", "60", "--quit-after", str(frames), scene, "--", "--render-1080p", *args]
    for again in (True, False):
        shutil.rmtree(out, ignore_errors=True)
        out.mkdir(parents=True)
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
        pictures = sorted(out.glob("frame*.png"))
        if r.returncode != 0 or len(pictures) == frames:
            break
        print(f"info: {out.name}: the game closed after {len(pictures)} of {frames} pictures", flush=True)
        if not again:
            raise RuntimeError(f"godot closed twice before its {frames} pictures (was its window closed?)")
    if r.returncode != 0 or not pictures:
        print(r.stdout[-2000:], r.stderr[-2000:])
        raise RuntimeError(f"godot exited {r.returncode} with {len(pictures)} pictures")
    for p in pictures[:-1]:
        if int(p.stem[len("frame"):]) not in keep:
            p.unlink()  # only the last one (and the ones asked for) are measured
    if log is not None:
        log.extend(r.stdout.splitlines())
    return pictures[-1]


def farm(godot, project, work):
    shown = read_png(movie(godot, project, "res://scenes/farm.tscn", work / "shown", args=["--offline"]))
    hidden = read_png(movie(godot, project, "res://scenes/farm.tscn", work / "hidden",
                            args=["--offline", "--hide-digimon"]))
    for name, (w, h, _, _) in (("with", shown), ("without", hidden)):
        check((w, h) == (1920, 1080), f"the picture {name} the Digimon is 1920x1080 ({w}x{h})")
    if shown[:2] != hidden[:2]:
        return
    w, h, ch, a = shown
    b = hidden[3]
    xs, ys = [], []
    for y in range(h):
        ra, rb = a[y], b[y]
        if ra == rb:
            continue
        for x in range(w):
            if ra[x * ch:x * ch + 3] != rb[x * ch:x * ch + 3]:
                xs.append(x)
                ys.append(y)
    check(bool(xs), f"the Digimon changes the picture ({len(xs)} pixels)")
    if xs:
        box = (min(xs), min(ys), max(xs), max(ys))
        inside = box[0] >= w // 3 and box[2] < 2 * w // 3 and box[1] >= h // 3 and box[3] < 2 * h // 3
        check(inside, f"every changed pixel is in the middle third (box {box})")


def luminance(picture, box=None, mask=None):
    """Mean luminance (0-255, Rec. 709) of a picture, of a box (x0, y0, x1, y1) in it, or of the pixels in `mask`."""
    w, h, ch, rows = picture
    if mask is not None:
        points = mask
    else:
        x0, y0, x1, y1 = box or (0, 0, w - 1, h - 1)
        step = 1 if box else 3
        points = [(x, y) for y in range(y0, y1 + 1, step) for x in range(x0, x1 + 1, step)]
    total = 0.0
    for x, y in points:
        p = rows[y][x * ch:x * ch + 3]
        total += 0.2126 * p[0] + 0.7152 * p[1] + 0.0722 * p[2]
    return total / max(1, len(points))


def differing(a, b, box=None):
    """The pixels (x, y) where two pictures of the same size differ, inside `box` if given."""
    w, h, ch, ra = a
    rb = b[3]
    x0, y0, x1, y1 = box or (0, 0, w - 1, h - 1)
    out = []
    for y in range(y0, y1 + 1):
        la, lb = ra[y], rb[y]
        if la == lb:
            continue
        out.extend((x, y) for x in range(x0, x1 + 1) if la[x * ch:x * ch + 3] != lb[x * ch:x * ch + 3])
    return out


def sky(godot, project, work):
    """The light at four times of day (--minute), and the Digimon's shadow at noon."""
    pictures = {}
    for minute in (420, 720, 1080, 1290):
        pictures[minute] = read_png(movie(godot, project, "res://scenes/farm.tscn", work / f"m{minute}", frames=30,
                                          args=["--offline", "--minute", str(minute)]))
    lum = {m: luminance(p) for m, p in pictures.items()}
    order = lum[720] > lum[420] > lum[1080] > lum[1290]
    check(order, "mean luminance 12:00 > 07:00 > 18:00 > 21:30 (" + ", ".join(f"{m}: {v:.1f}" for m, v in lum.items()) + ")")

    # The shadow is measured without glow and tilt-shift: they spread faint differences far from the shadow itself.
    plain = ["--offline", "--minute", "720", "--no-glow", "--no-tilt-shift"]
    on = read_png(movie(godot, project, "res://scenes/farm.tscn", work / "noon_plain", frames=30, args=plain))
    off = read_png(movie(godot, project, "res://scenes/farm.tscn", work / "noon_no_shadows", frames=30,
                         args=plain + ["--no-shadows"]))
    off_hidden = read_png(movie(godot, project, "res://scenes/farm.tscn", work / "noon_no_shadows_hidden", frames=30,
                                args=plain + ["--no-shadows", "--hide-digimon"]))
    sprite = set(differing(off, off_hidden))
    check(bool(sprite), f"the Digimon is in the noon picture ({len(sprite)} pixels)")
    if not sprite:
        return
    xs, ys = [p[0] for p in sprite], [p[1] for p in sprite]
    w, h = off[0], off[1]
    box = (max(0, min(xs) - 80), max(0, min(ys) - 80), min(w - 1, max(xs) + 80), min(h - 1, max(ys) + 80))
    shade = [p for p in differing(on, off, box) if p not in sprite]
    darker = luminance(on, mask=shade) / max(1e-6, luminance(off, mask=shade)) if shade else 1.0
    check(len(shade) >= 200 and darker <= 0.85,
          f"at noon the ground by the Digimon is at least 15% darker with shadows ({len(shade)} pixels, "
          f"{100 * (1 - darker):.0f}% darker)")


def lum_grid(picture, box):
    """Luminance rows (lists of floats) of a box (x0, y0, x1, y1) of a picture."""
    w, h, ch, rows = picture
    x0, y0, x1, y1 = box
    return [[0.2126 * rows[y][x * ch] + 0.7152 * rows[y][x * ch + 1] + 0.0722 * rows[y][x * ch + 2]
             for x in range(x0, x1 + 1)] for y in range(y0, y1 + 1)]


def laplacian_variance(picture, box):
    """Variance of the 4-neighbour Laplacian of the luminance in a box: how much fine detail it has."""
    g = lum_grid(picture, box)
    values = [g[y - 1][x] + g[y + 1][x] + g[y][x - 1] + g[y][x + 1] - 4 * g[y][x]
              for y in range(1, len(g) - 1) for x in range(1, len(g[0]) - 1)]
    mean = sum(values) / len(values)
    return sum((v - mean) ** 2 for v in values) / len(values)


def blobs(a, b, box, threshold=30.0, max_area=2500):
    """Connected spots (4-neighbour) where the luminance of two pictures differs by at least `threshold`, inside a box;
    returns the areas of the ones no bigger than `max_area`."""
    ga, gb = lum_grid(a, box), lum_grid(b, box)
    h, w = len(ga), len(ga[0])
    seen = [[abs(ga[y][x] - gb[y][x]) < threshold for x in range(w)] for y in range(h)]
    areas = []
    for y in range(h):
        for x in range(w):
            if seen[y][x]:
                continue
            seen[y][x] = True
            stack, area = [(x, y)], 0
            while stack:
                cx, cy = stack.pop()
                area += 1
                for nx, ny in ((cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1)):
                    if 0 <= nx < w and 0 <= ny < h and not seen[ny][nx]:
                        seen[ny][nx] = True
                        stack.append((nx, ny))
            if area <= max_area:
                areas.append(area)
    return areas


def post(godot, project, work):
    """Tilt-shift, bloom around a lamp, fireflies at night and none at noon."""
    farm = "res://scenes/farm.tscn"
    noon = read_png(movie(godot, project, farm, work / "noon", frames=30, args=["--offline", "--minute", "720"]))
    flat = read_png(movie(godot, project, farm, work / "noon_flat", frames=30,
                          args=["--offline", "--minute", "720", "--no-tilt-shift"]))
    w, h = noon[0], noon[1]
    band = (0, int((0.55 - 0.09) * h), w - 1, int((0.55 + 0.09) * h))  # focus_center 0.55, focus_band 0.18
    top = (0, 0, w - 1, int(0.15 * h))
    ratio_on = laplacian_variance(noon, band) / max(1e-6, laplacian_variance(noon, top))
    ratio_off = laplacian_variance(flat, band) / max(1e-6, laplacian_variance(flat, top))
    check(ratio_on >= 2.0, f"with tilt-shift the focus band has at least 2x the detail of the top 15% ({ratio_on:.2f})")
    check(ratio_off < 1.3, f"without tilt-shift the ratio stays below 1.3 ({ratio_off:.2f})")

    lines = []
    # Without the Digimon: its own animation would count as spots that change.
    night = read_png(movie(godot, project, farm, work / "night", frames=61, keep=(50,), log=lines,
                           args=["--offline", "--minute", "1290", "--hide-digimon", "--report-lamps"]))
    dark = read_png(movie(godot, project, farm, work / "night_no_glow", frames=61,
                          args=["--offline", "--minute", "1290", "--hide-digimon", "--no-glow"]))
    lamps = [tuple(float(v) for v in line.split()[2:4]) for line in lines if line.startswith("lamp ")]
    check(bool(lamps), f"the scene reports where its lamps are on screen ({len(lamps)})")
    on_screen = sorted(((x, y) for x, y in lamps if 40 <= x < w - 40 and 40 <= y < h - 40),
                       key=lambda p: (p[0] - w / 2) ** 2 + (p[1] - h / 2) ** 2)  # the lamp nearest the middle
    if on_screen:
        lx, ly = on_screen[0]
        ring = [(x, y) for y in range(int(ly) - 40, int(ly) + 41) for x in range(int(lx) - 40, int(lx) + 41)
                if 22 ** 2 <= (x - lx) ** 2 + (y - ly) ** 2 <= 40 ** 2]
        brighter = luminance(night, mask=ring) / max(1e-6, luminance(dark, mask=ring))
        check(brighter >= 1.10, f"at 21:30 a 40 px ring around the lamp at ({lx:.0f}, {ly:.0f}) is at least 10% "
              f"brighter with glow ({100 * (brighter - 1):.0f}%)")
    else:
        check(False, f"a lamp is on screen, 40 px from the edges ({lamps})")
    # The lamp's own pole must not shadow the ground in front of it (the bulb sits just above and behind the pole).
    bases = [tuple(float(v) for v in line.split()[2:4]) for line in lines if line.startswith("lamp_base ")]
    bases = sorted(((x, y) for x, y in bases if 140 <= x < w - 140 and 0 <= y < h - 80),
                   key=lambda p: (p[0] - w / 2) ** 2 + (p[1] - h / 2) ** 2)
    if bases:
        bx, by = int(bases[0][0]), int(bases[0][1]) + 60
        front = luminance(night, box=(bx - 15, by - 10, bx + 15, by + 10))
        sides = (luminance(night, box=(bx - 115, by - 10, bx - 85, by + 10))
                 + luminance(night, box=(bx + 85, by - 10, bx + 115, by + 10))) / 2
        check(front >= 0.8 * sides, f"at 21:30 the ground in front of the lamp's pole is lit like the ground beside it "
              f"({front:.1f} vs {sides:.1f})")
    else:
        check(False, f"the ground under a lamp is on screen ({lines})")

    earlier = read_png(work / "night" / "frame00000050.png")
    field = (0, 100, w - 1, h - 1)  # below the back fence: inside the fence
    spots = blobs(earlier, night, field)
    check(len(spots) >= 20, f"at 21:30 two frames 10 apart differ in at least 20 small spots ({len(spots)})")
    plain = read_png(movie(godot, project, farm, work / "noon_no_fireflies", frames=30,
                           args=["--offline", "--minute", "720", "--no-fireflies"]))
    same = noon[3] == plain[3]
    check(same, "at 12:00 there are no fireflies (the picture is the same without them)")


def menu(godot, project, work):
    """The Digimon's sheet open on the farm, at 1920x1080 (the other window sizes are checked without a display, in
    test_status_menu.gd: this screen cannot open bigger windows)."""
    farm = "res://scenes/farm.tscn"
    lines = []
    shown = read_png(movie(godot, project, farm, work / "open", frames=30, log=lines,
                           args=["--offline", "--open-status", "--report-ui"]))
    closed = read_png(movie(godot, project, farm, work / "closed", frames=30, args=["--offline"]))
    w, h = shown[0], shown[1]
    check((w, h) == (1920, 1080), f"the picture is 1920x1080 ({w}x{h})")
    panels = [tuple(float(v) for v in line.split()[2:6]) for line in lines if line.startswith("ui status_panel ")]
    check(len(panels) == 1, f"the scene reports where the sheet is ({panels})")
    print("info: the sheet's tallest height before the report:",
          [line.split()[2] for line in lines if line.startswith("ui status_panel_tallest ")])
    if not panels or (w, h) != (1920, 1080):
        return
    x, y, pw, ph = panels[0]
    check(x >= 0 and y >= 0 and x + pw <= w and y + ph <= h, f"the sheet ({x:.0f}, {y:.0f}, {pw:.0f}x{ph:.0f}) is inside the picture")
    box = (int(x), int(y), int(x + pw) - 1, int(y + ph) - 1)
    changed = len(differing(shown, closed, box))
    check(changed >= 0.8 * pw * ph, f"the sheet is drawn where it says ({100 * changed / (pw * ph):.0f}% of its box changed)")
    ground = tuple(shown[3][int(y + ph) - 12][(int(x) + 40) * shown[2]:(int(x) + 40) * shown[2] + 3])  # the sheet, empty
    for button in ("train", "guide", "care", "feed", "clean", "rest"):
        rects = [tuple(float(v) for v in line.split()[2:6]) for line in lines if line.startswith(f"ui {button}_button ")]
        check(len(rects) == 1, f"the scene reports where the {button} button is ({rects})")
        if not rects:
            continue
        bx, by, bw, bh = rects[0]
        check(bx >= x and by >= y and bx + bw <= x + pw and by + bh <= y + ph and bw > 0 and bh > 0,
              f"the {button} button ({bx:.0f}, {by:.0f}, {bw:.0f}x{bh:.0f}) is on the sheet")
        # against the sheet, not the closed farm: the HUD's own buttons are behind this row, in the same colour. A
        # disabled button is only its text.
        ch = shown[2]
        drawn = sum(tuple(shown[3][py][px * ch:px * ch + 3]) != ground
                    for py in range(int(by), int(by + bh)) for px in range(int(bx), int(bx + bw)))
        check(drawn >= 0.05 * bw * bh, f"the {button} button is in the picture ({100 * drawn / max(1, bw * bh):.0f}% of "
              f"its box is not the bare sheet)")


BATTLE_SHOTS = ("menu", "team", "battle_1", "orders", "order_balloon", "battle_2", "battle_3", "result", "replay",
                "round", "finale")


def battle(godot, project, work):
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    # No movie writer: hundreds of 1080p frames would be gigabytes; the scene saves its own eleven pictures.
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080", "--fixed-fps", "60",
           "res://tests/battle_shots.tscn", "--", "--render-1080p", "--shots-dir", str(work)]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    if r.returncode == 77:
        print(r.stdout[-500:])
        sys.exit(77)
    check(r.returncode == 0, f"the battle's pictures were taken (exit {r.returncode})")
    if r.returncode != 0:
        print(r.stdout[-2000:], r.stderr[-2000:])
        return
    pictures = {}
    for name in BATTLE_SHOTS:
        path = work / f"{name}.png"
        check(path.exists(), f"{name}.png exists")
        if path.exists():
            pictures[name] = read_png(path)
    for name, (w, h, _, _) in pictures.items():
        check((w, h) == (1920, 1080), f"{name}.png is 1920x1080 ({w}x{h})")
    for a, b in zip(BATTLE_SHOTS, BATTLE_SHOTS[1:]):
        if a in pictures and b in pictures and pictures[a][:2] == pictures[b][:2]:
            check(pictures[a][3] != pictures[b][3], f"{b}.png differs from {a}.png")
    for panel in ("match_panel", "orders_panel", "result_panel", "round_panel"):
        rects = [tuple(float(v) for v in line.split()[2:6]) for line in r.stdout.splitlines()
                 if line.startswith(f"ui {panel} ")]
        check(len(rects) == 1, f"the scene reports where the {panel} is ({rects})")
        if rects:
            x, y, pw, ph = rects[0]
            check(x >= 0 and y >= 0 and x + pw <= 1920 and y + ph <= 1080,
                  f"the {panel} ({x:.0f}, {y:.0f}, {pw:.0f}x{ph:.0f}) is inside the picture")


HUNT_SHOTS = ["gates", "field_day", "fight", "wild_down", "scan", "hunt_end", "field_night", "farm_three"]


def hunt(godot, project, work):
    """The hunt's pictures (docs/plano-remake-caca.md, tasks 14 and 19): res://tests/hunt_shots.tscn saves them as
    PNGs."""
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080", "--fixed-fps", "60",
           "res://tests/hunt_shots.tscn", "--", "--render-1080p", "--shots-dir", str(work)]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    if r.returncode == 77:
        print(r.stdout[-500:])
        sys.exit(77)
    check(r.returncode == 0, f"the hunt's pictures were taken (exit {r.returncode})")
    if r.returncode != 0:
        print(r.stdout[-2000:], r.stderr[-2000:])
        return
    errors = [line for line in (r.stdout + r.stderr).splitlines() if "ERROR" in line]
    check(not errors, f"the run logged no error ({errors[:3]})")
    pictures = {}
    for name in HUNT_SHOTS:
        path = work / f"{name}.png"
        check(path.exists(), f"{name}.png exists")
        if path.exists():
            pictures[name] = read_png(path)
    for name, (w, h, _, _) in pictures.items():
        check((w, h) == (1920, 1080), f"{name}.png is 1920x1080 ({w}x{h})")
    for a, b in zip(HUNT_SHOTS, HUNT_SHOTS[1:]):
        if a in pictures and b in pictures and pictures[a][:2] == pictures[b][:2]:
            check(pictures[a][3] != pictures[b][3], f"{b}.png differs from {a}.png")
    if "field_day" in pictures and "field_night" in pictures:
        day, night = luminance(pictures["field_day"]), luminance(pictures["field_night"])
        check(night < day, f"the night's field is darker than the day's ({night:.1f} < {day:.1f})")
    for panel in ("gate_panel", "end_panel"):
        rects = [tuple(float(v) for v in line.split()[2:6]) for line in r.stdout.splitlines()
                 if line.startswith(f"ui {panel} ")]
        check(len(rects) == 1, f"the scene reports where the {panel} is ({rects})")
        if rects:
            x, y, pw, ph = rects[0]
            check(x >= 0 and y >= 0 and x + pw <= 1920 and y + ph <= 1080,
                  f"the {panel} ({x:.0f}, {y:.0f}, {pw:.0f}x{ph:.0f}) is inside the picture")


SHOP_SHOTS = ["shop_care", "shop_hunt", "shop_upgrades", "kit", "hunt_bomb", "hunt_items", "hunt_radar",
              "hunt_ground", "hunt_light"]


def shop(godot, project, work):
    """The shop's, the kit's and the hunt items' pictures (docs/plano-remake-loja.md, task 9): res://tests/shop_shots.tscn
    saves them as PNGs."""
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080", "--fixed-fps", "60",
           "res://tests/shop_shots.tscn", "--", "--render-1080p", "--shots-dir", str(work)]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    if r.returncode == 77:
        print(r.stdout[-500:])
        sys.exit(77)
    check(r.returncode == 0, f"the shop's pictures were taken (exit {r.returncode})")
    if r.returncode != 0:
        print(r.stdout[-2000:], r.stderr[-2000:])
        return
    errors = [line for line in (r.stdout + r.stderr).splitlines() if "ERROR" in line]
    check(not errors, f"the run logged no error ({errors[:3]})")
    pictures = {}
    for name in SHOP_SHOTS:
        path = work / f"{name}.png"
        check(path.exists(), f"{name}.png exists")
        if path.exists():
            pictures[name] = read_png(path)
    for name, (w, h, _, _) in pictures.items():
        check((w, h) == (1920, 1080), f"{name}.png is 1920x1080 ({w}x{h})")
    for a, b in zip(SHOP_SHOTS, SHOP_SHOTS[1:]):
        if a in pictures and b in pictures and pictures[a][:2] == pictures[b][:2]:
            check(pictures[a][3] != pictures[b][3], f"{b}.png differs from {a}.png")
    for panel in ("shop_panel", "kit_panel"):
        rects = [tuple(float(v) for v in line.split()[2:6]) for line in r.stdout.splitlines()
                 if line.startswith(f"ui {panel} ")]
        check(len(rects) == 1, f"the scene reports where the {panel} is ({rects})")
        if rects:
            x, y, pw, ph = rects[0]
            check(x >= 0 and y >= 0 and x + pw <= 1920 and y + ph <= 1080,
                  f"the {panel} ({x:.0f}, {y:.0f}, {pw:.0f}x{ph:.0f}) is inside the picture")


MAIL_SHOTS = ["farm_mail", "mail_offer", "mail_own", "mail_challenge", "mail_team", "mail_president"]


def mail(godot, project, work):
    """The letters' pictures (docs/plano-remake-cartas.md, task 6): res://tests/mail_shots.tscn saves them as PNGs."""
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080", "--fixed-fps", "60",
           "res://tests/mail_shots.tscn", "--", "--render-1080p", "--shots-dir", str(work)]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    if r.returncode == 77:
        print(r.stdout[-500:])
        sys.exit(77)
    check(r.returncode == 0, f"the letters' pictures were taken (exit {r.returncode})")
    if r.returncode != 0:
        print(r.stdout[-2000:], r.stderr[-2000:])
        return
    errors = [line for line in (r.stdout + r.stderr).splitlines() if "ERROR" in line]
    check(not errors, f"the run logged no error ({errors[:3]})")
    pictures = {}
    for name in MAIL_SHOTS:
        path = work / f"{name}.png"
        check(path.exists(), f"{name}.png exists")
        if path.exists():
            pictures[name] = read_png(path)
    for name, (w, h, _, _) in pictures.items():
        check((w, h) == (1920, 1080), f"{name}.png is 1920x1080 ({w}x{h})")
    for a, b in zip(MAIL_SHOTS, MAIL_SHOTS[1:]):
        if a in pictures and b in pictures and pictures[a][:2] == pictures[b][:2]:
            check(pictures[a][3] != pictures[b][3], f"{b}.png differs from {a}.png")
    for panel in ("mail_panel",):
        rects = [tuple(float(v) for v in line.split()[2:6]) for line in r.stdout.splitlines()
                 if line.startswith(f"ui {panel} ")]
        check(len(rects) == 1, f"the scene reports where the {panel} is ({rects})")
        if rects:
            x, y, pw, ph = rects[0]
            check(x >= 0 and y >= 0 and x + pw <= 1920 and y + ph <= 1080,
                  f"the {panel} ({x:.0f}, {y:.0f}, {pw:.0f}x{ph:.0f}) is inside the picture")


HEALTH_SHOTS = ["health_notice", "health_sheet", "health_panel", "health_result"]


def sheet_pictures(godot, project, work, scene, names, panels, what):
    """Pictures of the farm's sheet and panels that res://tests/<scene>.tscn saves as PNGs."""
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080", "--fixed-fps", "60",
           f"res://tests/{scene}.tscn", "--", "--render-1080p", "--shots-dir", str(work)]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    if r.returncode == 77:
        print(r.stdout[-500:])
        sys.exit(77)
    check(r.returncode == 0, f"{what} were taken (exit {r.returncode})")
    if r.returncode != 0:
        print(r.stdout[-2000:], r.stderr[-2000:])
        return
    errors = [line for line in (r.stdout + r.stderr).splitlines() if "ERROR" in line]
    check(not errors, f"the run logged no error ({errors[:3]})")
    pictures = {}
    for name in names:
        path = work / f"{name}.png"
        check(path.exists(), f"{name}.png exists")
        if path.exists():
            pictures[name] = read_png(path)
    for name, (w, h, _, _) in pictures.items():
        check((w, h) == (1920, 1080), f"{name}.png is 1920x1080 ({w}x{h})")
    for a, b in zip(names, names[1:]):
        if a in pictures and b in pictures and pictures[a][:2] == pictures[b][:2]:
            check(pictures[a][3] != pictures[b][3], f"{b}.png differs from {a}.png")
    for panel in panels:
        rects = [tuple(float(v) for v in line.split()[2:6]) for line in r.stdout.splitlines()
                 if line.startswith(f"ui {panel} ")]
        check(len(rects) == 1, f"the scene reports where the {panel} is ({rects})")
        if rects:
            x, y, pw, ph = rects[0]
            check(x >= 0 and y >= 0 and x + pw <= 1920 and y + ph <= 1080,
                  f"the {panel} ({x:.0f}, {y:.0f}, {pw:.0f}x{ph:.0f}) is inside the picture")


CAGE_SHOTS = ["cages_field", "cages_menu", "cages_full", "cages_shop", "cages_sheet", "cages_night"]


def health(godot, project, work):
    """The sick Digimon's pictures (docs/plano-remake-cuidado-completo.md, task 5)."""
    sheet_pictures(godot, project, work, "health_shots", HEALTH_SHOTS, ("menu_panel", "care_panel"),
                   "the sick Digimon's pictures")


def legacy(godot, project, work):
    """An egg's legacy and who hatches with it (docs/desenho-remake-heranca.md)."""
    sheet_pictures(godot, project, work, "legacy_shots", ["legacy_egg", "legacy_born"], ("menu_panel",),
                   "the legacy's pictures")


def cages(godot, project, work):
    """The cages' pictures (docs/plano-remake-fazenda.md, task 6): res://tests/cage_shots.tscn saves
    them as PNGs."""
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080", "--fixed-fps", "60",
           "res://tests/cage_shots.tscn", "--", "--render-1080p", "--shots-dir", str(work)]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    if r.returncode == 77:
        print(r.stdout[-500:])
        sys.exit(77)
    check(r.returncode == 0, f"the cages' pictures were taken (exit {r.returncode})")
    if r.returncode != 0:
        print(r.stdout[-2000:], r.stderr[-2000:])
        return
    errors = [line for line in (r.stdout + r.stderr).splitlines() if "ERROR" in line]
    check(not errors, f"the run logged no error ({errors[:3]})")
    pictures = {}
    for name in CAGE_SHOTS:
        path = work / f"{name}.png"
        check(path.exists(), f"{name}.png exists")
        if path.exists():
            pictures[name] = read_png(path)
    for name, (w, h, _, _) in pictures.items():
        check((w, h) == (1920, 1080), f"{name}.png is 1920x1080 ({w}x{h})")
    for a, b in zip(CAGE_SHOTS, CAGE_SHOTS[1:]):
        if a in pictures and b in pictures and pictures[a][:2] == pictures[b][:2]:
            check(pictures[a][3] != pictures[b][3], f"{b}.png differs from {a}.png")
    for panel in ("cage_panel", "shop_panel", "sheet_panel"):
        rects = [tuple(float(v) for v in line.split()[2:6]) for line in r.stdout.splitlines()
                 if line.startswith(f"ui {panel} ")]
        check(len(rects) == 1, f"the scene reports where the {panel} is ({rects})")
        if rects:
            x, y, pw, ph = rects[0]
            check(x >= 0 and y >= 0 and x + pw <= 1920 and y + ph <= 1080,
                  f"the {panel} ({x:.0f}, {y:.0f}, {pw:.0f}x{ph:.0f}) is inside the picture")


PRACTICE_SHOTS = ["friend_page", "practice_page", "practice_battle", "practice_result"]


def practice(godot, project, work):
    """The practice battle's pictures (docs/plano-remake-treino.md, task 6): res://tests/practice_shots.tscn saves them
    as PNGs."""
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    cmd = [godot, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080", "--fixed-fps", "60",
           "res://tests/practice_shots.tscn", "--", "--render-1080p", "--shots-dir", str(work)]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    if r.returncode == 77:
        print(r.stdout[-500:])
        sys.exit(77)
    check(r.returncode == 0, f"the practice's pictures were taken (exit {r.returncode})")
    if r.returncode != 0:
        print(r.stdout[-2000:], r.stderr[-2000:])
        return
    errors = [line for line in (r.stdout + r.stderr).splitlines() if "ERROR" in line]
    check(not errors, f"the run logged no error ({errors[:3]})")
    pictures = {}
    for name in PRACTICE_SHOTS:
        path = work / f"{name}.png"
        check(path.exists(), f"{name}.png exists")
        if path.exists():
            pictures[name] = read_png(path)
    for name, (w, h, _, _) in pictures.items():
        check((w, h) == (1920, 1080), f"{name}.png is 1920x1080 ({w}x{h})")
    for a, b in zip(PRACTICE_SHOTS, PRACTICE_SHOTS[1:]):
        if a in pictures and b in pictures and pictures[a][:2] == pictures[b][:2]:
            check(pictures[a][3] != pictures[b][3], f"{b}.png differs from {a}.png")
    for panel in ("friend_panel", "match_panel", "result_panel"):
        rects = [tuple(float(v) for v in line.split()[2:6]) for line in r.stdout.splitlines()
                 if line.startswith(f"ui {panel} ")]
        check(len(rects) == 1, f"the scene reports where the {panel} is ({rects})")
        if rects:
            x, y, pw, ph = rects[0]
            check(x >= 0 and y >= 0 and x + pw <= 1920 and y + ph <= 1080,
                  f"the {panel} ({x:.0f}, {y:.0f}, {pw:.0f}x{ph:.0f}) is inside the picture")


def main():
    what, godot, project, work = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3]), pathlib.Path(sys.argv[4])
    if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
        print("skipped: no display")
        return 77
    {"farm": farm, "sky": sky, "post": post, "menu": menu, "battle": battle, "hunt": hunt, "shop": shop, "mail": mail,
     "health": health, "legacy": legacy, "cages": cages,
     "practice": practice}[what](godot, project, work)
    print(f"{what}: " + ("all checks passed" if not failures else f"{failures} check(s) failed"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
