#!/usr/bin/env bash
# Offline display proof for NBT Manager. No signing, deployment or vehicle I/O.
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/manager
sdk=$out/sdk
sdk_ref=1f5d80e9dbb338fc4f04b935178fa97714adef05 # Manager v0.43.0 sdk.ref
make_cmd=make
if command -v gmake >/dev/null; then make_cmd=gmake; fi
case ${1:-} in
    ""|--gallery|--check-gallery) ;;
    *) echo "Usage: $0 [--gallery|--check-gallery]" >&2; exit 2 ;;
esac
mkdir -p "$out"
if [[ ! -d "$sdk/.git" ]]; then
    git init -q "$sdk"
fi
if ! git -C "$sdk" rev-parse --verify HEAD >/dev/null 2>&1; then
    git -C "$sdk" fetch --depth 1 https://github.com/NBTFoundry/sdk.git "$sdk_ref"
    git -C "$sdk" checkout -q --detach "$sdk_ref"
fi
if [[ $(git -C "$sdk" rev-parse HEAD) != "$sdk_ref" ]]; then
    echo "Expected SDK $sdk_ref in $sdk" >&2
    exit 1
fi
git -C "$sdk" -c 'url.https://github.com/.insteadOf=git@github.com:' submodule update --init --jobs 4 --depth 1
"$make_cmd" -s -C "$sdk" toolchain
python="$out/venv/bin/python"
if [[ ! -x "$python" ]]; then python3 -m venv "$out/venv"; fi
if ! "$python" -c 'from PIL import ImageFont' 2>/dev/null; then "$python" -m pip install Pillow; fi
"$python" native/manager/atlas.py "$out"
c++ -Wall -Wextra -Werror -std=c++11 -O2 -Inative/sport -Inative/supralink -Iassets/generated -I"$out" \
    native/manager/test.cpp -o "$out/test"
(cd "$out" && ./test)
"$python" native/manager/gallery.py "$out" "${1:-}"
"$make_cmd" -s -j4 -f native/manager/Makefile
file "$out/suprapro.so"
