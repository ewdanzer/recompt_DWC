"""Runs dwc-native without a window and checks its pictures against the melonDS reference of milestone M2.

usage: python3 -I tests/check_golden_frames.py <dwc-native> <rom.nds> <golden/hashes.txt> FRAME...

The reference (golden/hashes.txt, written by tools/golden.sh, never committed) holds one "frame picture_hash" line per
frame. The recompiled game keeps the DS's clock only approximately, so most frames match the reference a few frames
early or late; the frames given here are ones that must match exactly.
"""
import os
import subprocess
import sys
import tempfile


GOLDEN_CLOCK = "2010-01-01T12:00:00"  # what tools/capture starts the DS's clock at


def read_hashes(path):
    with open(path) as f:
        return {int(parts[0]): parts[1] for parts in (line.split() for line in f) if len(parts) >= 2}


def main():
    if len(sys.argv) < 5:
        print(__doc__, file=sys.stderr)
        return 2
    native, rom, golden_path = sys.argv[1:4]
    frames = [int(f) for f in sys.argv[4:]]
    golden = read_hashes(golden_path)
    with tempfile.TemporaryDirectory() as tmp:
        log = os.path.join(tmp, "hashes.txt")
        run = subprocess.run([native, rom, "--headless", "--rtc", GOLDEN_CLOCK, "--exit-after-frames", str(max(frames)),
                              "--frame-hash", log],
                             capture_output=True, text=True)
        print("\n".join(line for line in run.stdout.splitlines() if line.startswith("dwc-native")))
        if run.returncode != 0:
            print(run.stdout[-2000:], run.stderr[-2000:], sep="\n", file=sys.stderr)
            print(f"dwc-native exited with {run.returncode}", file=sys.stderr)
            return 1
        ours = read_hashes(log)
    bad = 0
    for f in frames:
        same = ours.get(f) == golden.get(f)
        bad += not same
        print(f"frame {f}: {ours.get(f)} vs golden {golden.get(f)}: {'identical' if same else 'DIFFERENT'}")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
