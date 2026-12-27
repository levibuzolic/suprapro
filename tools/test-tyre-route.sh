#!/usr/bin/env bash
# Host-only. Use MANAGER_SOURCE=build/manager/latest for Manager v0.57.1.
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/manager
manager=${MANAGER_SOURCE:-$out/manager}
sources=("$manager/src/"{most/most_session,most/codec,most/subscriptions,model/most_policy,sdk/most_wire,core/text,log/log}.cpp)
case "$(git -C "$manager" rev-parse HEAD 2>/dev/null || true)" in
    72193693a120409bcd68359314d6bdaf4d50f7f7) gateway=0 ;;
    835a285455a890ad0f624fab20fb57873070e533)
        gateway=1
        sources+=("$manager/src/most/gateway_get.cpp") ;;
    *)
        echo 'Requires a pinned Manager checkout at v0.43.0 or v0.57.1.' >&2
        exit 1 ;;
esac
if [[ ! -f "$out/sdk/include/nbt/app/clock.hpp" ]]; then
    echo 'Run ./tools/build-manager.sh --live to prepare the SDK.' >&2
    exit 1
fi
bin="$out/test-tyre-route-$gateway"
cc -std=c11 -Wall -Wextra -Werror -O2 -c native/telemetry/most_proto.c -o "$bin.o"
c++ -Wall -Wextra -Werror -std=c++11 -O2 -pthread -DTEST_GATEWAY_GET="$gateway" \
    -Inative/telemetry -Inative/sport -I"$manager/include" -I"$out/sdk/include" \
    native/manager/test_tyre_route.cpp "$bin.o" "${sources[@]}" -o "$bin"
"$bin" "$(awk '/^--bridge-most$/ {getline; print; exit}' native/manager/live.args)"
