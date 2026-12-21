"""Replays a scripted route twice and checks that the port is deterministic and stays recompiled.

usage: python3 -I tests/replay/check_replay.py <dwc-native> <rom.nds> --frames N --input SCRIPT [--input SCRIPT ...]
                                               [--interp-allowed LO-HI ...] [--expect-overlay FRAME:ID ...]

Both runs go side by side with the same input (dwc-native --headless: fixed clock, no save, no pacing). Every frame's
picture hash and state hash (dwc-native --frame-hash) must be the same in both. Then every guest address the run
entered the interpreter at must lie in one of the --interp-allowed ranges (hex, end exclusive): any other address is
code the recompiler missed on this route.

Two equal runs say nothing about where they went, so --expect-overlay pins the route: after FRAME, main RAM must hold
the code of ARM9 overlay ID (read from the ROM itself). A stroke or touch that stops landing then fails the test.
"""
import argparse
import os
import re
import struct
import subprocess
import sys
import tempfile


def read_lines(path):
    with open(path) as f:
        return f.read().splitlines()


def read_overlays(path):
    """ARM9 overlay id -> (RAM address, first KB of its code), from the ROM's overlay table and FAT."""
    with open(path, "rb") as f:
        rom = f.read()
    (fat,), (table, size) = struct.unpack_from("<I", rom, 0x48), struct.unpack_from("<II", rom, 0x50)
    out = {}
    for at in range(table, table + size, 32):
        ident, ram, ram_size, _, _, _, file_id, _ = struct.unpack_from("<8I", rom, at)
        start = struct.unpack_from("<I", rom, fat + file_id * 8)[0]
        out[ident] = (ram, rom[start:start + min(ram_size, 0x400)])
    return out


def main():
    ap = argparse.ArgumentParser(usage=__doc__)
    ap.add_argument("native")
    ap.add_argument("rom")
    ap.add_argument("--frames", type=int, required=True)
    ap.add_argument("--input", action="append", default=[])
    ap.add_argument("--interp-allowed", action="append", default=[])
    ap.add_argument("--expect-overlay", action="append", default=[])
    args = ap.parse_args()
    allowed = []
    for r in args.interp_allowed:
        lo, hi = (int(v, 16) for v in r.split("-"))
        allowed.append((lo, hi))
    expected = [tuple(int(v) for v in e.split(":")) for e in args.expect_overlay]
    overlays = read_overlays(args.rom) if expected else {}

    with tempfile.TemporaryDirectory() as tmp:
        runs = []
        for i in (1, 2):
            cmd = [args.native, args.rom, "--headless", "--exit-after-frames", str(args.frames),
                   "--frame-hash", os.path.join(tmp, f"hashes{i}.txt")]
            for path in args.input:
                cmd += ["--input", path]
            if i == 1:
                for frame, _ in expected:
                    cmd += ["--ram-dump", str(frame), os.path.join(tmp, f"ram{frame}.bin")]
            runs.append(subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True))
        logs = [p.communicate()[0] for p in runs]
        print("\n".join(line for line in logs[0].splitlines() if line.startswith("dwc-native")))
        for i, (p, log) in enumerate(zip(runs, logs), 1):
            if p.returncode != 0:
                print(log[-3000:], file=sys.stderr)
                print(f"run {i}: dwc-native exited with {p.returncode}", file=sys.stderr)
                return 1
        a, b = (read_lines(os.path.join(tmp, f"hashes{i}.txt")) for i in (1, 2))

        resident = {}
        for frame, _ in expected:
            with open(os.path.join(tmp, f"ram{frame}.bin"), "rb") as f:
                ram = f.read()
            resident[frame] = [i for i, (at, code) in overlays.items() if ram[at - 0x02000000:].startswith(code)]

    bad = 0
    for frame, want in expected:
        if want in resident[frame]:
            print(f"frame {frame}: overlay {want} resident")
        else:
            print(f"frame {frame}: expected overlay {want}, found {resident[frame] or 'none'}: the route went elsewhere")
            bad += 1
    if len(a) != args.frames or len(b) != args.frames:
        print(f"expected {args.frames} hash lines, got {len(a)} and {len(b)}")
        bad += 1
    differ = [i for i, (x, y) in enumerate(zip(a, b)) if x != y]
    if differ:
        print(f"{len(differ)} frames differ between the two runs; first: '{a[differ[0]]}' vs '{b[differ[0]]}'")
        bad += 1
    else:
        print(f"two runs, {min(len(a), len(b))} frames: picture and state hashes identical")

    entries = [int(m.group(1), 16) for m in re.finditer(r"^  ([0-9a-f]{8}) +\d+ calls", logs[0], re.M)]
    outside = [e for e in entries if not any(lo <= e < hi for lo, hi in allowed)]
    print(f"interpreter entry points: {', '.join(f'{e:08x}' for e in entries) or 'none'}")
    if outside:
        print(f"entered the interpreter outside the allowed ranges at: {', '.join(f'{e:08x}' for e in outside)}")
        bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
