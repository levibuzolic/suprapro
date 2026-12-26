#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/preview
src=desktop/stock
payload=$src/assets
python="$out/venv/bin/python"
if [[ ! -x "$python" ]]; then python3 -m venv "$out/venv"; fi
if ! "$python" -c 'import PIL' 2>/dev/null; then "$python" -m pip install Pillow; fi
"$python" -B "$src/fullscreen_art.py" "$payload" "$out/fullscreen_atlas.inc"
app="$out/SupraPro Preview.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
"$python" -B native/manager/badge.py "$app/Contents/Resources/SupraPro.icns"
cp desktop/Info.plist "$app/Contents/"
binary="$app/Contents/MacOS/SupraPro"
c++ -std=c++17 -O2 -Wall -fobjc-arc -Inative/sport -Inative/telemetry -I"$src" -I"$payload" -Iassets/generated -I"$out" \
    desktop/render.cpp desktop/main.mm desktop/sport.mm -framework AppKit -framework CoreText -lz -o "$binary"
case ${1:-} in
  --capture|--gallery|--check-gallery)
    # A removed or renamed page must never reuse a previous capture.
    frames=$(mktemp -d "$out/frames.XXXXXX")
    trap 'rm -rf "$frames"' EXIT
    executable="$PWD/$binary"
    (cd "$frames" && "$executable" --capture)
    "$python" desktop/check.py "$frames"
    cp "$frames"/*.png "$out/"
    if [[ $1 != --capture ]]; then "$python" desktop/gallery.py "$frames" "$1"; fi
    ;;
  --lab|--tour) open -n "$app" --args "$1" ;;
  "") open -n "$app" ;;
  *) echo "Usage: $0 [--lab|--tour|--capture|--gallery|--check-gallery]" >&2; exit 2 ;;
esac
