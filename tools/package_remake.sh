#!/usr/bin/env bash
# Makes the remake one can unpack and play on Linux (docs/desenho-remake-pacote-linux.md):
#   build/remake-release/DWC-Remake-linux-x86_64/ and its .tar.gz
# It publishes nothing. Needs the editor and the export templates (tools/setup_godot.sh templates). The project is
# exported from a copy in build/, so that the development tree and its extension stay as they are.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
GODOT="${GODOT:-$ROOT/build/godot/godot}"
TEMPLATE="${XDG_DATA_HOME:-$HOME/.local/share}/godot/export_templates/4.8.stable/linux_release.x86_64"
BUILD="$ROOT/build/remake-release"
PROJECT="$BUILD/project"
NAME=DWC-Remake-linux-x86_64
OUT="$BUILD/$NAME"

for needed in "$GODOT" "$TEMPLATE"; do
    [ -f "$needed" ] || { echo "missing $needed: bash tools/setup_godot.sh templates" >&2; exit 1; }
done

sources=()  # godot-cpp as the development build fetched it, when it did
[ -d "$ROOT/build/dev/_deps/godot-cpp-src" ] && sources+=("-DFETCHCONTENT_SOURCE_DIR_GODOT-CPP=$ROOT/build/dev/_deps/godot-cpp-src")
[ -d "$ROOT/build/dev/_deps/sdl3-src" ] && sources+=("-DFETCHCONTENT_SOURCE_DIR_SDL3=$ROOT/build/dev/_deps/sdl3-src")
# The paths of this computer stay out of the binaries.
flags="-ffile-prefix-map=$BUILD/cmake=build -ffile-prefix-map=$ROOT=."
cmake -S "$ROOT" -B "$BUILD/cmake" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang \
    -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld -DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=lld \
    "-DCMAKE_C_FLAGS=$flags" "-DCMAKE_CXX_FLAGS=$flags" -DYDIE_BUILD_REMAKE=ON -DYDIE_BUILD_TESTS=OFF ${sources[@]+"${sources[@]}"}
cmake --build "$BUILD/cmake" --target dwc_remake remake-extract

rm -rf "$PROJECT" "$OUT"
mkdir -p "$PROJECT" "$OUT"
# Only what is in the repository: a picture forgotten in the folder would be exported too.
git -C "$ROOT/remake/game" ls-files -z -- . ':!tests' | tar -C "$ROOT/remake/game" --null -T - -cf - | tar -C "$PROJECT" -xf -
mkdir -p "$PROJECT/bin"
strip -o "$PROJECT/bin/libdwc_remake.so" "$BUILD/cmake/remake/libdwc_remake.so"
cp "$ROOT/remake/package/export_presets.cfg" "$PROJECT/"
"$GODOT" --headless --path "$PROJECT" --import > "$BUILD/import.log" 2>&1
"$GODOT" --headless --path "$PROJECT" --export-release Linux "$OUT/dwc-remake.x86_64" > "$BUILD/export.log" 2>&1
if grep -E "SCRIPT ERROR|Parse Error|^ERROR" "$BUILD/export.log" >&2; then exit 1; fi

strip -o "$OUT/remake-extract" "$BUILD/cmake/remake/remake-extract"
commit="$(git -C "$ROOT" rev-parse HEAD)"
git -C "$ROOT" diff --quiet HEAD -- || { commit="$commit (+ local changes)"; echo "warning: uncommitted changes: do not hand this package out, its source is nowhere" >&2; }
cp "$ROOT/LICENSE" "$OUT/"
sed "s|@COMMIT@|$commit|" "$ROOT/remake/package/LEIA-ME.txt" > "$OUT/LEIA-ME.txt"
{
    "$GODOT" --headless --no-header --path "$PROJECT" -s "$ROOT/remake/package/licenses.gd" 2>/dev/null
    printf '\n==== godot-cpp ====\n\n'; cat "$BUILD"/cmake/_deps/godot-cpp-src/LICENSE.md 2>/dev/null || cat "$ROOT/build/dev/_deps/godot-cpp-src/LICENSE.md"
    printf '\n==== FFCCEOT-Recomp (ntr_common) ====\n\nhttps://github.com/JonathanDC64/FFCCEOT-Recomp, GPL-3.0-or-later: LICENSE\n'
    printf '\n==== xBRZ ====\n\n'; sed -n '1,/^$/p' "$ROOT/third_party/xbrz/xbrz.cpp"; cat "$ROOT/third_party/xbrz/License.txt"
} > "$OUT/THIRD-PARTY.txt"

[ -f "$ROOT/rom/YDIE.nds" ] || echo "warning: no rom/YDIE.nds: the package was NOT compared with the ROM" >&2
rom=(); [ -f "$ROOT/rom/YDIE.nds" ] && rom=(--rom "$ROOT/rom/YDIE.nds")
python3 -I "$ROOT/tools/check_no_game_data.py" --package "$OUT" --engine "$TEMPLATE" ${rom[@]+"${rom[@]}"}
tar -C "$BUILD" -czf "$OUT.tar.gz" "$NAME"
du -sh "$OUT" "$OUT.tar.gz"
