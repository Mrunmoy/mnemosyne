#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
base=${MNEMOSYNE_VALIDATION_DIR:-"$root/build/validation"}
for mode in Debug Release MinSizeRel; do
 MNEMOSYNE_BUILD_DIR="$base/gcc-$mode" CXX="${GXX:-g++}" "$root/scripts/test.sh" "$mode" -DMNEMOSYNE_GLOBAL_NEW=ON -DMNEMOSYNE_GLOBAL_C=ON
done
for mode in Debug Release; do
 MNEMOSYNE_BUILD_DIR="$base/clang-$mode" CXX="${CLANGXX:-clang++}" "$root/scripts/test.sh" "$mode" -DMNEMOSYNE_GLOBAL_NEW=ON -DMNEMOSYNE_GLOBAL_C=ON
done
MNEMOSYNE_BUILD_DIR="$base/sanitize" CXX="${GXX:-g++}" "$root/scripts/test.sh" Debug -DMNEMOSYNE_SANITIZE=ON
MNEMOSYNE_BUILD_DIR="$base/noexcept" CXX="${GXX:-g++}" "$root/scripts/test.sh" Release -DMNEMOSYNE_GLOBAL_NEW_NOEXCEPT=ON -DMNEMOSYNE_GLOBAL_C=ON
"$root/tools/check_core.sh"
if [[ "${MNEMOSYNE_RUN_TSAN:-0}" == 1 ]]; then "$root/tools/check_tsan.sh"; fi
if [[ -n "${ARM_CXX:-}" ]]; then "$root/examples/arm/build.sh"; "$root/examples/arm/build_noexcept.sh"; "$root/examples/ownership_arm/build.sh"; fi
if [[ -n "${AARCH64_CXX:-}" && -n "${QEMU_AARCH64:-}" ]]; then "$root/tools/check_aarch64.sh"; fi
if [[ -n "${FREERTOS_KERNEL_DIR:-}" ]]; then python3 "$root/examples/freertos/run.py" "$FREERTOS_KERNEL_DIR"; fi
