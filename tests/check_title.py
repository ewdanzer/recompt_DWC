"""Plays past the tutorial to the first title match (Spring, day 3, "Ace of Spring"), wins it and goes home.

usage: python3 -I tests/check_title.py <dwc-native> <rom.nds> <tests/scenarios> [options of dwc-native]

The scene that hands over the title's medal is a coroutine that the game makes with setjmp and longjmp: recompiled
as ordinary functions, it began again on every frame and the game never left it. The Digimon's strength is written to
memory before the match, so that it always wins: the test is about what comes after.
"""
import os
import re
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools"))
from player import Ended, Game  # noqa: E402

ROUTE = ("boot_to_hub.txt", "hub_to_hunt.txt", "hunt_to_battle.txt")
ROUTE_FRAMES = 38400
BASE, CALENDAR, MATCH_MENU, BATTLE, RESULT = 18, 1, 10, 19, 8  # overlays
GAME = 0x02103468                                    # pointer to the game's global state, and in it:
MONEY, TEAM = 0x1574, 0x1E21C                        # bits; the first Digimon's HP, TP, and so on
FEE, PRIZE = 100, 5300
bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(f"{'ok   ' if ok else 'WRONG'} {what}")
    return ok


def until(g, overlay, frames, tap=None):
    """Runs until `overlay` is in the slot, tapping at `tap` every 100 frames. Returns whether it came."""
    end = g.frame + frames
    while g.frame < end:
        if overlay in g.overlay():
            return True
        g.tap(*tap, 94) if tap else g.run(100)
    return False


def main():
    if len(sys.argv) < 4:
        print(__doc__, file=sys.stderr)
        return 2
    native, rom, scenarios, *options = sys.argv[1:]
    with tempfile.TemporaryDirectory() as tmp:
        g = Game(save=os.path.join(tmp, "game.sav"), rom=rom, native=native,
                 options=["--rtc", "2010-01-01T12:00:00", *options])
        for name in ROUTE:
            with open(os.path.join(scenarios, name)) as f:
                for line in filter(None, (part.split("#")[0].strip() for part in f)):
                    g.ask(line)
        g.run(ROUTE_FRAMES - g.frame)
        # The tutorial match's result, the last words of the tutorial, and day 1, on which the first Digimon hatches.
        check(until(g, BASE, 1000, (128, 20)), f"the farm after the tutorial match (frame {g.frame})")
        while g.frame < 40200:
            g.tap(128, 20, 94)
        state = g.u32(GAME)

        # End Day: the book icon, End Day, Yes; the game saves, the calendar, the next morning. A Digimon that
        # digivolves covers the farm for a while, and the taps are lost.
        mornings = 0
        for _ in range(8):
            if mornings == 2:
                break
            g.tap(193, 178)
            g.tap(167, 162)
            g.tap(86, 94)
            if until(g, CALENDAR, 600):
                g.run(200)
                mornings += until(g, BASE, 2000, (128, 90))
            g.run(600)
        check(mornings == 2, f"day 3 (frame {g.frame})")

        for word, value in enumerate((9999, 99, 9999, 99, 999, 999, 999, 999)):  # HP, TP and their maxima, the rest
            g.write(state + TEAM + 4 * word, value)
        money = g.u32(state + MONEY)
        g.tap(219, 178)                                  # the door icon
        g.tap(86, 145)                                   # Battle
        check(until(g, MATCH_MENU, 1000), f"the match menu (frame {g.frame})")
        g.run(100)
        for x, y, wait in ((90, 150, 100), (90, 150, 200),            # Title Match
                           (120, 95, 100), (120, 95, 150), (86, 136, 150),  # Ace of Spring, enter: Yes
                           (48, 130, 120), (128, 85, 130),            # the podium, the team's only place
                           (70, 97, 60), (202, 96, 130),              # the first Digimon, OK
                           (208, 178, 130), (128, 178, 100)):         # Return, Battle
            g.tap(x, y, wait)
        check(g.u32(state + MONEY) == money - FEE, "the entrance fee is paid")
        check(until(g, BATTLE, 1000), f"the match (frame {g.frame})")
        check(until(g, RESULT, 12000), f"the result (frame {g.frame})")
        check(until(g, BASE, 5000, (128, 90)), f"home after the medal and the prize (frame {g.frame})")
        check(g.u32(state + MONEY) == money - FEE + PRIZE, "the prize is paid")
        g.run(100)
        check(g.close() == 0, "the game ends normally")
        log = "".join(g.log)
        check(re.search(r"instructions: 0 interpreted", log), "nothing ran in the interpreter")
    print("title match:", "FAILED" if bad else "ok")
    return 1 if bad else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Ended as e:
        print("WRONG the game ended early:", e)
        sys.exit(1)
