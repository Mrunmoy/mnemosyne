#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
# Build/install the package, then compile a separate firmware consumer using only
# its installed headers and archives. ARM_CXX and QEMU_ARM must identify tools.
set -euo pipefail
root=${MNEMOSYNE_SOURCE_ROOT:-$(cd "$(dirname "$0")/.." && pwd)}
compiler=${ARM_CXX:-arm-none-eabi-g++}
compiler=$(command -v "$compiler")
: "${QEMU_ARM:?Set QEMU_ARM to qemu-system-arm}"
output=${ARM_BUILD_DIR:-$(mktemp -d /tmp/mnemosyne-installed-arm.XXXXXX)}
mkdir -p "$output/consumer"
output=$(cd "$output" && pwd)
board=${ARM_BOARD:-mps2-an386}
case "$board" in
 mps2-an386) cpu=cortex-m4; startup=startup.S; linker=mps2.ld; budget=1024; descriptors=256 ;;
 microbit) cpu=cortex-m0; startup=startup_m0.S; linker=microbit.ld; budget=64; descriptors=32 ;;
 *) printf 'Unsupported board: %s\n' "$board" >&2;exit 2 ;;
esac
cat > "$output/toolchain.cmake" <<CMAKE
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_CXX_COMPILER "$compiler")
set(CMAKE_ASM_COMPILER "$compiler")
set(CMAKE_CXX_FLAGS_INIT "-mcpu=$cpu -mthumb -mfloat-abi=soft -Os -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-builtin")
set(CMAKE_ASM_FLAGS_INIT "-mcpu=$cpu -mthumb")
CMAKE
installed=${MNEMOSYNE_INSTALLED_PREFIX:-$output/install}
if [[ -z ${MNEMOSYNE_INSTALLED_PREFIX:-} ]]; then
cmake -S "$root" -B "$output/package-build" -DCMAKE_TOOLCHAIN_FILE="$output/toolchain.cmake" \
 -DCMAKE_INSTALL_PREFIX="$output/install" -DCMAKE_INSTALL_LIBDIR=lib -DMNEMOSYNE_BUILD_TESTS=OFF \
 -DMNEMOSYNE_PACKAGE_VERSION="${MNEMOSYNE_PACKAGE_VERSION:-0.1.0}" -DBUILD_TESTING=OFF -DMNEMOSYNE_RUNTIME=ON -DMNEMOSYNE_RUNTIME_MAX_ALLOCATIONS="$budget" \
 -DMNEMOSYNE_GLOBAL_C=ON -DMNEMOSYNE_GLOBAL_NEW=OFF -DMNEMOSYNE_GLOBAL_NEW_NOEXCEPT=ON
cmake --build "$output/package-build" --parallel 2
cmake --install "$output/package-build" > "$output/install.log"
fi
cp "$root/examples/arm/acceptance_noexcept.cpp" "$output/consumer/main.cpp"
cp "$root/examples/arm/$startup" "$output/consumer/startup.S"
cp "$root/examples/arm/$linker" "$output/consumer/board.ld"
cat > "$output/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(installed_arm_consumer LANGUAGES CXX ASM)
find_package(mnemosyne CONFIG REQUIRED)
add_executable(acceptance main.cpp startup.S)
set_target_properties(acceptance PROPERTIES SUFFIX ".elf")
target_link_libraries(acceptance PRIVATE mnemosyne::global_new_noexcept mnemosyne::global_c mnemosyne::adapters_noexcept)
target_compile_definitions(acceptance PRIVATE MNEMOSYNE_ACCEPTANCE_DESCRIPTORS=${DESCRIPTORS})
target_link_options(acceptance PRIVATE -nostartfiles --specs=nano.specs --specs=nosys.specs
 "-Wl,--gc-sections,-Map,${CMAKE_CURRENT_BINARY_DIR}/acceptance.map" "-T${CMAKE_CURRENT_SOURCE_DIR}/board.ld")
CMAKE
cmake -S "$output/consumer" -B "$output/consumer-build" -DCMAKE_TOOLCHAIN_FILE="$output/toolchain.cmake" \
 -Dmnemosyne_DIR="$installed/lib/cmake/mnemosyne" -DDESCRIPTORS="$descriptors" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build "$output/consumer-build" --parallel 2 --verbose > "$output/consumer-build.log"
elf="$output/consumer-build/acceptance.elf"
"${ARM_NM:-${compiler%g++}nm}" -C "$elf" > "$output/symbols.txt"
if grep -E '__cxa_throw|__cxa_allocate_exception|__gxx_personality|_Unwind_|typeinfo (for|name for)|__atomic_' "$output/symbols.txt"; then
 echo 'FAIL: exception, RTTI, or out-of-line atomic machinery in firmware' >&2; exit 1
fi
for archive in global_new_noexcept global_c runtime failure_policy; do
 grep -F "$installed/lib/lib$archive.a(" "$output/consumer-build/acceptance.map" > /dev/null
done
if grep -F "$root/include" "$output/consumer-build/compile_commands.json"; then
 echo 'FAIL: consumer compiled against source headers' >&2;exit 1
fi
"${ARM_SIZE:-${compiler%g++}size}" "$elf"
set -o pipefail
timeout 30 "$QEMU_ARM" -M "$board" -nographic -monitor none -serial none \
 -semihosting-config enable=on,target=native -kernel "$elf" 2>&1 | tee "$output/qemu.log"
grep -F 'PASS ordinary allocation exhaustion reached configured nonreturning policy' "$output/qemu.log" > /dev/null
sha256sum "$elf" "$installed/lib/"*.a > "$output/artifact-sha256.txt"
printf 'PASS installed ARM consumer: %s (%s)\n' "$board" "$output"
