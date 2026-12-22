#!/bin/sh
# Builds dist/trendline_core.wasm. WASI_SDK_PATH is where wasi-sdk 35 is unpacked:
# https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-35
set -eu
cd "$(dirname "$0")/.."
mkdir -p dist
"$WASI_SDK_PATH/bin/clang" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
    -ffp-contract=off -nostartfiles -Wl,--no-entry -Wl,--strip-all \
    -Wl,--export=__heap_base -Wl,--export=tl_usual_settings \
    -Wl,--export=tl_formula_tdee -Wl,--export=tl_follow \
    -Wl,--export=tl_split -Wl,--export=tl_week_due -Wl,--export=tl_plan_week \
    -Wl,--export=tl_weeks_cutting -Wl,--export=tl_eats_more_unlogged \
    -Wl,--export=tl_lean_mass -Wl,--export=tl_goals -Wl,--export=tl_macros \
    c/*.c -o dist/trendline_core.wasm
