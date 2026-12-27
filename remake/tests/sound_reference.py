#!/usr/bin/env python3
"""The remake's songs against the recompiled game's own sound (docs/plano-remake-som.md, task 3): the title's, the
narration's and the farm's, on the way from the boot to the farm. The spectrum over 12 seconds and the loudness of each side
must be the original's.
    sound_reference.py <dwc-native> <remake-extract> <rom> <audio folder> <input script> <work folder>
Everything it writes is derived from the ROM and stays in the work folder (build/).
"""
import pathlib
import subprocess
import sys
import wave

try:
    import numpy as np
except ImportError:
    print("numpy is not installed: skipped")
    sys.exit(77)

FPS = 33513982 / 560190
RATE = 48000
SECONDS = 12
# The song and the frames of the route where it plays alone (arm9:0x021083B4, docs/rom-facts.md, "Som").
SONGS = (("SEQ_N_01", 2720, 3190), ("SEQ_N_17", 3500, 7500), ("SEQ_U_06", 7700, 8900))
LEAST = 0.96  # the correlation of the spectra; another song of the game stays under 0.75


def load(path):
    with wave.open(str(path)) as w:
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, w.getnchannels()).astype(float)
        t = np.arange(int(len(x) * RATE / w.getframerate())) * w.getframerate() / RATE
    return np.stack([np.interp(t, np.arange(len(x)), x[:, c % x.shape[1]]) for c in (0, 1)], 1)


def spectrum(x, size=4096, hop=1024):
    frames = np.lib.stride_tricks.sliding_window_view(x.mean(1), size)[::hop] * np.hanning(size)
    power = np.abs(np.fft.rfft(frames))
    edges = (np.geomspace(60, 8000, 40) / RATE * size).astype(int)
    return np.log10(np.stack([power[:, a:max(b, a + 1)].mean(1) for a, b in zip(edges, edges[1:])], 1) + 30)


def normal(a):
    a = a - a.mean()
    return a / np.sqrt((a * a).sum() + 1e-9)


def best(ours, theirs):
    """The best correlation of `theirs` with a stretch of `ours`, and where it begins (in hops)."""
    wanted = normal(theirs)
    return max((float((normal(ours[i:i + len(wanted)]) * wanted).sum()), i) for i in range(len(ours) - len(wanted) + 1))


def main():
    native, extract, rom, audio, script, work = sys.argv[1:]
    work = pathlib.Path(work)
    work.mkdir(parents=True, exist_ok=True)
    subprocess.run([native, rom, "--headless", "--input", script, "--exit-after-frames", str(SONGS[-1][2] + 10), "--audio-out",
                    str(work / "port.wav")], check=True, capture_output=True)
    port, failures, spectra = load(work / "port.wav"), 0, {}
    for song, first, last in SONGS:
        subprocess.run([extract, "wav", audio, song, str(work / (song + ".wav"))], check=True)
        ours = load(work / (song + ".wav"))
        spectra[song] = spectrum(ours)
        at = int(first / FPS * RATE)
        theirs = port[at:min(int(last / FPS * RATE), at + SECONDS * RATE)]
        found, hop = best(spectra[song], spectrum(theirs))
        same = ours[hop * 1024:hop * 1024 + len(theirs)]
        loud = np.sqrt((same ** 2).mean(0)) / np.sqrt((theirs ** 2).mean(0))
        wrong = max(best(spectra[s], spectrum(theirs))[0] for s in spectra if s != song) if len(spectra) > 1 else 0.0
        ok = found >= LEAST and wrong < 0.9 and bool((abs(loud - 1) < 0.05).all())
        failures += not ok
        print(f"{'PASS' if ok else 'FAIL'} {song}: spectrum {found:.3f} (another song: {wrong:.3f}), "
              f"loudness {loud[0]:.2f} and {loud[1]:.2f} of the original's")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
