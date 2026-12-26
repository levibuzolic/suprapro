#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/preview
flags=(-std=gnu++98 -Inative/supralink -Iassets/generated -Wall -Wextra -Werror)
c++ "${flags[@]}" native/sport/test_frame.cpp -o build/preview/test-sport
build/preview/test-sport
clang++ "${flags[@]}" --target=armv7-none-eabi -mfloat-abi=softfp -mfpu=vfpv3-d16 \
    -ffreestanding -nostdinc++ -fno-exceptions -fno-rtti -O2 -c native/sport/test_frame.cpp \
    -o build/preview/sport-arm.o
file build/preview/sport-arm.o
