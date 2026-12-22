#!/usr/bin/env bash
# M0 environment check: prints the version of every tool the project needs
# and the SHA-1 of rom/YDIE.nds. Exits non-zero if anything is missing.
#
# Overrides:
#   DSD=/path/to/dsd                      (default: dsd on PATH)
#   GHIDRA_INSTALL_DIR=/path/to/ghidra    (default: ~/.local/opt/ghidra_11.2.1_PUBLIC)
#   DSD_GHIDRA_ZIP=/path/to/zip           (default: ~/.local/opt/dsd-ghidra/*.zip)
#   ROM=/path/to/rom.nds                  (default: rom/YDIE.nds)

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DSD="${DSD:-dsd}"
GHIDRA_INSTALL_DIR="${GHIDRA_INSTALL_DIR:-$HOME/.local/opt/ghidra_11.2.1_PUBLIC}"
DSD_GHIDRA_ZIP="${DSD_GHIDRA_ZIP:-$(ls "$HOME"/.local/opt/dsd-ghidra/*.zip 2>/dev/null | head -1)}"
ROM="${ROM:-$ROOT/rom/YDIE.nds}"
EXPECTED_SHA1="6fe9ab535b0b4fdf1ed93998f808b0a04c6c0931"
JDK21_HOME="${JDK21_HOME:-/usr/lib/jvm/java-21-openjdk-amd64}"

missing=0

ok()   { printf '  OK   %-16s %s\n' "$1" "$2"; }
fail() { printf '  FAIL %-16s %s\n' "$1" "$2"; missing=$((missing + 1)); }

# check <label> <command...>: runs the command, prints its first output line.
check() {
    local label="$1"; shift
    local out
    if out="$("$@" 2>&1 | head -1)" && [ -n "$out" ] && command -v "$1" >/dev/null 2>&1; then
        ok "$label" "$out"
    else
        fail "$label" "not found ($*)"
    fi
}

# at_least <label> <version> <minimum major>
at_least() {
    local major="${2%%.*}"
    if [ -n "$major" ] && [ "$major" -ge "$3" ] 2>/dev/null; then
        return 0
    fi
    fail "$1" "version $2 is below the required $3"
    return 1
}

echo "Toolchain"
check clang        clang --version
check clang++      clang++ --version
check lld          ld.lld --version
check cmake        cmake --version
check ninja        ninja --version
check git          git --version
check python3.12   python3.12 --version
check gdb-multiarch gdb-multiarch --version

if command -v clang >/dev/null 2>&1; then
    at_least clang "$(clang -dumpversion)" 17 || true
fi
if command -v cmake >/dev/null 2>&1; then
    v="$(cmake --version | head -1 | awk '{print $3}')"
    if [ "$(printf '%s\n3.24\n' "$v" | sort -V | head -1)" != "3.24" ]; then
        fail cmake "version $v is below the required 3.24"
    fi
fi

echo "melonDS reference build (Qt6, SDL2, libarchive, libenet, libzstd)"
for pc in Qt6Core sdl2 libarchive libenet libzstd; do
    if v="$(pkg-config --modversion "$pc" 2>/dev/null)"; then
        ok "$pc" "$v"
    else
        fail "$pc" "pkg-config cannot find it"
    fi
done

echo "Reverse engineering"
if command -v "$DSD" >/dev/null 2>&1; then
    ok dsd "$("$DSD" --version 2>&1 | head -1)"
else
    fail dsd "not found ($DSD); expected v0.12.1 in ~/.local/bin"
fi

if [ -x "$JDK21_HOME/bin/javac" ]; then
    ok "JDK 21" "$("$JDK21_HOME/bin/javac" -version 2>&1 | head -1)"
else
    fail "JDK 21" "no javac in $JDK21_HOME (install openjdk-21-jdk)"
fi

ghidra_props="$GHIDRA_INSTALL_DIR/Ghidra/application.properties"
if [ -f "$ghidra_props" ]; then
    ok Ghidra "$(grep '^application.version=' "$ghidra_props" | cut -d= -f2) at $GHIDRA_INSTALL_DIR"
else
    fail Ghidra "not found at $GHIDRA_INSTALL_DIR (expected 11.2.1)"
fi

if [ -n "$DSD_GHIDRA_ZIP" ] && [ -f "$DSD_GHIDRA_ZIP" ]; then
    ok dsd-ghidra "$(basename "$DSD_GHIDRA_ZIP")"
else
    fail dsd-ghidra "zip not found in ~/.local/opt/dsd-ghidra"
fi

echo "Remake (remake/, docs/plano-remake-hd2d.md)"
# Optional: only the remake needs it, so a missing editor is not a failure. GODOT=/path/to/godot overrides.
GODOT="${GODOT:-$ROOT/build/godot/godot}"
if [ -x "$GODOT" ] && godot_version="$("$GODOT" --headless --version 2>/dev/null | tail -1)" && [ -n "$godot_version" ]; then
    ok godot "$godot_version"
else
    printf '  --   %-16s %s\n' godot "not installed (bash tools/setup_godot.sh)"
fi

echo "ROM"
if [ -f "$ROM" ]; then
    sha1="$(sha1sum "$ROM" | awk '{print $1}')"
    echo "  sha1=$sha1"
    if [ "$sha1" = "$EXPECTED_SHA1" ]; then
        ok ROM "YDIE rev 0, clean dump"
    else
        fail ROM "SHA-1 differs from $EXPECTED_SHA1 (trimmed or patched dumps are checked per module in M4)"
    fi
else
    fail ROM "not found at $ROM"
fi

echo
if [ "$missing" -eq 0 ]; then
    echo "M0 environment: all checks passed"
else
    echo "M0 environment: $missing check(s) failed"
fi
exit $(( missing > 0 ))
