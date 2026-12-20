#!/usr/bin/env bash
# Decompile functions from the project's Ghidra database, read-only.
#   tools/ghidra/decomp.sh arm9:0x0200775c ov009:0x02113a40 ...
#   tools/ghidra/decomp.sh --blocks
# The database (ghidra/DWC, git-ignored) is created once with dsd-ghidra and kept
# in sync with config/ydie/dsd by tools/ghidra/sync.sh.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GHIDRA_INSTALL_DIR="${GHIDRA_INSTALL_DIR:-$HOME/.local/opt/ghidra_11.2.1_PUBLIC}"

if [ $# -eq 0 ]; then
    echo "usage: $0 <module:addr>... | --blocks" >&2
    exit 2
fi

"$GHIDRA_INSTALL_DIR/support/analyzeHeadless" "$ROOT/ghidra" DWC \
    -process YDIE.nds -readOnly -noanalysis \
    -scriptPath "$ROOT/tools/ghidra" \
    -postScript DecompileAt.java "$@" 2>&1 \
  | sed -n -e 's/ *(GhidraScript) *$//' -e 's/^.*DecompileAt\.java> @@ //p'
