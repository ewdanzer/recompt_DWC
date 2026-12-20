#!/usr/bin/env python3
"""Guard: fail if game-derived data is about to be committed (CLAUDE.md, "Regras inegociáveis").

Adapted from FFCCEOT-Recomp's tools/check_no_game_data.py (GPL-3.0): the hashes it blocks are read from
config/ydie/rom.toml (ROM, ARM9, ARM7 and every overlay), and it also blocks the git-ignored data folders,
overlay-slot dumps and DS-sized screenshots.

  python3 -I tools/check_no_game_data.py              # every tracked file
  python3 -I tools/check_no_game_data.py --staged     # the staged versions of staged files (pre-commit)
  python3 -I tools/check_no_game_data.py PATH...      # explicit files
  python3 -I tools/check_no_game_data.py --install-hook
"""
from __future__ import annotations

import argparse
import hashlib
import re
import struct
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent

# Folders that hold the ROM, what is extracted or generated from it, references and analysis databases.
FORBIDDEN_DIRS = ("rom/", "extract/", "build/", "golden/", "ghidra/", "bios/")

FORBIDDEN_EXTS = {
    ".nds", ".srl", ".dsi", ".ids", ".sav", ".dsv",
    ".sdat", ".sseq", ".sbnk", ".swar", ".strm",
    ".nsbmd", ".nsbtx", ".nsbca", ".nsbta", ".nsbtp", ".nsbma", ".nsbva", ".narc",
    ".vx",   # Actimagine videos
    ".gpr",  # Ghidra project
}

# Magic numbers at offset 0 of DS game file formats.
FORBIDDEN_MAGICS = [
    b"SDAT", b"SSEQ", b"SBNK", b"SWAR", b"STRM", b"NARC",
    b"BMD0", b"BTX0", b"BCA0", b"BTA0", b"BTP0", b"BMA0", b"BVA0",
    b"RGCN", b"RLCN", b"RCSN", b"RECN", b"RNAN",
]

SLOT_DUMP_RE = re.compile(r"(^|/)slot_f\d+\.bin$")
GENERATED_MARKER = b"@ntr-recomp-generated"
MAX_BINARY_SIZE = 256 * 1024  # larger binaries need an allowlist entry (our own assets only)
ALLOWLIST_FILE = REPO / "tools" / "game_data_allowlist.txt"
ROM_TOML = REPO / "config" / "ydie" / "rom.toml"


def git(*args: str) -> list[str]:
    out = subprocess.run(["git", *args], cwd=REPO, check=True, capture_output=True, text=True).stdout
    return [line for line in out.splitlines() if line]


def known_sha1s() -> set[str]:
    """Every sha1 in rom.toml: the whole ROM, ARM9, ARM7 and the 22 overlays."""
    if not ROM_TOML.is_file():
        sys.exit(f"missing {ROM_TOML}")
    return set(re.findall(r'sha1\s*=\s*"([0-9a-f]{40})"', ROM_TOML.read_text()))


def is_binary(data: bytes) -> bool:
    if b"\0" in data[:8192]:
        return True
    try:
        data[:8192].decode("utf-8")
        return False
    except UnicodeDecodeError:
        return True


def looks_like_nds_header(data: bytes) -> bool:
    # The Nintendo logo CRC at 0x15C is 0xCF56 in every retail cartridge header.
    return len(data) >= 0x200 and data[0x15C:0x15E] == b"\x56\xCF"


def ds_screenshot(data: bytes) -> bool:
    """A PNG with the size of one DS screen or both screens stacked (golden frames, captures)."""
    if not data.startswith(b"\x89PNG\r\n\x1a\n") or len(data) < 24:
        return False
    width, height = struct.unpack(">II", data[16:24])
    return (width, height) in {(256, 192), (256, 384), (512, 192)}


def load_allowlist() -> set[str]:
    if not ALLOWLIST_FILE.exists():
        return set()
    return {line.strip() for line in ALLOWLIST_FILE.read_text().splitlines()
            if line.strip() and not line.startswith("#")}


def check_file(rel: str, data: bytes, allow: set[str], hashes: set[str]) -> list[str]:
    problems = []
    p = Path(rel)
    if rel.startswith(FORBIDDEN_DIRS):
        problems.append("inside a game-data folder")
    if p.suffix.lower() in FORBIDDEN_EXTS:
        problems.append(f"forbidden file type '{p.suffix}'")
    if SLOT_DUMP_RE.search(rel):
        problems.append("overlay-slot RAM dump")
    if hashlib.sha1(data).hexdigest() in hashes:
        problems.append("identical to the ROM or one of its modules (config/ydie/rom.toml)")
    if is_binary(data):
        if data[:4] in FORBIDDEN_MAGICS:
            problems.append(f"DS game data signature {data[:4]!r}")
        if looks_like_nds_header(data):
            problems.append("contains an NDS cartridge header")
        if b"[SDK+NINTENDO" in data:
            problems.append("contains NitroSDK build tags (dumped game code?)")
        if ds_screenshot(data):
            problems.append("DS-sized screenshot (game imagery)")
        if len(data) > MAX_BINARY_SIZE and rel not in allow:
            problems.append(f"binary larger than {MAX_BINARY_SIZE // 1024} KiB (allowlist only our own assets)")
    if GENERATED_MARKER in data[:4096] and rel != "tools/check_no_game_data.py":
        problems.append("recompiler-generated code (must stay under build/)")
    return problems


def staged_blob(rel: str) -> bytes:
    return subprocess.run(["git", "show", f":{rel}"], cwd=REPO, check=True, capture_output=True).stdout


def install_hook() -> None:
    hook = REPO / ".git" / "hooks" / "pre-commit"
    hook.write_text("#!/bin/sh\nexec python3 -I tools/check_no_game_data.py --staged\n")
    hook.chmod(0o755)
    print(f"installed {hook}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--staged", action="store_true", help="scan the staged versions of staged files")
    ap.add_argument("--install-hook", action="store_true", help="install as a git pre-commit hook")
    ap.add_argument("paths", nargs="*", help="explicit files to scan")
    args = ap.parse_args()

    if args.install_hook:
        install_hook()
        return 0

    allow = load_allowlist()
    hashes = known_sha1s()
    # Submodules (gitlinks, mode 160000) are pinned upstream sources, not blobs; skip them.
    gitlinks = {line.split("\t", 1)[1] for line in git("ls-files", "--stage") if line.startswith("160000 ")}
    if args.paths:
        files = [(p, Path(p).read_bytes()) for p in args.paths]
    elif args.staged:
        files = [(p, staged_blob(p)) for p in git("diff", "--cached", "--name-only", "--diff-filter=ACMR")
                 if p not in gitlinks]
    else:
        files = [(p, (REPO / p).read_bytes()) for p in git("ls-files")
                 if p not in gitlinks and (REPO / p).is_file()]

    failed = False
    for rel, data in files:
        for problem in check_file(rel, data, allow, hashes):
            print(f"BLOCKED {rel}: {problem}", file=sys.stderr)
            failed = True

    if failed:
        print("\nGame-derived data must never be committed (CLAUDE.md).", file=sys.stderr)
        return 1
    print(f"game-data guard: {len(files)} file(s) clean ({len(hashes)} known hashes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
