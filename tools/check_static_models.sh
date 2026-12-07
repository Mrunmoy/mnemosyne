#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
out=${MNEMOSYNE_STATIC_MODEL_DIR:-/tmp/mnemosyne-static-models}
mkdir -p "$out"
for name in static_allocators frames regions; do
 "${CXX:-g++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-rtti -I"$root/include" "$root/tests/fuzz_$name.cpp" "$root/tests/static_fuzz_replay.cpp" -o "$out/$name"
 "$out/$name"
 printf 'PASS %s: 4096 deterministic 1024-byte inputs\n' "$name"
done
