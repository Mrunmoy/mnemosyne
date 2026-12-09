#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
output=${MNEMOSYNE_CHECK_DIR:-$(mktemp -d /tmp/mnemosyne-core.XXXXXX)}
mkdir -p "$output"
compiler=${CXX:-c++}
nm_tool=${NM:-nm}
size_tool=${SIZE:-size}
"$compiler" -std=c++20 -Os -ffreestanding -fno-exceptions -fno-rtti \
  -fno-threadsafe-statics -fstack-usage -Wall -Wextra -Wpedantic -Werror \
  -I"$root/include" "$@" -c "$root/tests/core_probe.cpp" -o "$output/core_probe.o"
"$nm_tool" -u "$output/core_probe.o" | tee "$output/undefined.txt"
if grep -E '(^|[[:space:]])(malloc|calloc|realloc|free|aligned_alloc|posix_memalign|_Zn[aw][[:alnum:]_]*|_Zd[al][[:alnum:]_]*|__cxa_bad_cast|__cxa_bad_typeid|__cxa_rethrow|__cxa_begin_catch|__cxa_throw|__cxa_allocate_exception|__gxx_personality.*|_Unwind_.*|_ZTI.*|_ZTS.*)$' "$output/undefined.txt"; then
  printf '%s\n' 'FAIL: unexpected allocator, exception or RTTI dependency' >&2
  exit 1
fi
"$size_tool" "$output/core_probe.o" | tee "$output/size.txt"
printf 'PASS: instantiated core dependency audit; artifacts: %s\n' "$output"
printf '%s\n' 'Stack usage records are in core_probe.su; these are per-function static estimates, not call-chain maxima.'
