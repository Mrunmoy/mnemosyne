#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
compiler=${ARM_CXX:-arm-none-eabi-g++}
output=${ARM_BUILD_DIR:-/tmp/mnemosyne-arm-acceptance}
mkdir -p "$output"
flags=(-std=c++20 -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -Os -g -ffunction-sections -fdata-sections -fno-rtti -fno-threadsafe-statics -fno-builtin -fstack-usage -I"$root/include")
for source in src/runtime.cpp src/global_new.cpp src/global_c.cpp examples/arm/acceptance.cpp; do
  name=$(basename "$source" .cpp)
  "$compiler" "${flags[@]}" -c "$root/$source" -o "$output/$name.o"
done
"$compiler" -mcpu=cortex-m4 -mthumb -c "$root/examples/arm/startup.S" -o "$output/startup.o"
"$compiler" -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -nostartfiles --specs=nosys.specs \
  -Wl,--gc-sections,-Map,"$output/acceptance.map" -T"$root/examples/arm/mps2.ld" \
  "$output/startup.o" "$output/acceptance.o" "$output/runtime.o" "$output/global_new.o" "$output/global_c.o" \
  -o "$output/acceptance.elf"
printf 'Firmware: %s\n' "$output/acceptance.elf"
if [[ -n ${QEMU_ARM:-} ]]; then
  timeout 30 "$QEMU_ARM" -M mps2-an386 -nographic -monitor none -serial none \
    -semihosting-config enable=on,target=native -kernel "$output/acceptance.elf"
fi
