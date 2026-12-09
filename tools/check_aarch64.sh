#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
compiler=${AARCH64_CXX:-aarch64-linux-gnu-g++}
emulator=${QEMU_AARCH64:-qemu-aarch64}
output=${AARCH64_BUILD_DIR:-/tmp/mnemosyne-aarch64}
mkdir -p "$output"
flags=(-std=c++20 -O2 -g -Wall -Wextra -Wpedantic -Werror -UNDEBUG -I"$root/include")
"$compiler" --version | head -1
"$emulator" --version | head -1
"$compiler" "${flags[@]}" -fno-exceptions -fno-rtti -c "$root/src/runtime.cpp" -o "$output/runtime.o"
"$compiler" "${flags[@]}" -fno-rtti -c "$root/src/global_new.cpp" -o "$output/global_new.o"
"$compiler" "${flags[@]}" -fno-exceptions -fno-rtti -fno-builtin -c "$root/src/global_c.cpp" -o "$output/global_c.o"
native=(page_sharing page_zones page_models page_review recovery recovery_limits recovery_constraints recovery_scatter recovery_model recovery_concurrency recovery_review compact_heap compact_exhaustive tlsf_geometry allocator_configurations allocator_corruption heap heap_exhaustive static static_review physical buddy tlsf slab stack hardened concurrency)
if [[ -f "$root/include/mnemosyne/tlsf_bounded.hpp" ]]; then native+=(tlsf_bounded tlsf_review); fi
for test in "${native[@]}"; do
  "$compiler" "${flags[@]}" -fno-exceptions -fno-rtti -pthread "$root/tests/test_$test.cpp" -o "$output/test_$test"
  timeout 120 "$emulator" "$output/test_$test"
  printf 'PASS AArch64 %s\n' "$test"
done
for test in runtime_reentrancy adapters review hardened_review runtime_concurrency global_new global_c; do
  objects=("$output/runtime.o")
  extra=()
  if [[ $test == global_new ]]; then objects+=("$output/global_new.o"); fi
  if [[ $test == global_c ]]; then objects+=("$output/global_c.o"); extra+=(-fno-builtin); fi
  "$compiler" "${flags[@]}" -pthread "${extra[@]}" "$root/tests/test_$test.cpp" "${objects[@]}" -o "$output/test_$test"
  timeout 120 "$emulator" "$output/test_$test"
  printf 'PASS AArch64 %s\n' "$test"
done
printf 'AArch64 execution complete; binaries: %s\n' "$output"
