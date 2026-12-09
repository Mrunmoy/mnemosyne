#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
output=${RECOVERY_BUILD_DIR:-/tmp/mnemosyne-recovery-validation}
compiler=${CXX:-g++}
mkdir -p "$output"
flags=(-std=c++20 -O2 -g -UNDEBUG -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-rtti -pthread -I"$root/include")
if [[ ${RECOVERY_SANITIZE:-0} == 1 ]]; then flags+=("-fsanitize=address,undefined" -fno-omit-frame-pointer); fi
runner=()
if [[ -n ${RECOVERY_RUNNER:-} ]]; then runner+=("$RECOVERY_RUNNER"); fi
"$compiler" --version | head -1
for test in recovery recovery_limits recovery_constraints recovery_scatter recovery_model recovery_concurrency ownership_failure; do
 "$compiler" "${flags[@]}" "$root/tests/test_$test.cpp" -o "$output/test_$test"
 ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} "${runner[@]}" "$output/test_$test"
 printf 'PASS ownership %s\n' "$test"
done
if [[ -f "$root/tests/test_recovery_review.cpp" ]]; then
 "$compiler" "${flags[@]}" "$root/tests/test_recovery_review.cpp" -o "$output/test_recovery_review"
 ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} "${runner[@]}" "$output/test_recovery_review"
 printf 'PASS ownership recovery_review\n'
fi
