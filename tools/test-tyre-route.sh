#!/usr/bin/env bash
# Exercise the stock Manager relay entirely in memory.
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/manager
manager=$out/manager
ref=72193693a120409bcd68359314d6bdaf4d50f7f7
if [[ $(git -C "$manager" rev-parse HEAD 2>/dev/null) != "$ref" ]]; then
    echo 'Requires Manager v0.43.0. Run ./tools/package-manager.sh --check --live 16 first.' >&2
    exit 1
fi
c++ -Wall -Wextra -Werror -std=c++11 -O2 -pthread -Inative/telemetry -I"$manager/include" \
    native/manager/test_tyre_route.cpp "$manager/src/"{most/most_session,most/codec,most/subscriptions,model/most_policy,sdk/most_wire,core/text,log/log}.cpp \
    -o "$out/test-tyre-route"
"$out/test-tyre-route" "$(awk '/^--bridge-most$/ {getline; print; exit}' native/manager/live.args)"
