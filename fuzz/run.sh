#!/bin/sh
# Fuzzes each function for a while, 30 seconds unless you say: fuzz/run.sh 300
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/fuzz
for harness in fuzz/*.c; do
    name=$(basename "$harness" .c)
    clang -std=c11 -g -O1 -Wall -Wextra -Wpedantic -Werror \
        -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all \
        -Ic c/*.c "$harness" -o "build/fuzz/$name"
    "build/fuzz/$name" -max_total_time="${1:-30}" -print_final_stats=1 \
        -artifact_prefix="build/fuzz/$name-"
done
