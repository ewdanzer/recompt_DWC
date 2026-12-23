#!/usr/bin/env python3
"""The remake's core never reads the system's clock or randomness (docs/plano-remake-hd2d.md, section 2): it gets
time and a seed. Lists every forbidden call under remake/core/ (tests excluded) and exits 1 if there is one.

    python3 -I remake/core/tests/no_system_clock.py [remake/core]
"""
import os
import re
import sys

FORBIDDEN = re.compile(
    r"(?<![\w:.])(?:std::)?(?:time|clock|rand|srand|gettimeofday|clock_gettime)\s*\("
    r"|\b(?:system_clock|steady_clock|high_resolution_clock|random_device)\b")


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.dirname(__file__)))
    found = []
    for folder, dirs, files in os.walk(root):
        dirs[:] = [d for d in dirs if d != "tests"]
        for name in sorted(files):
            if not name.endswith((".cpp", ".hpp", ".h", ".cc")):
                continue
            path = os.path.join(folder, name)
            with open(path, encoding="utf-8") as f:
                for number, line in enumerate(f, 1):
                    code = line.split("//", 1)[0]
                    if FORBIDDEN.search(code):
                        found.append(f"{path}:{number}: {line.strip()}")
    for line in found:
        print(line)
    if found:
        print(f"core determinism: {len(found)} forbidden call(s)")
        return 1
    print("core determinism: no system clock or randomness")
    return 0


if __name__ == "__main__":
    sys.exit(main())
