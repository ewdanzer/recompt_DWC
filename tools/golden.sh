#!/usr/bin/env bash
# M2 baseline: runs the game in the melonDS core (tools/capture) along
# tests/scenarios/boot_to_hub.txt and writes the references to golden/ (git-ignored):
#   golden/frames/fNNNNN.png   screenshots at fixed frames (both screens, 256x384)
#   golden/hashes.txt          one "frame hash" line per frame
#   golden/audio.wav           the sound (48 kHz, 16-bit stereo), checked by tests/check_audio.py
#   golden/dumps/slot_f*.bin   overlay slot dumps, checked by tools/ovl_check.py
# Usage: tools/golden.sh [rom]   (default rom/YDIE.nds)
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROM="${1:-$ROOT/rom/YDIE.nds}"
CAPTURE="$ROOT/build/capture/ydie-capture"
OUT="$ROOT/golden"
FRAMES=12000

# 240/420: publisher and middleware logos; 900/1800: opening; 2900: title (LOGIN);
# 3120: New Game; 6830: name entry; 9800: farm + tutorial prompt; 12000: farm.
SHOTS=(240 420 900 1800 2900 3120 6830 9800 12000)

if [ ! -x "$CAPTURE" ]; then
    cmake -S "$ROOT/tools/capture" -B "$ROOT/build/capture" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ >/dev/null
    ninja -C "$ROOT/build/capture" ydie-capture >/dev/null
fi

rm -rf "$OUT/frames" "$OUT/dumps" "$OUT/hashes.txt" "$OUT/audio.wav"
args=()
for f in "${SHOTS[@]}"; do
    args+=(--shot "$f:$OUT/frames/f$(printf %05d "$f").png")
done

"$CAPTURE" --rom "$ROM" --frames "$FRAMES" --input "$ROOT/tests/scenarios/boot_to_hub.txt" \
    --hash-log "$OUT/hashes.txt" --audio-out "$OUT/audio.wav" --slot-dir "$OUT/dumps" "${args[@]}" | grep -v screenshot
