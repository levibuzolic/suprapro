#!/usr/bin/env bash
# Reuse only the existing glyph atlas and SDK headers. Never fetch or deploy.
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/manager
inputs=${MANAGER_INPUTS:-$out}
if [[ ! -f "$inputs/glyphs.inc" || ! -f "$inputs/sdk/include/nbt/app/diag.hpp" ]]; then
    echo "Missing Manager inputs. See docs/manager-benchmark.md for setup." >&2
    exit 1
fi
mkdir -p "$out"
c++ -ffp-contract=off -std=c++11 -O2 -Wall -Wextra -Werror -Inative/sport -Inative/telemetry \
    -Iassets/generated -I"$inputs" -I"$inputs/sdk/include" \
    native/manager/benchmark.cpp -o "$out/benchmark"
"$out/benchmark"
