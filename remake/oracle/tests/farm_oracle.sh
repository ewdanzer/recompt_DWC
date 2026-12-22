#!/usr/bin/env bash
# The farm reader against the recompiled game: continue the slice save to the base, dump the RAM after frame 1951 and
# check what read_farm finds there. Exits 77 (skipped) without the slice save.
#   farm_oracle.sh <dwc-native> <rom> <slice.sav> <test_farm_snapshot> <work folder>
set -euo pipefail
dwc_native=$1 rom=$2 save=$3 test=$4 work=$5
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[ -f "$save" ] || { echo "skipped: no slice save at $save (remake/tools/make_slice_save.sh)"; exit 77; }
mkdir -p "$work"
cp "$save" "$work/slice-copy.sav"  # the game writes to its save: never the original
"$dwc_native" "$rom" --headless --save "$work/slice-copy.sav" --input "$root/tests/scenarios/continue_to_base.txt" \
    --ram-dump 1951 "$work/ram-1951.bin" --exit-after-frames 1952 > "$work/dwc-native.log" 2>&1
"$test" --dump "$work/ram-1951.bin"
