#!/usr/bin/env bash
# Build SupraPro or SupraPro Live for NBT Manager. No signing, deployment or vehicle I/O.
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/manager
sdk=$out/sdk
sdk_ref=1f5d80e9dbb338fc4f04b935178fa97714adef05 # Manager v0.43.0 sdk.ref
make_cmd=make
if command -v gmake >/dev/null; then make_cmd=gmake; fi
live=false
if [[ ${1:-} == --live ]]; then live=true; shift; fi
case ${1:-} in
    ""|--gallery|--check-gallery) ;;
    *) echo "Usage: $0 [--live] [--gallery|--check-gallery]" >&2; exit 2 ;;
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
# Match the x86 Linux host and Apple Silicon at half-pixel coverage boundaries.
if $live; then
    c++ -ffp-contract=off -Wall -Wextra -Werror -std=c++11 -O2 -pthread -Inative/sport -Inative/telemetry -Iassets/generated -I"$out" \
        -I"$sdk/include" native/manager/test_live.cpp "$sdk/src/"{clock,diag_channel,readers/diag_wire}.cpp -o "$out/test-live"
    (cd "$out" && ./test-live)
    c++ -ffp-contract=off -Wall -Wextra -Werror -std=c++11 -O2 -pthread -Inative/sport -Inative/telemetry -Iassets/generated -I"$out" \
        -I"$sdk/include" native/manager/test_recording_live.cpp "$sdk/src/"{clock,diag_channel,readers/diag_wire}.cpp -o "$out/test-recording-live"
    (cd "$out" && ./test-recording-live)
    c++ -ffp-contract=off -Wall -Wextra -Werror -std=c++11 -O2 -Inative/sport -Inative/telemetry -Iassets/generated -I"$out" \
        -I"$sdk/include" native/manager/test_session.cpp -o "$out/test-session"
    "$out/test-session"
    for suite in drive driving auxiliary recovery check check_overlay; do
        c++ -ffp-contract=off -Wall -Wextra -Werror -std=c++11 -O2 -Inative/sport -Inative/telemetry -Iassets/generated -I"$out" \
            -I"$sdk/include" "native/manager/test_$suite.cpp" -o "$out/test-$suite"
        (cd "$out" && "./test-$suite")
    done
    c++ -Wall -Wextra -Werror -std=c++11 -O2 -fno-exceptions -Inative/sport -Inative/telemetry native/manager/test_pedal.cpp -o "$out/test-pedal"
    "$out/test-pedal"
    c++ -Wall -Wextra -Werror -std=c++11 -O2 -fno-exceptions -Inative/sport -Inative/telemetry native/manager/test_feeds.cpp -o "$out/test-feeds"
    "$out/test-feeds"
    c++ -Wall -Wextra -Werror -std=c++11 -O2 -fno-exceptions -Inative/telemetry native/manager/test_tyres.cpp -o "$out/test-tyres"
    "$out/test-tyres"
    c++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread -I"$sdk/include" -I"$out" -Inative/telemetry -Inative/sport -Iassets/generated native/manager/test_recording.cpp -o "$out/test-recording"
    "$out/test-recording"
    "$python" -B native/manager/test_recording.py
    c++ -Wall -Wextra -Werror -std=c++11 -O2 -Inative/telemetry -I"$sdk/include" \
        native/manager/test_vehicle_units.cpp "$sdk/src/"{car_data,readers/bridge_hold}.cpp -o "$out/test-vehicle-units"
    "$out/test-vehicle-units"
    cc -std=c11 -Wall -Wextra -Werror -O2 -c native/telemetry/most_proto.c -o "$out/most-host.o"
    c++ -ffp-contract=off -Wall -Wextra -Werror -std=c++11 -O2 -pthread -Inative/sport -Inative/telemetry -Iassets/generated -I"$out" \
        -I"$sdk/include" native/manager/test_most.cpp "$out/most-host.o" "$sdk/src/"{clock,readers/most_wire}.cpp -o "$out/test-most"
    "$out/test-most"
    c++ -DSUPRAPRO_MOST -ffp-contract=off -Wall -Wextra -Werror -std=c++11 -O2 -pthread -Inative/sport -Inative/telemetry -Iassets/generated -I"$out" \
        -I"$sdk/include" native/manager/test_worker.cpp "$out/most-host.o" "$sdk/src/"{clock,car_data,diag_channel,readers/diag_wire,readers/bridge_hold,readers/most_wire}.cpp -o "$out/test-worker"
    c++ -DSUPRAPRO_MOST -ffp-contract=off -Wall -Wextra -Werror -std=c++11 -O2 -pthread -Inative/sport -Inative/telemetry -Iassets/generated -I"$out" \
        -I"$sdk/include" native/manager/test_check_live.cpp "$out/most-host.o" "$sdk/src/"{clock,car_data,diag_channel,readers/diag_wire,readers/bridge_hold,readers/most_wire}.cpp -o "$out/test-check-live"
    "$out/test-check-live"
    reports=$(mktemp -d "$PWD/$out/health.XXXXXX")
    "$out/test-worker" "$reports"
    "$python" -B native/manager/test_reports.py "$reports"
    unlink "$reports/suprapro-health.tsv"
    unlink "$reports/suprapro-previous.tsv"
    rmdir "$reports"
    "$python" native/manager/gallery.py "$out" "${1:-}" --live
    "$make_cmd" -s -j4 -f native/manager/Makefile live
    file "$out/suprapro-live"
    exit 0
fi
c++ -ffp-contract=off -Wall -Wextra -Werror -std=c++11 -O2 -Inative/sport -Inative/telemetry -Iassets/generated -I"$out" \
    native/manager/test.cpp -o "$out/test"
(cd "$out" && ./test)
"$python" native/manager/gallery.py "$out" "${1:-}"
"$make_cmd" -s -j4 -f native/manager/Makefile
file "$out/suprapro.so"
