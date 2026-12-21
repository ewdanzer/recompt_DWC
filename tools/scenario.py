"""Runs dwc-native on scripted input and writes a contact sheet of its screens, to work out the next steps of a route.

usage: python3 -I tools/scenario.py --input tests/scenarios/boot_to_hub.txt [--input more.txt ...]
                                    --from 12000 --to 14000 --every 100 [--out build/scenario/sheet.png]
                                    [--cols 10] [--native build/dev/dwc-native] [--rom rom/YDIE.nds]

Every frame from --from to --to (step --every) becomes a tile: both screens, 256x384, labelled with the frame number.
The screenshots and the sheet are game pictures: they go under build/ (git-ignored), never into the repository.
Needs Pillow (pip install pillow).
"""
import argparse
import os
import subprocess
import sys
import tempfile

try:
    from PIL import Image, ImageDraw
except ImportError:
    sys.exit("tools/scenario.py needs Pillow: pip install pillow")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--input", action="append", default=[], help="input script (repeatable; events add up)")
    ap.add_argument("--from", dest="first", type=int, required=True)
    ap.add_argument("--to", dest="last", type=int, required=True)
    ap.add_argument("--every", type=int, default=100)
    ap.add_argument("--cols", type=int, default=10)
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "scenario", "sheet.png"))
    ap.add_argument("--native", default=os.path.join(ROOT, "build", "dev", "dwc-native"))
    ap.add_argument("--rom", default=os.path.join(ROOT, "rom", "YDIE.nds"))
    a = ap.parse_args()
    if a.first < 1 or a.last < a.first or a.every < 1:
        sys.exit("need 1 <= --from <= --to and --every >= 1")

    frames = list(range(a.first, a.last + 1, a.every))
    with tempfile.TemporaryDirectory() as tmp:
        cmd = [a.native, a.rom, "--headless", "--exit-after-frames", str(frames[-1])]
        for script in a.input:
            cmd += ["--input", script]
        for f in frames:
            cmd += ["--screenshot-at", str(f), os.path.join(tmp, f"f{f:06d}.png")]
        run = subprocess.run(cmd, capture_output=True, text=True)
        for line in run.stdout.splitlines():
            if line.startswith("dwc-native") or line.startswith("interpreter"):
                print(line)
        shots = [(f, os.path.join(tmp, f"f{f:06d}.png")) for f in frames]
        shots = [(f, p) for f, p in shots if os.path.exists(p)]
        if run.returncode != 0:
            print(run.stderr[-3000:], file=sys.stderr)
            print(f"dwc-native exited with {run.returncode} after {shots[-1][0] if shots else 0} shot frames",
                  file=sys.stderr)
        if not shots:
            return 1

        cols = min(a.cols, len(shots))
        rows = (len(shots) + cols - 1) // cols
        tile_w, tile_h, label = 256, 384, 12
        sheet = Image.new("RGB", (cols * (tile_w + 4), rows * (tile_h + label + 4)), (40, 40, 40))
        draw = ImageDraw.Draw(sheet)
        for i, (f, path) in enumerate(shots):
            x, y = (i % cols) * (tile_w + 4), (i // cols) * (tile_h + label + 4)
            with Image.open(path) as im:
                sheet.paste(im.convert("RGB"), (x, y + label))
            draw.text((x + 2, y), str(f), fill=(255, 255, 0))
        os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
        sheet.save(a.out)
    print(f"{len(shots)} frames -> {a.out}")
    return 0 if run.returncode == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
