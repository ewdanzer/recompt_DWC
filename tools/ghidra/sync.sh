#!/usr/bin/env bash
# Push the symbols in config/ydie/dsd into the Ghidra database (ghidra/DWC).
# Run after editing any config/ydie/dsd/**/symbols.txt.
#
# The database itself is created once, with a display (the dsd-ghidra loader asks
# ARM7 or ARM9 in a dialog; answer ARM9):
#   analyzeHeadless ghidra DWC -import rom/YDIE.nds -loader DsRomLoader -noanalysis
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GHIDRA_INSTALL_DIR="${GHIDRA_INSTALL_DIR:-$HOME/.local/opt/ghidra_11.2.1_PUBLIC}"
LOG="$ROOT/build/ghidra_sync.log"
mkdir -p "$ROOT/build"

"$GHIDRA_INSTALL_DIR/support/analyzeHeadless" "$ROOT/ghidra" DWC \
    -process YDIE.nds -noanalysis \
    -scriptPath "$ROOT/tools/ghidra" \
    -postScript SyncDsdHeadless.java "$ROOT/config/ydie/dsd/arm9/config.yaml" >"$LOG" 2>&1

if grep -q "ERROR" "$LOG"; then
    grep -A3 "ERROR\|could not be analyzed" "$LOG" >&2
    echo "sync failed; full log: $LOG" >&2
    exit 1
fi
echo "sync ok"
