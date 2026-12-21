"""Drives dwc-native from outside, frame by frame (--control): what tools/player.py is built on.

usage: python3 -I tests/check_control.py <dwc-native> <rom.nds>
"""
import os
import struct
import subprocess
import sys
import tempfile

EVENTS = ["640 6 START", "1040 6 TOUCH 128 90", "1150 20 DRAG 40 40 200 150"]  # skips the video, opens the title's menu
FRAMES = 1300
bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(f"{'ok   ' if ok else 'WRONG'} {what}")


def main():
    if len(sys.argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    native, rom = sys.argv[1:]
    with open(rom, "rb") as f:
        header = f.read(0x40)
        rom_at, _, ram_at, size = struct.unpack_from("<4I", header, 0x20)
        f.seek(rom_at + 0x800)
        code = f.read(16)
    with tempfile.TemporaryDirectory() as tmp:
        script, hashes, shot = (os.path.join(tmp, n) for n in ("in.txt", "hash.txt", "shot.png"))

        # The same events from a file, for reference.
        with open(script, "w") as f:
            f.write("\n".join(EVENTS) + "\n")
        subprocess.run([native, rom, "--headless", "--exit-after-frames", str(FRAMES), "--input", script,
                        "--frame-hash", hashes + "1"], check=True, capture_output=True)

        p = subprocess.Popen([native, rom, "--headless", "--control", "--frame-hash", hashes + "2"],
                             stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)

        def ask(line):
            p.stdin.write(line + "\n")
            p.stdin.flush()
            for reply in p.stdout:
                if reply.startswith("> "):
                    return reply[2:].strip()
            return "(ended)"

        check(ask("run 299") == "frame 300", "stops after the frames it was asked for")
        got = ask(f"read {ram_at + 0x800:08x} 16")
        check(got == code.hex(), "reads the main RAM: the game's code, as in the ROM")
        before = struct.unpack("<I", bytes.fromhex(ask("read 023f0000 4")))[0]
        ask("write 023f0000 1234abcd")
        check(ask("read 023f0000 4") == "cdab3412", "writes a word of it")
        for line, what in (("read 01ff8000 4", "an address outside the main RAM"), ("read 023ffffe 4", "a read past its end"),
                           ("100 6 A", "an event in the past"), ("500 6 TOUCH 300 10", "a point off the screen"),
                           ("run -5", "a run backwards"), ("jump 3", "an unknown command")):
            check(ask(line).startswith("error"), f"refuses {what}")
        ask(f"write 023f0000 {before:08x}")
        ask("run 100")
        for e in EVENTS:
            check(ask(e) == "ok", f"takes the event '{e}'")
        check(ask(f"run {FRAMES - 400}") == f"frame {FRAMES}", "runs on")
        check(ask(f"shot {shot}") == "ok" and os.path.getsize(shot) > 1000, "takes a picture")
        p.stdin.close()  # the end of the commands ends the game
        check(p.wait(timeout=20) == 0, "ends with its commands")
        with open(hashes + "1") as a, open(hashes + "2") as b:
            one, two = a.read().splitlines(), b.read().splitlines()
        same = sum(x == y for x, y in zip(one, two))
        check(len(two) == same == FRAMES, f"plays like the same events from --input ({same} of {FRAMES} frames)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
