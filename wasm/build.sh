#!/bin/sh
# Builds dist/trendline_core.wasm. WASI_SDK_PATH is where wasi-sdk 35 is unpacked:
# https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-35
set -eu
cd "$(dirname "$0")/.."
mkdir -p dist
"$WASI_SDK_PATH/bin/clang" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
    -ffp-contract=off -nostartfiles -Wl,--no-entry -Wl,--strip-all \
    -Wl,--export=__heap_base -Wl,--export=tl_formula_tdee \
    c/*.c -o dist/trendline_core.wasm
