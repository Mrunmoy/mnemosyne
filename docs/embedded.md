# ARM validation

## Executed Cortex-M4 runtime acceptance

`examples/arm/build.sh` built and executed an actual ARM ELF on QEMU 8.2.7 `mps2-an386` (Cortex-M4). Compiler: GNU Tools for STM32 14.3.rel1, GCC 14.3.1 20250623. The example links Mnemosyne's actual C and C++ replacement translation units, Newlib and libstdc++; this is not a host simulation or a symbol-only demonstration.

The reset handler copies `.data`, zeroes `.bss`, paints the reserved stack, initializes the linker-backed heap, registers it, then invokes `__libc_init_array`. A global object's `new` therefore runs before `firmware_main`. The checked runtime exercises `malloc`, `calloc`, growing and failed `realloc`, ordinary and over-aligned array `new`, constructor failure, nothrow exhaustion, `std::vector` and `std::pmr::vector`. Returned addresses must fall within the linker heap and final capacity must recover to the startup baseline. Independent fixed pools, an arena and a simulated asynchronous DMA state machine also execute.

The `_sbrk` hook terminates the test as a failure if called. It was not called. Linker-map entries identify `malloc`, `calloc`, `realloc`, `free` in `global_c.o` and global allocation/deallocation operators in `global_new.o`. Thus this demonstration checks routing through Mnemosyne, rather than merely supplying memory to Newlib's own allocator.

Observed output, QEMU exit status 0:

```text
Mnemosyne Cortex-M4 runtime acceptance
heap capacity=262144
heap control bytes=7220
verified final free bytes=261052
runtime baseline live=1
allocations=13
releases=12
expected failures=3
peak allocated bytes=4164
painted stack high-water bytes=1904
PASS malloc/new/vector/PMR startup failure recovery pools arena simulated DMA
```

One startup-retained allocation occupies 1092 bytes; this remains live until process shutdown. The test releases its own startup object and every test allocation, restoring that exact baseline. It does not claim zero process-lifetime allocations. The 13/12 allocation/release counts are heap event counts in this acceptance run, not a stress campaign. The tests include 1024 preserved payload bytes across reallocation, 128 checked zero-initialized bytes and vector content checks.

## Linker placement and footprint

Actual linked addresses from `arm-none-eabi-nm` and section inspection:

| Reservation | Start | End | Size |
|---|---:|---:|---:|
| Mnemosyne heap symbols | `0x20004700` | `0x20044700` | 262144 bytes |
| DMA symbols | `0x20044700` | `0x20044800` | 256 bytes |
| Stack symbols | `0x203f8000` | `0x20400000` | 32768 bytes |

Heap and DMA are `NOBITS`/`NOLOAD` sections; they are not initialized by copying flash contents. Heap metadata is explicitly constructed before use. Linker assertions check alignment and nonoverlap with static data, DMA and stack. The heap output section also contains 120 bytes of leading alignment padding; the allocator uses only the symbol-bounded 262144 bytes. The application owns this example memory layout; it is not a universal STM32 board linker script.

`arm-none-eabi-size`: text **87756**, initialized data **1744**, BSS/reservations **311600** bytes. BSS includes 16312 bytes of ordinary zero-initialized state, the heap reservation and padding, DMA reservation, and the 32 KiB stack reservation. This includes Newlib, exception handling and libstdc++ runtime costs; it is not the footprint of the native allocator alone. Heap control metadata is 7220 bytes for `first_fit_heap<256>` on this ABI.

Stack painting observed **1904 bytes** touched by startup and the acceptance workload. GCC `-fstack-usage` reports a **1096-byte** static frame for `firmware_main`; these are different measurements. Painting is a workload high-water observation, can miss writes matching the paint pattern, and is not a worst-case stack proof. No hardware latency measurement is claimed.

ELF SHA-256: `13f757ddc21957c98c507500c4905b2ee553a3043a87d005efc7714a65e4c367`.

## Instantiated freestanding core audit

`tests/core_probe.cpp` instantiates first-fit heap, static and typed pools, both hardened-resource poison policies and the synchronization wrapper, and exercises arena, runtime pool, slab routing, stack allocation, bitmap pages and buddy pages above 4 GiB, region selection, DMA, shared/exclusive leases and both segregated and bounded TLSF modes. `tools/check_core.sh` compiles with `-ffreestanding -fno-exceptions -fno-rtti -Os`, inspects undefined symbols, rejects external allocation/exception/RTTI references and records object size plus per-function stack estimates. Merely including the headers is not the audit.

| Target | Probe object text | Largest emitted probe frame | Undefined dependencies |
|---|---:|---:|---|
| Cortex-M4 Thumb | 13604 bytes | 688 bytes | `memcpy`, `memset`, `__ctzdi2`, `__aeabi_uldivmod` |
| Cortex-M7 Thumb | 13570 bytes | 688 bytes | `memcpy`, `memset`, `__ctzdi2`, `__aeabi_uldivmod` |
| Cortex-A9 Thumb | 13566 bytes | 688 bytes | Above plus `__aeabi_uidiv`, `__aeabi_uidivmod` |
| x86-64 GCC 11 | 25843 bytes | 2368 bytes | None |
| AArch64 GCC 13.2 | 23918 bytes | 2368 bytes | `memcpy`, `memset` |

The largest probe frame includes a local segregated heap control object; it is not an allocator call-stack maximum. Standard memory functions and compiler integer helpers are permitted dependencies, not external heap dependencies. Core-probe SHA-256: `59c14f39886a3055ef7d88fc220b3ad3fd6697051bc16070e347f0c6759c1146`.

M7 and A9 results are cross-compilation/dependency evidence only. They do not establish runtime compatibility, cache coherency, MMU setup or RTOS behavior. The DMA demonstration uses injected simulated completion/cache/map callbacks; it does not exercise a physical DMA controller. Newlib's `nosys` stubs produce link warnings for unsupported file/process/entropy system calls; these capabilities are not exercised. The native core remains exception-free, while the standard C++ compatibility demonstration intentionally enables exceptions.

## Reproduction

```sh
export ARM_CXX=/path/to/arm-none-eabi-g++
export QEMU_ARM=/path/to/qemu-system-arm
examples/arm/build.sh

CXX="$ARM_CXX" NM=/path/to/arm-none-eabi-nm \
  SIZE=/path/to/arm-none-eabi-size tools/check_core.sh -mcpu=cortex-m4 -mthumb
```

The local tool paths used were:

- `/opt/st/stm32cubeide_2.2.0/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.14.3.rel1.linux64_1.0.100.202602081740/tools/bin/arm-none-eabi-g++`
- `/nix/store/b3y5973cmdf67x82053m46ly2g04d69r-qemu-8.2.7/bin/qemu-system-arm`

Build products, map and `.su` files default to `/tmp/mnemosyne-arm-acceptance`; `ARM_BUILD_DIR` overrides that directory. The script uses `-fno-builtin` for runtime replacement sources to prevent compiler transformation of zeroing allocations into recursive `calloc` calls. `QEMU_ARM` is optional: without it the script builds only and does not claim execution.

Raw executed output, ELF sections, routing map excerpts and core audit summaries are preserved in `reports/embedded.txt`.


## Executed AArch64 Linux-user validation

A locally installed GCC 13.2 AArch64 Linux cross-toolchain and QEMU 8.2.7 `qemu-aarch64` executed **19 distinct test binaries** successfully. ELF inspection confirms ELF64/AArch64 machine type. This is actual execution of AArch64 instructions through QEMU user mode, not cross-compilation alone. The tests cover first-fit heap, bounded-state heap exploration, static pools/arenas, independent static review, physical pages/regions/DMA/leases, buddy allocation, segregated heap, bounded TLSF in both modes, slab, stack, hardening, native concurrency, runtime concurrency, adapters, independent runtime/hardening review, actual global C allocation and actual global C++ replacement. The final independent TLSF review was run separately after the initial 18-binary suite; bounded TLSF was repeated after its final invariant checks were added.

Selected independently checked counts:

- Heap exploration: 1508598 sequences and 7448703 decisions; 1596191 allocations, 1424419 ordinary releases, 283428 reallocations, 171772 zero-size reallocations and 643890 expected failures. These distinct counters must not be summed as a single allocation count.
- Buddy exploration: 271453 sequences, 351183 allocations and 351183 releases.
- Physical page model: 26402 allocations and matching releases.
- Native concurrency: 32000 verified allocations with cross-thread release and full recovery.
- Bounded TLSF: each mode executed 100000 selections, 57032 allocations and matching releases, with 143 expected exhaustion results.
- Independent TLSF boundary review: 20480 region/size/alignment cases, comprising 10064 successful allocation/release cases and 10416 expected exhaustion cases; additionally every size_t power-of-two boundary and high alignment was checked in both modes.

The independent review found that bounded TLSF diagnostics initially allowed a live header offset to differ from the fixed header size. A one-byte offset corruption within rounding slack could otherwise evade verification and make a shifted pointer appear valid. The implementation now enforces exact live offsets, zero free offsets and minimum block span. `tests/test_tlsf_review.cpp` preserves the corruption regression; its boundary and arithmetic cases pass x86-64 GCC ASan/UBSan and AArch64 execution.

Raw output is in `reports/aarch64.txt`. Reproduce with:

```sh
AARCH64_CXX=/path/to/aarch64-linux-gnu-g++ \
  QEMU_AARCH64=/path/to/qemu-aarch64 tools/check_aarch64.sh
```

The local compiler was `/nix/store/620wxb05w8yirl55hwq53cd4iz8k41rq-aarch64-unknown-linux-gnu-gcc-wrapper-13.2.0/bin/aarch64-unknown-linux-gnu-g++`; the emulator was `/nix/store/b3y5973cmdf67x82053m46ly2g04d69r-qemu-8.2.7/bin/qemu-aarch64`. `AARCH64_BUILD_DIR` controls artifact placement. No dependency downloads or other repository modifications were needed.

These tests exercise a Linux user ABI with the installed target libc/libstdc++, including pthreads. They do not establish AArch64 bare-metal startup, physical hardware timing, MMU policy, real DMA coherency or priority-based RTOS compatibility. Sanitizers were used for the host review, not inside the AArch64 QEMU run.


## Cortex-M0 and M0+ compile-only checks

The final complete core probe, including both bounded TLSF modes, also passed GCC 14.3.1 freestanding compilation and undefined-symbol inspection with exact target options `-mcpu=cortex-m0 -mthumb` and `-mcpu=cortex-m0plus -mthumb`. Both produced 14150 text bytes and zero data/BSS in the object. Common flags were `-std=c++20 -Os -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics -fstack-usage -Wall -Wextra -Wpedantic -Werror`.

The only undefined dependencies were `memcpy`, `memset` and compiler integer/dispatch helpers: `__aeabi_llsl`, `__aeabi_llsr`, `__aeabi_lmul`, `__aeabi_uidiv`, `__aeabi_uidivmod`, `__aeabi_uldivmod`, `__clzsi2`, `__ctzdi2`, `__ctzsi2`, `__gnu_thumb1_case_uqi`. No external allocator, exception or RTTI dependency appeared. These two targets were not executed; no M0/M0+ runtime or timing claim follows from these checks.
