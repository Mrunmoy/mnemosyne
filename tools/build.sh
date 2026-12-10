#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
command_name=${1:-all}
if [[ $# -gt 0 ]]; then shift; fi
usage() {
 cat <<'HELP'
Usage: tools/build.sh COMMAND [CMake options or command arguments]
  all          Host debug, sanitizers, size release, examples and ARM audit
  debug        GCC/native Debug build and tests
  release      MinSizeRel build and tests
  sanitizers   ASan + UBSan build and tests (no global allocator interposition)
  tsan         Native/runtime/ownership ThreadSanitizer checks
  clang        Clang build/tests; MNEMOSYNE_MODE=Debug|Release
  arm          Cortex-M4 freestanding dependency and footprint audit
  arm64        AArch64 cross-build and QEMU execution
  examples     Install package, independently build/run focused examples
  format       Check clang-format and include hygiene
  format-fix   Apply the repository clang-format policy
  clean        Remove repository build/ only; preserve delivery/recovery artifacts
  emulate      Cortex-M4/M0 runtime, heap and ownership QEMU applications
  consume      Extracted host package consumers; --arm runs installed ARM consumers
  benchmark    Existing allocator benchmark
  soak         Commit-pinned workload runner (arguments forwarded; never implicit)
  validate     Full host matrix plus configured cross/RTOS stages
  audit        Freestanding dependency audit
  lint         Static analysis and shell hygiene
  fuzz         Bounded libFuzzer validation
  rtos NAME    Run pinned FreeRTOS, ThreadX or Zephyr integration
  help         Show this help
Environment: CXX, CLANGXX, CLANG_FORMAT, ARM_CXX, QEMU_ARM, AARCH64_CXX,
QEMU_AARCH64, MNEMOSYNE_BUILD_DIR, MNEMOSYNE_JOBS (default 2),
MNEMOSYNE_SANITIZER_CXX (optional dedicated ASan/UBSan compiler).
Each configuration has an isolated build directory. Nix is optional.
HELP
}
run_host() {
 local name=$1 mode=$2; shift 2
 MNEMOSYNE_BUILD_DIR=${MNEMOSYNE_BUILD_DIR:-"$root/build/$name"} "$root/scripts/test.sh" "$mode" "$@"
}
case "$command_name" in
 all) "$0" debug; "$0" sanitizers; "$0" release; "$0" examples; "$0" arm ;;
 debug) run_host debug Debug -DMNEMOSYNE_GLOBAL_NEW=ON -DMNEMOSYNE_GLOBAL_C=ON "$@" ;;
 release) run_host release MinSizeRel -DMNEMOSYNE_GLOBAL_NEW=ON -DMNEMOSYNE_GLOBAL_C=ON "$@" ;;
 sanitizers) export CXX=${MNEMOSYNE_SANITIZER_CXX:-${CXX:-c++}}; run_host sanitizers Debug -DMNEMOSYNE_SANITIZE=ON -DMNEMOSYNE_GLOBAL_NEW=OFF -DMNEMOSYNE_GLOBAL_C=OFF "$@" ;;
 tsan) exec "$root/tools/check_tsan.sh" "$@" ;;
 clang) export CXX=${CLANGXX:-clang++}; run_host "clang-${MNEMOSYNE_MODE:-Debug}" "${MNEMOSYNE_MODE:-Debug}" -DMNEMOSYNE_GLOBAL_NEW=ON -DMNEMOSYNE_GLOBAL_C=ON "$@" ;;
 arm)
  compiler=${ARM_CXX:-arm-none-eabi-g++}; compiler=$(command -v "$compiler")
  CXX="$compiler" NM="${ARM_NM:-${compiler%g++}nm}" SIZE="${ARM_SIZE:-${compiler%g++}size}" "$root/tools/check_core.sh" -mcpu=cortex-m4 -mthumb "$@"
  python3 "$root/tools/measure_footprint.py" --compiler "$compiler" --objcopy "${compiler%g++}objcopy" --output "${MNEMOSYNE_FOOTPRINT_OUTPUT:-$root/build/arm-footprint.json}"
  ;;
 arm64) exec "$root/tools/check_aarch64.sh" "$@" ;;
 examples) exec python3 "$root/tools/check_examples.py" "$@" ;;
 format)
  "$root/scripts/format.sh" --check
  python3 "$root/tools/check_feature_freeze.py"
  python3 "$root/tools/check_links.py"
  if rg -n '#include[[:space:]]*[<"]\.\.' include src examples tests; then echo 'Parent-relative includes are prohibited' >&2; exit 1; fi
  ;;
 format-fix) exec "$root/scripts/format.sh" --fix ;;
 clean) [[ ! -L "$root/build" ]] || { echo 'Refusing symlinked build directory' >&2; exit 1; }; rm -rf -- "$root/build" ;;
 emulate)
  : "${QEMU_ARM:?Set QEMU_ARM for actual emulated execution}"
  "$root/examples/arm/build.sh"
  python3 "$root/tools/check_allocator_firmware.py"
  ARM_BOARD=mps2-an386 "$root/examples/arm/build_noexcept.sh"
  ARM_BOARD=microbit ARM_BUILD_DIR="${MNEMOSYNE_M0_BUILD_DIR:-/tmp/mnemosyne-canonical-m0}" "$root/examples/arm/build_noexcept.sh"
  "$root/examples/ownership_arm/build.sh"
  ;;
 consume)
  if [[ ${1:-} == --arm ]]; then shift; exec "$root/tools/check_installed_arm.sh" "$@"; fi
  exec "$root/tools/release.sh" package "$@"
  ;;
 benchmark) exec "$root/scripts/benchmark.sh" "$@" ;;
 soak) exec python3 "$root/tools/run_campaign.py" "$@" ;;
 validate) exec "$root/scripts/validate.sh" "$@" ;;
 audit) exec "$root/tools/check_core.sh" "$@" ;;
 lint) "$root/scripts/analyze.sh"; shellcheck "$root"/scripts/*.sh "$root"/tools/*.sh "$root/examples/arm/build.sh" ;;
 fuzz) exec "$root/scripts/fuzz.sh" "$@" ;;
 rtos)
  case "${1:-}" in
   freertos) exec python3 "$root/examples/freertos/run.py" "${FREERTOS_KERNEL_DIR:?Set FREERTOS_KERNEL_DIR}" ;;
   threadx) exec python3 "$root/examples/threadx/run.py" "${THREADX_SOURCE_DIR:?Set THREADX_SOURCE_DIR}" ;;
   zephyr) exec python3 "$root/examples/zephyr/run.py" "${ZEPHYR_SOURCE_DIR:?Set ZEPHYR_SOURCE_DIR}" ;;
   *) echo 'Expected rtos freertos|threadx|zephyr' >&2; exit 2 ;;
  esac ;;
 help|-h|--help) usage ;;
 *) usage >&2; exit 2 ;;
esac
