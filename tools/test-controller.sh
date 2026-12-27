#!/usr/bin/env bash
# Offline host reproduction using the sources cached by package-manager.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/manager
manager=$out/manager
sdk=$out/sdk
ref=72193693a120409bcd68359314d6bdaf4d50f7f7 # NBT Manager v0.43.0
if [[ $(git -C "$manager" rev-parse HEAD 2>/dev/null) != "$ref" ||
      $(git -C "$sdk" rev-parse HEAD 2>/dev/null) != "$(git -C "$manager" show "$ref:sdk.ref")" ]]; then
    echo "Expected Manager 0.43.0 and its SDK in $out. Run ./tools/package-manager.sh --check --live 19 first." >&2
    exit 1
fi
c++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread -Inative/sport -I"$sdk/include" -I"$manager/include" \
    native/manager/test_controller.cpp "$manager/src/"{most/controller_feed,most/ccs,core/text,log/log}.cpp \
    "$sdk/src/readers/"{controller_input,controller_wire}.cpp -o "$out/test-controller"
"$out/test-controller"
