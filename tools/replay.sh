#!/usr/bin/env bash
# Use an existing Manager host build. No setup, networking or signing.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
deps="${MANAGER_BUILD:-$root/build/manager}"
out="$root/build/replay"
if [[ ! -f "$deps/glyphs.inc" || ! -x "$deps/venv/bin/python" || ! -d "$deps/sdk/include" ]]; then
    echo "Prepare Manager dependencies with ./tools/build-manager.sh --live first." >&2
    exit 1
fi
umask 077
mkdir -p "$out"
c++ -ffp-contract=off -std=c++11 -O2 -Wall -Wextra -Werror -I"$deps" -I"$deps/sdk/include" \
    -I"$root/native/manager" -I"$root/native/sport" -I"$root/native/telemetry" \
    -I"$root/assets/generated" "$root/native/manager/replay/render.cpp" -o "$out/render"
exec "$deps/venv/bin/python" -B "$root/native/manager/replay/replay.py" "$@"
