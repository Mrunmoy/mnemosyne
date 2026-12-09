#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
compiler=${ARM_CXX:-arm-none-eabi-g++}
output=${ARM_BUILD_DIR:-/tmp/mnemosyne-arm-noexcept}
mkdir -p "$output"
board=${ARM_BOARD:-mps2-an386}
case "$board" in
 mps2-an386) cpu=cortex-m4; startup=startup.S; linker=mps2.ld; budget=1024; descriptors=256 ;;
 microbit) cpu=cortex-m0; startup=startup_m0.S; linker=microbit.ld; budget=64; descriptors=32 ;;
 *) printf 'Unsupported exception-disabled acceptance board: %s\n' "$board" >&2;exit 2 ;;
esac
flags=(-std=c++20 -mcpu="$cpu" -mthumb -mfloat-abi=soft -Os -g -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-builtin -fstack-usage -I"$root/include" -DMNEMOSYNE_RUNTIME_MAX_ALLOCATIONS="$budget" -DMNEMOSYNE_ACCEPTANCE_DESCRIPTORS="$descriptors")
if [[ ${MNEMOSYNE_NOEXCEPT_PMR:-0} == 1 ]]; then flags+=(-DMNEMOSYNE_NOEXCEPT_PMR=1); fi
for source in src/runtime.cpp src/global_new_noexcept.cpp src/global_c.cpp src/failure_policy.cpp examples/arm/acceptance_noexcept.cpp; do
 name=$(basename "$source" .cpp)
 "$compiler" "${flags[@]}" -c "$root/$source" -o "$output/$name.o"
done
"$compiler" -mcpu="$cpu" -mthumb -c "$root/examples/arm/$startup" -o "$output/startup.o"
"$compiler" -mcpu="$cpu" -mthumb -mfloat-abi=soft -fno-exceptions -fno-rtti -nostartfiles --specs=nano.specs --specs=nosys.specs \
 -Wl,--gc-sections,-Map,"$output/acceptance.map" -T"$root/examples/arm/$linker" \
 "$output/startup.o" "$output/acceptance_noexcept.o" "$output/runtime.o" "$output/global_new_noexcept.o" "$output/global_c.o" "$output/failure_policy.o" \
 -o "$output/acceptance.elf"
nm_tool=${ARM_NM:-${compiler%g++}nm}
size_tool=${ARM_SIZE:-${compiler%g++}size}
"$nm_tool" -C "$output/acceptance.elf" > "$output/symbols.txt"
if grep -E '__cxa_throw|__cxa_allocate_exception|__gxx_personality|_Unwind_' "$output/symbols.txt"; then
 printf '%s\n' 'FAIL: exception or RTTI machinery in exception-disabled firmware' >&2;exit 1
fi
if [[ ${MNEMOSYNE_NOEXCEPT_PMR:-0} != 1 ]] && grep -E 'typeinfo (for|name for)' "$output/symbols.txt"; then
 printf '%s\n' 'FAIL: unintended RTTI in no-PMR exception-disabled firmware' >&2;exit 1
fi
if [[ ${MNEMOSYNE_NOEXCEPT_PMR:-0} == 1 ]]; then
 printf '%s\n' 'NOTE: optional PMR links RTTI from the precompiled libstdc++_nano memory_resource object'
fi
"$size_tool" "$output/acceptance.elf"
printf 'PASS exception-disabled symbol policy: %s\n' "$output/acceptance.elf"
if [[ -n ${QEMU_ARM:-} ]]; then
 timeout 30 "$QEMU_ARM" -M "$board" -nographic -monitor none -serial none \
  -semihosting-config enable=on,target=native -kernel "$output/acceptance.elf"
fi
