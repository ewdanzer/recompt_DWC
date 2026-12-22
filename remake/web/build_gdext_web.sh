#!/usr/bin/env bash
# Builds the remake's extension for the browser and exports the web probe project (remake/web/probe/) to
# build/remake-web/. The web proof of milestone M0: docs/notes/remake-web.md.
#   bash remake/web/build_gdext_web.sh [emsdk folder]     (default: build/emsdk)
# The Emscripten version must match the one the Godot 4.8 web templates were built with (6.0.12).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
EMSDK_DIR="${1:-$ROOT/build/emsdk}"
GODOT="${GODOT:-$ROOT/build/godot/godot}"
BUILD="$ROOT/build/remake-web-gdext"
OUT="$ROOT/build/remake-web"
PROBE="$ROOT/remake/web/probe"

# shellcheck disable=SC1091
source "$EMSDK_DIR/emsdk_env.sh" >/dev/null 2>&1
echo "emscripten $(emcc -dumpversion)"
emcmake cmake -S "$ROOT/remake/web" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$BUILD" -j"$(nproc)"

mkdir -p "$PROBE/bin" "$OUT"
cp "$BUILD/libdwc_remake.web.wasm32.wasm" "$PROBE/bin/"
"$GODOT" --headless --path "$PROBE" --import >/dev/null 2>&1 || true
"$GODOT" --headless --path "$PROBE" --export-debug Web "$OUT/index.html"
ls -la "$OUT"
