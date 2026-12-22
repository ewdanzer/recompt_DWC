#!/usr/bin/env bash
# Downloads the Godot editor the remake uses (remake/, docs/plano-remake-hd2d.md) into build/godot/, checks it
# against the release's SHA-512 sums and links it as build/godot/godot. build/ is git-ignored.
#
#   bash tools/setup_godot.sh            # the editor (about 67 MB)
#   bash tools/setup_godot.sh templates  # also the export templates (about 1.35 GB; only the web proof needs them)
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION=4.8-stable
URL="https://github.com/godotengine/godot/releases/download/$VERSION"
EDITOR="Godot_v${VERSION}_linux.x86_64"
DEST="$ROOT/build/godot"

mkdir -p "$DEST"
cd "$DEST"

fetch() {  # fetch <file>: downloads it once, then checks its SHA-512
    if [ ! -f "$1" ]; then
        curl -fL --retry 3 -o "$1.part" "$URL/$1"
        mv "$1.part" "$1"
    fi
    grep "  $1\$" SHA512-SUMS.txt | sha512sum -c --quiet -
}

curl -fsSL --retry 3 -o SHA512-SUMS.txt "$URL/SHA512-SUMS.txt"
fetch "$EDITOR.zip"
unzip -o -q "$EDITOR.zip"
chmod +x "$EDITOR"
ln -sf "$EDITOR" godot

if [ "${1:-}" = "templates" ]; then
    fetch "Godot_v${VERSION}_export_templates.tpz"
    templates="$HOME/.local/share/godot/export_templates/${VERSION/-/.}"
    mkdir -p "$templates"
    unzip -o -q -j "Godot_v${VERSION}_export_templates.tpz" -d "$templates"
    echo "export templates in $templates"
fi

./godot --version
