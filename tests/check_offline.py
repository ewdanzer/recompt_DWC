"""Tries the game's multiplayer menus with no network: it must say so, go on, and never touch this computer's network.

usage: python3 -I tests/check_offline.py <dwc-native> <rom.nds> <tests/scenarios>

A new game up to its first save, then tests/scenarios/multiplayer_offline.txt on it: Nintendo Wi-Fi Connection until its
error message, both sides of DS Wireless Communications with nobody near, back to the base, and Save & Quit.
"""
import os
import struct
import subprocess
import sys
import tempfile

SAVE_FRAMES, OFFLINE_FRAMES = 9400, 9600  # whole runs of new_game_and_save.txt and multiplayer_offline.txt
CONNECTING, FAILED = 3700, 5550           # while the game tries to connect; its error message is on screen
ERROR = 0x021DA660                        # the number of the error that message shows
NO_ANSWER = 52000                         # the access point is there and gives no address: no network behind it
bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(f"{'ok   ' if ok else 'WRONG'} {what}")


def read(path):
    with open(path, "rb") as f:
        return f.read()


def main():
    if len(sys.argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    native, rom, scenarios = sys.argv[1:]
    with tempfile.TemporaryDirectory() as tmp:
        save = os.path.join(tmp, "game.sav")

        def play(script, frames, *options):
            run = subprocess.run([native, rom, "--headless", "--save", save, "--exit-after-frames", str(frames),
                                  "--input", os.path.join(scenarios, script), *options],
                                 capture_output=True, text=True, errors="replace")
            return run.returncode, run.stdout + run.stderr

        code, log = play("new_game_and_save.txt", SAVE_FRAMES)
        check(code == 0 and os.path.exists(save), f"a game to continue (exit code {code})")
        before = read(save) if os.path.exists(save) else b""

        dumps = [os.path.join(tmp, f"{frame}.bin") for frame in (CONNECTING, FAILED)]
        code, log = play("multiplayer_offline.txt", OFFLINE_FRAMES,
                         "--ram-dump", str(CONNECTING), dumps[0], "--ram-dump", str(FAILED), dumps[1])
        check(code == 0, f"the multiplayer menus, to the end (exit code {code})")
        if code == 0:
            error = [struct.unpack_from("<i", read(d), ERROR - 0x02000000)[0] for d in dumps]
            check(error[0] != NO_ANSWER, "Nintendo Wi-Fi Connection: still trying after 3 s")
            check(error[1] == NO_ANSWER, f"then its error message: number {error[1]} (wanted {NO_ANSWER})")
        net = [line for line in log.splitlines() if line.startswith(("net", "- q")) or "nintendowifi" in line]
        check(not net, f"nothing asked of this computer's network{': ' + net[0] if net else ''}")
        check("interpreter: first entry" not in log, "all of it recompiled")
        after = read(save)
        check(len(after) == len(before) and after != before, "back at the base, Save & Quit writes the game")
        if bad:
            print(log[-3000:])
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
