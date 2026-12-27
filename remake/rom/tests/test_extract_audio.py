#!/usr/bin/env python3
"""remake-extract --audio: every song, effect and stream of the player's ROM, with loops inside their files, the tables
that say what plays where, and the same bytes on every run.
    test_extract_audio.py <remake-extract> <rom> <work folder>
"""
import filecmp
import json
import pathlib
import resource
import shutil
import struct
import subprocess
import sys

failures = 0


def check(ok, what):
    global failures
    print(("PASS " if ok else "FAIL ") + what)
    failures += not ok


def main():
    extract, rom, work = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
    shutil.rmtree(work, ignore_errors=True)
    runs = [subprocess.Popen([extract, rom, str(work / name), "--audio"], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                             text=True) for name in ("a", "b")]
    for r in runs:
        _, err = r.communicate()
        check(r.returncode == 0, f"exits 0 ({err.strip()[:200]})")
    a, b = work / "a" / "audio", work / "b" / "audio"
    if failures:
        return 1
    index = json.loads((a / "index.json").read_text())
    check((index["schema"], index["extractor"]) == ("audio", 1), "the index says its format")
    tracks = index["tracks"]
    kinds = {k: [t for t in tracks if t.startswith(k)] for k in ("SEQ_", "STRM_")}
    check(len(kinds["SEQ_"]) == 27 and len(kinds["STRM_"]) == 37 and len(tracks) == 27 + 37 + 91,
          f"27 songs, 37 streams and 91 effects ({len(tracks)})")
    names = sorted(p.name for p in a.iterdir())
    check(names == sorted([t["file"] for t in tracks.values()] + ["index.json"]), "a file for each and nothing else")
    bad = []
    for name, t in tracks.items():
        head = (a / t["file"]).read_bytes()[:14]
        frames, frame = struct.unpack(">II", head[4:12])
        fine = head[:4] == b"qoaf" and frames == t["frames"] and frame == t["channels"] << 24 | t["rate"]
        if "loop" in t:
            fine = fine and 0 <= t["loop"][0] < t["loop"][1] <= t["frames"]
        if not fine:
            bad.append(name)
    check(not bad, f"every file is QOA and agrees with the index ({bad[:5]})")
    songs = {n: tracks[n] for n in kinds["SEQ_"]}
    print("     " + ", ".join(f"{n[4:]} {t['frames'] / t['rate']:.0f}s" for n, t in songs.items()))
    check([n for n, t in songs.items() if "loop" not in t] == ["SEQ_N_00"], "every song repeats but the intro's")
    check(all(t["rate"] == 32768 and t["channels"] == 2 for t in songs.values()), "the songs are stereo at 32768 Hz")
    used = set(index["arenas"]) | set(index["gates"].values())
    for m in index["moves"].values():
        used |= set(m.values())
    check(len(index["arenas"]) == 11 and len(index["gates"]) == 16 and used <= set(tracks), "every sound named exists")
    check(not [u for u in used if "DUMMY" in u], "the original's silent sound is no sound")
    check(len(index["moves"]) > 400, f"the moves have sounds ({len(index['moves'])})")
    small = work / "small"  # a disk that fills up: no file may pass 1 MB, and the songs do
    r = subprocess.run([extract, rom, str(small), "--audio"], capture_output=True, text=True, restore_signals=False,
                       preexec_fn=lambda: resource.setrlimit(resource.RLIMIT_FSIZE, (1 << 20, 1 << 20)))
    left = [p.name for p in (small / "audio").iterdir()]
    check(r.returncode == 1 and "cannot write" in r.stderr and not left,
          f"a disk with no space is an error and gets its space back ({r.returncode}, {len(left)} files left)")
    size = sum(p.stat().st_size for p in a.iterdir())
    check(size < 120 << 20, f"{size >> 20} MB")
    same = filecmp.cmpfiles(a, b, names, shallow=False)
    check(len(same[0]) == len(names), "two runs write the same bytes")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
