#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
output=${MNEMOSYNE_TSAN_DIR:-/tmp/mnemosyne-tsan}
mkdir -p "$output"
for test in concurrency runtime_concurrency runtime_reentrancy recovery_concurrency; do
 sources=("$root/tests/test_$test.cpp")
 if [[ "$test" == runtime_* ]]; then sources+=("$root/src/runtime.cpp"); fi
 "${CXX:-g++}" -std=c++20 -O1 -g -UNDEBUG -fsanitize=thread -fno-pie -no-pie -pthread -I"$root/include" "${sources[@]}" -o "$output/test_$test"
 setarch x86_64 -R "$output/test_$test"
 printf 'PASS TSan %s (non-PIE executable, process ASLR disabled)\n' "$test"
done
