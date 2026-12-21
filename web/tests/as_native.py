#!/usr/bin/env python3
"""Runs the same input in the browser version's engine (in Node) and in the native program, at the same time, and
compares every frame: the picture and the whole state of the memory.

    python3 -I web/tests/as_native.py --node NODE --site DIR --rom ROM --native DWC_NATIVE --frames N SCRIPT...
"""
import argparse
import pathlib
import re
import subprocess
import sys
import tempfile

parser = argparse.ArgumentParser()
for name in ("node", "site", "rom", "native"):
    parser.add_argument(f"--{name}", required=True)
parser.add_argument("--frames", type=int, required=True)
parser.add_argument("scripts", nargs="+")
args = parser.parse_args()

with tempfile.TemporaryDirectory() as folder:
    here, there = pathlib.Path(folder, "web.txt"), pathlib.Path(folder, "native.txt")
    common = [a for s in args.scripts for a in ("--input", s)] + ["--exit-after-frames", str(args.frames)]
    runner = pathlib.Path(__file__).with_name("run.mjs")
    programs = [subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) for command in (
        [args.node, str(runner), args.site, args.rom, *common, "--frame-hash", str(here)],
        [args.native, args.rom, "--headless", *common, "--frame-hash", str(there)])]
    output = [p.communicate()[0] for p in programs]
    if any(p.returncode for p in programs):
        sys.exit("\n".join(output))
    web, native = here.read_text().splitlines(), there.read_text().splitlines()

print(output[0].splitlines()[-1])
different = next((i for i, (a, b) in enumerate(zip(web, native)) if a != b), None)
if different is not None:
    sys.exit(f"frame {different + 1} differs:\n  web    {web[different]}\n  native {native[different]}")
if len(web) != args.frames or len(native) != args.frames:
    sys.exit(f"{len(web)} frames in the browser version, {len(native)} in the native program, {args.frames} expected")
if not re.search(r"\b0 instructions interpreted", output[0]):
    sys.exit("some of the game was interpreted")
print(f"all {args.frames} frames are the same")
