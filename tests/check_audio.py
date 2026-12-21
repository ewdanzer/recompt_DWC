"""Compares the port's sound with the melonDS reference: the music, its loudness, and its timing against the pictures.

usage: python3 -I tests/check_audio.py <dwc-native> <rom.nds> <golden folder> <input script>

golden/ (tools/golden.sh, never committed) holds audio.wav and hashes.txt of the same route in melonDS. The port keeps
the DS's clock only approximately, so each piece of music starts a little early or late; two-second pieces of it are
looked for around the same time in the reference. In the intro video the sound and the pictures must be early by the
same amount, or the video runs out of step with its music.
"""
import array
import math
import os
import subprocess
import sys
import tempfile
import wave

GOLDEN_CLOCK = "2010-01-01T12:00:00"  # what tools/capture starts the DS's clock at
FRAMES = 12000
FPS = 33513982 / 560190
STEP, FINE = 24, 4            # 48 kHz averaged down to 2 kHz to find the music, to 12 kHz to compare it
RATE, SUB = 48000 // STEP, STEP // FINE
WINDOW, REACH = 2 * RATE, int(0.4 * RATE)
VIDEO = (605, 2690)           # frames of the intro video
IN_STEP = 2.0                 # frames that picture and sound may be apart: half a picture of the video


def load(path):
    with wave.open(path) as w:
        assert (w.getframerate(), w.getnchannels(), w.getsampwidth()) == (48000, 2, 2), path
        raw = array.array("h", w.readframes(w.getnframes()))
    fine = [sum(raw[i:i + 2 * FINE]) / (2 * FINE) for i in range(0, len(raw) // (2 * STEP) * (2 * STEP), 2 * FINE)]
    return [sum(fine[i:i + SUB]) / SUB for i in range(0, len(fine), SUB)], fine, len(raw) / 2 / 48000


def loudness(x):
    return math.sqrt(math.sumprod(x, x) / len(x))


def best_lag(x, ref, at, lags):
    """The best correlation of `x`, taken from the port at `at`, with the reference, and the lag that gives it."""
    mean = sum(x) / len(x)
    x = [v - mean for v in x]
    ex = math.sumprod(x, x)
    best = (0.0, 0)
    for lag in lags:
        y = ref[at + lag:at + lag + len(x)] if at + lag >= 0 else []
        if len(y) < len(x):
            continue
        ey = math.sumprod(y, y)
        if ex > 0 and ey > 0:
            best = max(best, (math.sumprod(x, y) / math.sqrt(ex * ey), lag))
    return best


def match(port, ref, at):
    """How well the port's window at `at` matches the reference, and how much earlier the port is (seconds)."""
    lag = best_lag(port[0][at:at + WINDOW], ref[0], at, range(-REACH, REACH + 1))[1] * SUB
    found = best_lag(port[1][at * SUB:(at + WINDOW) * SUB], ref[1], at * SUB, range(lag - SUB, lag + SUB + 1))
    return found[0], found[1] / (RATE * SUB)


def first_seen(path):
    seen = {}
    with open(path) as f:
        for line in f:
            frame, picture = line.split()[:2]
            seen.setdefault(picture, int(frame))
    return seen


def main():
    if len(sys.argv) != 5:
        print(__doc__, file=sys.stderr)
        return 2
    native, rom, golden, script = sys.argv[1:]
    with tempfile.TemporaryDirectory() as tmp:
        sound, hashes = os.path.join(tmp, "audio.wav"), os.path.join(tmp, "hashes.txt")
        run = subprocess.run([native, rom, "--headless", "--rtc", GOLDEN_CLOCK, "--input", script, "--exit-after-frames",
                              str(FRAMES), "--audio-out", sound, "--frame-hash", hashes], capture_output=True, text=True)
        if run.returncode != 0:
            print(run.stdout[-1500:], run.stderr[-1500:], f"dwc-native exited with {run.returncode}", sep="\n")
            return 1
        (*tracks, seconds), pictures = load(sound), first_seen(hashes)
    (*ref_tracks, _), ref_pictures = load(os.path.join(golden, "audio.wav")), first_seen(os.path.join(golden, "hashes.txt"))
    port, ref = tracks[0], ref_tracks[0]
    bad = 0

    def check(ok, what):
        nonlocal bad
        bad += not ok
        print(f"{'ok   ' if ok else 'WRONG'} {what}")

    check(abs(seconds - FRAMES / FPS) < 0.1, f"{seconds:.2f} s of sound for {FRAMES / FPS:.2f} s of game")
    start = 12 * RATE  # the logos before are silent
    check(max(map(abs, port[:8 * RATE])) == 0, "silent before the intro video, as in the reference")
    windows = {at: match(tracks, ref_tracks, at) for at in range(start, len(port) - WINDOW - REACH, 6 * RATE)}
    good = [c for c, _ in windows.values() if c >= 0.9]
    check(len(good) >= 0.8 * len(windows),
          f"music: {len(good)} of {len(windows)} pieces match the reference (the others hold a change of track or effects)")
    level = [loudness(port[at:at + WINDOW]) / max(loudness(ref[at:at + WINDOW]), 1e-9) for at in windows]
    check(0.95 < sum(level) / len(level) < 1.05 and min(level) > 0.5,
          f"loudness: {sum(level) / len(level):.3f} of the reference on average, {min(level):.2f} at least")

    video = [at for at in windows if VIDEO[0] / FPS < at / RATE < VIDEO[1] / FPS - 2]
    sound_early = sum(windows[at][1] for at in video) / len(video) * FPS
    early = [ref_pictures[p] - f for p, f in pictures.items() if VIDEO[0] < f < VIDEO[1] and p in ref_pictures]
    check(len(early) > 400, f"video: {len(early)} pictures found in the reference")
    in_step = sum(abs(e - sound_early) <= IN_STEP for e in early)
    check(in_step >= 0.95 * len(early) > 0,
          f"video: {in_step} of {len(early)} pictures in step with the sound "
          f"({sum(early) / max(len(early), 1):.1f} and {sound_early:.1f} frames earlier than in the reference)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
