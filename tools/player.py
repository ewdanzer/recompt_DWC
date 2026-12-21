"""Plays the port from a Python program that can look at the game: taps, pictures, main RAM (dwc-native --control).

    from player import Game
    g = Game(save="build/x.sav")      # headless; the save file is read and written
    g.run(640); g.keys("START"); g.tap(128, 90); g.shot("build/x.png")
    g.u32(0x021DA660); g.overlay()    # a word of main RAM; which ARM9 overlays are resident
    g.close("build/x.txt")            # the events played, as an input script: replay it with --input, or in ydie-capture

Pictures, dumps and saves are game data: keep them under build/. Runs on the system's Python; needs no package.
"""
import os
import struct
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


class Ended(Exception):
    """The game process is gone: str() holds the end of its log."""


def rom_overlays(path):
    """ARM9 overlay id -> (RAM address, the first KB of its code), from the ROM's overlay table and FAT."""
    with open(path, "rb") as f:
        rom = f.read()
    (fat,), (table, size) = struct.unpack_from("<I", rom, 0x48), struct.unpack_from("<II", rom, 0x50)
    out = {}
    for at in range(table, table + size, 32):
        ident, ram, ram_size, _, _, _, file_id, _ = struct.unpack_from("<8I", rom, at)
        start = struct.unpack_from("<I", rom, fat + file_id * 8)[0]
        out[ident] = (ram, rom[start:start + min(ram_size, 0x400)])
    return out


class Game:
    def __init__(self, save=None, rom=None, native=None, options=(), env=None):
        self.rom = rom or os.path.join(ROOT, "rom", "YDIE.nds")
        cmd = [native or os.path.join(ROOT, "build", "dev", "dwc-native"), self.rom, "--headless", "--control", *options]
        if save:
            cmd += ["--save", save]
        self.log, self.events, self.frame, self._overlays = [], [], 1, None
        self.p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                  errors="replace", env={**os.environ, **(env or {})})

    def ask(self, line):
        try:
            self.p.stdin.write(line + "\n")
            self.p.stdin.flush()
        except BrokenPipeError:
            pass
        for reply in self.p.stdout:
            if reply.startswith("> error"):
                raise ValueError(f"{line}: {reply[9:].strip()}")
            if reply.startswith("> "):
                return reply[2:].strip()
            self.log.append(reply)
        raise Ended(f"exit code {self.p.wait()} after frame {self.frame}\n" + "".join(self.log[-30:]))

    def run(self, frames):
        self.frame = int(self.ask(f"run {frames}").split()[1])

    def event(self, hold, what, wait):
        """An event on the next frame, then `wait` frames after its end."""
        line = f"{self.frame + 1} {hold} {what}"
        self.ask(line)
        self.events.append(line)
        self.run(hold + wait)

    def tap(self, x, y, wait=60, hold=6):
        self.event(hold, f"TOUCH {x} {y}", wait)

    def drag(self, x0, y0, x1, y1, hold=20, wait=60, rest=0):
        """`rest`: frames to keep the stylus still at the end (what is dragged then stops)."""
        self.event(hold, f"DRAG {x0} {y0} {x1} {y1}", 0 if rest else wait)
        if rest:
            self.event(rest, f"TOUCH {x1} {y1}", wait)

    def keys(self, names, wait=60, hold=6):
        self.event(hold, names, wait)

    def read(self, address, size):
        return bytes.fromhex(self.ask(f"read {address:08x} {size}"))

    def u32(self, address):
        return struct.unpack("<I", self.read(address, 4))[0]

    def write(self, address, word):
        self.ask(f"write {address:08x} {word & 0xFFFFFFFF:08x}")

    def shot(self, path):
        self.ask(f"shot {path}")

    def overlay(self):
        if self._overlays is None:
            self._overlays = rom_overlays(self.rom)
        slots = {}
        for ident, (ram, code) in self._overlays.items():
            have = slots.setdefault(ram, self.read(ram, 0x400))
            if have.startswith(code):
                yield ident

    def close(self, script=None):
        """Ends the game; writes what was played as an input script. Returns the exit code."""
        if script:
            with open(script, "w") as f:
                f.write("\n".join(self.events) + "\n")
        self.p.stdin.close()
        self.log += self.p.stdout.readlines()
        return self.p.wait()
