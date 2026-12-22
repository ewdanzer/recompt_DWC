#!/usr/bin/env bash
# Makes the vertical slice's save (docs/plano-remake-hd2d.md, section 15): a new game played to its first save by
# tests/scenarios/new_game_and_save.txt in the recompiled game, with the fixed test clock. Written under build/ (saves
# are game data: never committed).
#   bash remake/tools/make_slice_save.sh [dwc-native] [rom] [output]
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
dwc_native=${1:-$root/build/dev/dwc-native}
rom=${2:-$root/rom/YDIE.nds}
out=${3:-$root/build/dev/remake/slice.sav}
mkdir -p "$(dirname "$out")"
tmp="$out.new"
rm -f "$tmp"  # an existing save would make the script continue it instead of starting a new game
"$dwc_native" "$rom" --headless --input "$root/tests/scenarios/new_game_and_save.txt" --exit-after-frames 9400 \
    --save "$tmp" > "$out.log" 2>&1
[ -s "$tmp" ] || { echo "no save was written (see $out.log)" >&2; exit 1; }
mv "$tmp" "$out"
echo "slice save: $out"
