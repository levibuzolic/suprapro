#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/preview
src=native/supralink
payload=installer/payload/SupraLink
python="$out/venv/bin/python"
if [[ ! -x "$python" ]]; then python3 -m venv "$out/venv"; fi
if ! "$python" -c 'import PIL' 2>/dev/null; then "$python" -m pip install Pillow; fi
"$python" -B "$src/fullscreen_art.py" "$payload" "$out/fullscreen_atlas.inc"
app="$out/SupraLink Preview.app"
mkdir -p "$app/Contents/MacOS"
cp desktop/Info.plist "$app/Contents/"
binary="$app/Contents/MacOS/SupraLink"
c++ -std=c++17 -O2 -Wall -fobjc-arc -Inative/sport -I"$src" -Iassets/generated -I"$out" \
    desktop/render.cpp desktop/main.mm desktop/sport.mm -framework AppKit -framework CoreText -lz -o "$binary"
if [[ ${1:-} == --capture ]]; then
    (cd "$out" && "./SupraLink Preview.app/Contents/MacOS/SupraLink" --capture)
    "$python" desktop/check.py "$out"
else
    open -n "$app"
fi
