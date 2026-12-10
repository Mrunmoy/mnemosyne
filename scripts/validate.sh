#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
base=${MNEMOSYNE_VALIDATION_DIR:-"$root/build/validation"}
python3 "$root/tools/qualify_host.py" --output "$base/results" --build-root "$base/builds"
"$root/tools/build.sh" examples
"$root/tools/build.sh" audit
python3 "$root/tests/test_release_gate.py"
if [[ ${MNEMOSYNE_RUN_TSAN:-0} == 1 ]]; then "$root/tools/build.sh" tsan; fi
if [[ -n ${ARM_CXX:-} ]]; then
 "$root/tools/build.sh" arm
 if [[ -n ${QEMU_ARM:-} ]]; then
  "$root/tools/build.sh" emulate
  "$root/tools/build.sh" consume --arm
 fi
fi
if [[ -n ${AARCH64_CXX:-} && -n ${QEMU_AARCH64:-} ]]; then "$root/tools/build.sh" arm64; fi
if [[ -n ${FREERTOS_KERNEL_DIR:-} ]]; then python3 "$root/examples/freertos/run.py" "$FREERTOS_KERNEL_DIR"; fi
if [[ -n ${THREADX_SOURCE_DIR:-} ]]; then python3 "$root/examples/threadx/run.py" "$THREADX_SOURCE_DIR"; fi
if [[ -n ${ZEPHYR_SOURCE_DIR:-} ]]; then python3 "$root/examples/zephyr/run.py" "$ZEPHYR_SOURCE_DIR"; fi
