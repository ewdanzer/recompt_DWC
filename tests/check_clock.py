"""Runs dwc-native and checks the date and time the game itself read at boot.

usage: python3 -I tests/check_clock.py <dwc-native> <rom.nds>

NitroSDK keeps the clock it read at power-on in the system area at the end of main RAM (0x027FFDE8, BCD: year, month,
day, weekday, hour, minute, second). --rtc must set it, tests must get a fixed one, and a normal run (a window, here on
SDL's offscreen driver) must get the PC's local time.
"""
import datetime
import os
import subprocess
import sys
import tempfile

CLOCK = 0x027FFDE8 - 0x02400000  # main RAM is 4 MB, mirrored
FRAMES = 120
NO_KEYS = "600 1 A\n"  # a script whose first key comes after the run ends


def bcd(b):
    return (b >> 4) * 10 + (b & 15)


def boot_clock(native, rom, tmp, args, env=None):
    dump = os.path.join(tmp, "ram.bin")
    run = subprocess.run([native, rom, "--no-save", "--unpaced", "--exit-after-frames", str(FRAMES),
                          "--ram-dump", str(FRAMES), dump, *args], capture_output=True, text=True,
                         env={**os.environ, "SDL_VIDEO_DRIVER": "offscreen", "SDL_AUDIO_DRIVER": "dummy", **(env or {})})
    if run.returncode != 0:
        print(f"{args}: exit code {run.returncode}\n{run.stdout[-1500:]}{run.stderr[-1500:]}")
        return None
    with open(dump, "rb") as f:
        f.seek(CLOCK)
        year, month, day, weekday, hour, minute, second = f.read(7)
    os.unlink(dump)
    when = datetime.datetime(2000 + bcd(year), bcd(month), bcd(day), bcd(hour & 0x3F), bcd(minute), bcd(second))
    if weekday != when.isoweekday() % 7:  # the DS counts from Sunday
        print(f"{args}: the game read weekday {weekday} for {when}")
        return None
    return when


def main():
    if len(sys.argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    native, rom = sys.argv[1:]
    bad = 0

    def check(what, got, low, high):
        nonlocal bad
        ok = got is not None and low <= got <= high
        bad += not ok
        print(f"{what}: the game read {got}, expected {low} to {high}: {'ok' if ok else 'WRONG'}")

    boot = datetime.timedelta(seconds=2)  # the game reads the clock a little after power-on
    with tempfile.TemporaryDirectory() as tmp:
        script = os.path.join(tmp, "input.txt")
        with open(script, "w") as f:
            f.write(NO_KEYS)
        fixed = datetime.datetime(2000, 1, 1)
        check("--headless", boot_clock(native, rom, tmp, ["--headless"]), fixed, fixed + boot)
        check("--input", boot_clock(native, rom, tmp, ["--input", script]), fixed, fixed + boot)
        for text in ("2024-02-29T23:58:50", "2031-07-04T12:00:00"):
            t = datetime.datetime.fromisoformat(text)
            check(f"--headless --rtc {text}", boot_clock(native, rom, tmp, ["--headless", "--rtc", text]), t, t + boot)
        t = datetime.datetime(2015, 10, 21, 7, 28)
        check("--rtc in a window", boot_clock(native, rom, tmp, ["--rtc", t.isoformat()]), t, t + boot)
        # A zone nobody uses, so that UTC or the PC's own zone cannot pass for it.
        zone = datetime.timezone(datetime.timedelta(hours=-7, minutes=-13))
        now = lambda: datetime.datetime.now(zone).replace(tzinfo=None, microsecond=0)
        before = now()
        got = boot_clock(native, rom, tmp, [], {"TZ": "<-0713>7:13"})
        check("the PC's local time", got, before, now() + boot)
        run = subprocess.run([native, rom, "--headless", "--exit-after-frames", "1", "--rtc", "2023-02-29T00:00:00"],
                             capture_output=True, text=True)
        refused = run.returncode == 2 and "--rtc wants" in run.stderr
        bad += not refused
        print(f"a date that does not exist: {'refused' if refused else 'NOT REFUSED'}")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
