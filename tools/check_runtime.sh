#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
output=${MNEMOSYNE_RUNTIME_CHECK_DIR:-/tmp/mnemosyne-runtime-check}
compiler=${CXX:-g++}
mkdir -p "$output"
flags=(-std=c++20 -O2 -g -Wall -Wextra -Wpedantic -Werror -UNDEBUG -I"$root/include")
if [[ -n ${EXTRA_CXX_FLAGS:-} ]]; then read -r -a extra <<< "$EXTRA_CXX_FLAGS"; flags+=("${extra[@]}"); fi
for name in runtime_reentrancy runtime_concurrency; do
 "$compiler" "${flags[@]}" -pthread "$root/tests/test_$name.cpp" "$root/src/runtime.cpp" -o "$output/$name"
 timeout 20 "$output/$name"
 printf 'PASS %s\n' "$name"
done
"$compiler" "${flags[@]}" "$root/tests/test_adapters_contract.cpp" -o "$output/adapters_contract"
timeout 20 "$output/adapters_contract"
printf '%s\n' 'PASS adapter propagation and release refusal'
"$compiler" "${flags[@]}" "$root/tests/test_new_handler.cpp" "$root/src/runtime.cpp" "$root/src/global_new.cpp" -o "$output/new_handler"
timeout 20 "$output/new_handler"
printf '%s\n' 'PASS exception-enabled new_handler recovery and throwing handlers'
"$compiler" "${flags[@]}" -fno-builtin "$root/tests/test_global_c_contract.cpp" "$root/src/runtime.cpp" "$root/src/global_c.cpp" -o "$output/c_contract"
timeout 20 "$output/c_contract"
printf '%s\n' 'PASS actual C allocation boundary and errno contracts'
"$compiler" "${flags[@]}" "$root/tests/runtime_lifetime/"*.cpp "$root/src/runtime.cpp" "$root/src/global_new.cpp" -o "$output/lifetime"
timeout 20 "$output/lifetime"
printf '%s\n' 'PASS multiple-TU startup and shutdown lifetime'
"$compiler" "${flags[@]}" -fno-exceptions -fno-rtti "$root/tests/test_noexcept_runtime.cpp" "$root/src/runtime.cpp" "$root/src/global_new_noexcept.cpp" "$root/src/failure_policy.cpp" -o "$output/noexcept_runtime"
timeout 20 "$output/noexcept_runtime"
python3 "$root/tests/check_runtime_policy.py" "$output/noexcept_runtime"
printf '%s\n' 'PASS exception-disabled runtime and standard containers'
for name in runtime global_new_noexcept failure_policy; do
 "$compiler" "${flags[@]}" -fno-exceptions -fno-rtti -c "$root/src/$name.cpp" -o "$output/$name.o"
 nm -u "$output/$name.o" > "$output/$name.undefined"
 if grep -E '__cxa_throw|__cxa_allocate_exception|__gxx_personality|_Unwind_|_ZTI|_ZTS' "$output/$name.undefined"; then
  printf 'FAIL unintended exception/RTTI dependency in %s\n' "$name" >&2;exit 1
 fi
done
printf '%s\n' 'PASS exception-disabled object dependency audit'
