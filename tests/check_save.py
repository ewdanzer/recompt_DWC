"""Saves in the game, restarts it, loads the save, and starts it on damaged saves.

usage: python3 -I tests/check_save.py <dwc-native> <rom.nds> <tests/scenarios>

1. A new game with no save file, up to Save & Quit: the file must appear.
2. A second run on it, Continue: the base (overlay 18) must be back with the same game state, and saving again must work.
3. Saves cut short by a crash or damaged: the game must come up every time, continue from the newest good record it
   has (the save memory is a ring of records) or offer a new game, and leave the file alone.
4. A save that cannot be read: the port must refuse to start, instead of writing a new game over it.
"""
import concurrent.futures
import os
import random
import struct
import subprocess
import sys
import tempfile

BASE = 18  # the overlay of the base screen
SAVE_FRAMES, BEFORE = 9400, 9130    # new_game_and_save.txt: whole run, just before the tap that saves
LOAD_FRAMES, AFTER = 2500, 1850     # continue_and_save.txt: whole run, just after the base appears
GAME = 0x02103468                   # pointer to the game's global state
STATE = range(0x158, 0xFB0, 4)      # the part of it that a save must bring back
RECORDS = 0xC                       # save file: 8-byte signature, 4 bytes, then the records
bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(f"{'ok   ' if ok else 'WRONG'} {what}")


def overlay_code(rom, ident):
    """RAM address and first KB of an ARM9 overlay, from the ROM's overlay table and FAT."""
    with open(rom, "rb") as f:
        data = f.read()
    (fat,), (table,) = struct.unpack_from("<I", data, 0x48), struct.unpack_from("<I", data, 0x50)
    number, ram, _, _, _, _, file_id, _ = struct.unpack_from("<8I", data, table + ident * 32)
    assert number == ident
    start = struct.unpack_from("<I", data, fat + file_id * 8)[0]
    return ram, data[start:start + 0x400]


def read(path):
    with open(path, "rb") as f:
        return f.read()


def write(path, data):
    with open(path, "wb") as f:
        f.write(data)
    return path


def state(ram):
    at = struct.unpack_from("<I", ram, GAME - 0x02000000)[0] - 0x02000000
    return [struct.unpack_from("<I", ram, at + i)[0] for i in STATE]


def main():
    if len(sys.argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    native, rom, scenarios = sys.argv[1:]
    base_at, base_code = overlay_code(rom, BASE)

    with tempfile.TemporaryDirectory() as tmp:
        def play(save, script, frames, dump_at):
            """Exit code, log, main RAM after `dump_at` (None if the run did not get there)."""
            dump = save + ".ram"
            run = subprocess.run([native, rom, "--headless", "--save", save, "--exit-after-frames", str(frames),
                                  "--input", os.path.join(scenarios, script), "--ram-dump", str(dump_at), dump],
                                 capture_output=True, text=True, errors="replace")
            return run.returncode, run.stdout + run.stderr, read(dump) if os.path.exists(dump) else None

        def in_base(ram):
            return ram is not None and ram[base_at - 0x02000000:].startswith(base_code)

        save = os.path.join(tmp, "game.sav")
        code, log, before = play(save, "new_game_and_save.txt", SAVE_FRAMES, BEFORE)
        check(code == 0 and in_base(before), "new game: reached the base")
        if not os.path.exists(save):
            check(False, "Save & Quit: no save file\n" + log[-1500:])
            return 1
        first = read(save)
        check(len(first) == 8192 and first.startswith(b"DIGICHMP"), "Save & Quit: wrote an 8 KB save")

        code, log, after = play(save, "continue_and_save.txt", LOAD_FRAMES, AFTER)
        check(code == 0 and in_base(after), "restart, Continue: back in the base")
        if before is not None and after is not None:
            saved, loaded = state(before), state(after)
            check(saved == loaded and sum(map(bool, saved)) > 50, "the game state is the one that was saved")
        second = read(save)
        check(second != first, "Save & Quit again: the file changed")

        # The records of the second save: the first run's are followed by a new one.
        records, at = [], RECORDS
        while struct.unpack_from("<H", second, at + 2)[0] not in (0, 0xFFFF):
            records.append(at)
            at += 4 + struct.unpack_from("<H", second, at + 2)[0]
        check(len(records) == 3 and struct.unpack_from("<H", first, records[2])[0] == 0xFFFF,
              f"the saves are records side by side: {[hex(r) for r in records]}")
        if len(records) != 3:
            return 1

        def broken(data, *where):
            data = bytearray(data)
            for i in where:
                data[i] ^= 0x55
            return bytes(data)

        def cut(size):
            """The second save as if the power had gone after `size` bytes of its new record."""
            data = bytearray(first)
            data[records[1]:records[1] + 4] = second[records[1]:records[1] + 4]  # the old record's 'newest' mark goes first
            data[records[2]:records[2] + size] = second[records[2]:records[2] + size]
            return bytes(data)

        middle = [r + 0x100 for r in records]
        cases = {  # name: (save, whether Continue must work)
            "interrupted before the record": (cut(0), True),
            "interrupted in the record": (cut(300), True),
            "newest record damaged": (broken(second, middle[2]), True),
            "every record damaged": (broken(second, *middle), False),
            "signature damaged": (broken(second, 2), False),
            "impossible record sizes": (broken(second, *(r + i for r in records for i in (2, 3))), False),
            "empty file": (b"", False),
            "first 256 bytes only": (second[:256], False),
            "erased": (b"\xff" * 8192, False),
            "zeros": (bytes(8192), False),
            "random bytes": (random.Random(1).randbytes(8192), False),
            "another emulator's footer": (second + b"|<--Snip above here" + bytes(100), True),
        }

        def start(item):
            name, (data, _) = item
            path = write(os.path.join(tmp, name.replace(" ", "_") + ".sav"), data)
            code, log, ram = play(path, "continue_and_save.txt", AFTER, AFTER)
            return code, log, in_base(ram), read(path) == data

        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            for (name, (_, loads)), (code, log, base, same) in zip(cases.items(), pool.map(start, cases.items())):
                check(code == 0, f"{name}: {'runs' if code == 0 else f'exit code {code}' + chr(10) + log[-800:]}")
                check(base == loads, f"{name}: {'continues' if base else 'does not continue'}")
                check(same, f"{name}: the file is as it was")

        if os.geteuid() != 0:
            path = write(os.path.join(tmp, "locked.sav"), second)
            os.chmod(path, 0)
            code, log, _ = play(path, "continue_and_save.txt", 1, 1)
            os.chmod(path, 0o600)
            check(code == 1 and "locked.sav" in log and read(path) == second, "a save that cannot be read: refused, kept")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
