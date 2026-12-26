#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../dwarf"
python3 -B ../tools/prepare.py
python3 -B ../web/pick.py
CORE=(../src/{double_tracker,stereo_field,output_stage}.cpp)
LV2_INCLUDE=include
W=${WASI_ROOT:-"$PWD/build/wasm-sdk/usr"}
bin="$W/lib/llvm-22/bin"
export LD_LIBRARY_PATH="$W/lib/llvm-22/lib:${LD_LIBRARY_PATH:-}"
export PATH="$W/bin:$bin:$PATH"
mkdir -p build/web
"$bin/clang++" --target=wasm32-wasip1 --sysroot="$W" \
    -isystem "$W/lib/llvm-22/include/wasm32-wasi/c++/v1" \
    -DTRACKER_DEMO=1 -std=c++17 -O3 -ffp-contract=off -fno-exceptions -fno-rtti \
    -I. -I../src -Ibuild "-I$LV2_INCLUDE" -mexec-model=reactor \
    -Wl,--export=input,--export=controls,--export=render,--strip-all \
    "${CORE[@]}" plugin.cpp ../web/render.cpp -nodefaultlibs -lc "$W/lib/llvm-22/lib/clang/22/lib/wasi/libclang_rt.builtins-wasm32.a" -o build/web/tracker.wasm
python3 -B ../web/build.py
