#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 -B tools/prepare.py
cd dwarf
mkdir -p build/arm ../dist
for src in ../src/*.cpp; do
    sed 's/std::clamp(/dtClamp(/g' "$src" > "build/arm/${src##*/}"
done
"${ARM:-aarch64-linux-g++}" -O3 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror \
    -ffp-contract=off -I. -I../src -Ibuild -Iinclude -std=c++14 -mcpu=cortex-a35 \
    -fno-exceptions -fno-rtti -fPIC -fvisibility=hidden -shared -Wl,--no-undefined -Wl,--as-needed \
    -include compat.hpp plugin.cpp build/arm/*.cpp -o build/stage/DoubleTracker.lv2/double-tracker.so
compiler=${ARM:-aarch64-linux-g++}
"${STRIP:-${compiler%g++}strip}" --strip-unneeded build/stage/DoubleTracker.lv2/double-tracker.so
tar --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner -C build/stage -czf ../dist/DoubleTracker-0.2.1-dwarf.tar.gz DoubleTracker.lv2
