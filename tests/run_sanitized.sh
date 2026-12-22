#!/bin/sh
# Runs the Python tests with address and undefined-behaviour checks on the C.
set -eu
cd "$(dirname "$0")/.."
checks="-fsanitize=address,undefined -fno-sanitize-recover=all"
rm -rf build/sanitized
CC=gcc CFLAGS="$checks -g" LDFLAGS="$checks" uv build --out-dir build/sanitized
# Python itself leaks a little when it exits. Without -s, pytest hides what went wrong.
uv run --no-project --python 3.15 --with pytest --with build/sanitized/*.whl \
    env LD_PRELOAD="$(gcc -print-file-name=libasan.so)" ASAN_OPTIONS=detect_leaks=0 \
    PYTHONMALLOC=malloc python -m pytest -s "$@"
