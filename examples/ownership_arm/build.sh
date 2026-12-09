#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
compiler=${ARM_CXX:-arm-none-eabi-g++}
output=${OWNERSHIP_ARM_BUILD_DIR:-/tmp/mnemosyne-ownership-arm}
mkdir -p "$output"
flags=(-std=c++20 -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -Os -g -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-builtin -fstack-usage -ffunction-sections -fdata-sections -I"$root/include")
"$compiler" "${flags[@]}" -c "$root/examples/ownership_arm/acceptance.cpp" -o "$output/acceptance.o"
"$compiler" -mcpu=cortex-m4 -mthumb -c "$root/examples/arm/startup.S" -o "$output/startup.o"
"$compiler" -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -nostdlib -Wl,--gc-sections,-Map,"$output/acceptance.map" -T"$root/examples/ownership_arm/mps2.ld" "$output/startup.o" "$output/acceptance.o" -lgcc -o "$output/acceptance.elf"
printf 'Firmware: %s\n' "$output/acceptance.elf"
if [[ -n ${QEMU_ARM:-} ]]; then
 timeout 30 "$QEMU_ARM" -M mps2-an386 -nographic -monitor none -serial none -semihosting-config enable=on,target=native -kernel "$output/acceptance.elf"
fi
