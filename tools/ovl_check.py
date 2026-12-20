#!/usr/bin/env python3
"""Compare overlay-slot RAM dumps with the overlay files extracted from the ROM.

Usage: python3 -I tools/ovl_check.py extract/ golden/dumps/ [--dsd config/ydie/dsd/arm9]

Each dump (slot_fNNNNNN.bin from tools/capture) starts at arm9:0x02112D80. It is matched
to the overlay whose .text is byte-identical; then each section from the dsd delinks is
compared. .text, .rodata, .init and .ctor must be identical: a difference means code or
constants were rewritten after loading, and the region needs `interpret` in regions.txt.
.data is writable, so changes there are only counted.

Exit status: 0 if every dump matches an overlay with identical code, 1 otherwise.
"""
import argparse
import pathlib
import re
import sys

SLOT_BASE = 0x02112D80
STRICT = (".text", ".rodata", ".init", ".ctor")
SECTION_RE = re.compile(r"^\s*(\.\w+)\s+start:0x([0-9a-f]+)\s+end:0x([0-9a-f]+)")


def load_sections(delinks: pathlib.Path) -> dict[str, tuple[int, int]]:
    sections = {}
    for line in delinks.read_text().splitlines():
        m = SECTION_RE.match(line)
        if m and m.group(1) != ".bss":
            sections[m.group(1)] = (int(m.group(2), 16) - SLOT_BASE, int(m.group(3), 16) - SLOT_BASE)
    return sections


def load_overlays(extract: pathlib.Path, dsd: pathlib.Path) -> dict[str, tuple[bytes, dict]]:
    overlays = {}
    for path in sorted((extract / "arm9_overlays").glob("ov*.bin")):
        name = path.stem  # ov000
        delinks = dsd / "overlays" / name / "delinks.txt"
        if not delinks.is_file():
            sys.exit(f"missing {delinks}")
        overlays[name] = (path.read_bytes(), load_sections(delinks))
    if not overlays:
        sys.exit(f"no overlays in {extract / 'arm9_overlays'}")
    return overlays


def diff_count(a: bytes, b: bytes) -> int:
    return sum(x != y for x, y in zip(a, b)) + abs(len(a) - len(b))


def check_dump(dump: bytes, overlays: dict) -> tuple[str | None, dict[str, int]]:
    """Returns (overlay name or None, {section: differing bytes})."""
    best = None
    for name, (image, sections) in overlays.items():
        start, end = sections.get(".text", (0, 0))
        if end > start and len(dump) >= end and dump[start:end] == image[start:end]:
            best = name
            break
    if best is None:
        # Nothing matches exactly: report against the overlay with the fewest .text differences.
        scored = []
        for name, (image, sections) in overlays.items():
            start, end = sections.get(".text", (0, 0))
            if end > start and len(dump) >= end:
                scored.append((diff_count(dump[start:end], image[start:end]) / (end - start), name))
        if not scored:
            return None, {}
        best = min(scored)[1]
    image, sections = overlays[best]
    diffs = {sec: diff_count(dump[s:e], image[s:e]) for sec, (s, e) in sections.items()}
    return best, diffs


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("extract", type=pathlib.Path)
    ap.add_argument("dumps", type=pathlib.Path)
    ap.add_argument("--dsd", type=pathlib.Path, default=pathlib.Path("config/ydie/dsd/arm9"))
    args = ap.parse_args()

    overlays = load_overlays(args.extract, args.dsd)
    dumps = sorted(args.dumps.glob("slot_f*.bin"))
    if not dumps:
        print(f"no slot dumps in {args.dumps}")
        return 1

    ok = True
    seen: dict[str, bool] = {}
    for path in dumps:
        name, diffs = check_dump(path.read_bytes(), overlays)
        strict_ok = name is not None and all(diffs.get(s, 0) == 0 for s in STRICT)
        detail = " ".join(f"{s[1:]}={'OK' if diffs[s] == 0 else str(diffs[s]) + 'B'}" for s in diffs)
        print(f"{path.name}: {name or '?'} {'OK' if strict_ok else 'MISMATCH'}  {detail}")
        if name:
            seen[name] = seen.get(name, True) and strict_ok
        ok &= strict_ok

    print()
    for name in sorted(seen):
        print(f"{name}: {'OK' if seen[name] else 'MISMATCH'}")
    print(f"{len(seen)} of {len(overlays)} overlays seen; "
          + ("code identical to the ROM" if ok else "CODE DIFFERS from the ROM (see MISMATCH lines)"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
