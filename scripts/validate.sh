#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
cmake -S "$root" -B "$root/build" -DBUILD_TESTING=ON
cmake --build "$root/build" -j4
# All automated tests use an offscreen display and temporary preferences.
ctest --test-dir "$root/build" --output-on-failure
