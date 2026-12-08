> Historical foundation status. Current integrated qualification is documented in [qualification-report.md](qualification-report.md), [capability-matrix.md](capability-matrix.md) and [embedded-footprint.md](embedded-footprint.md).

# Validation and delivery status — 7 December 2026

This is a substantial initial subsystem, not completion of the entire production-qualification mission. Executed evidence is distinguished from unverified portability and planned endurance work. All implementation changes are local; nothing has been pushed or published. Elysium and the other ecosystem repositories were inspected read-only.

## Implemented capabilities

| Capability | State and evidence |
|---|---|
| Checked arithmetic and injected resources | C++20 header core; no mandatory OS, exceptions, RTTI or system heap |
| Static allocation | Runtime/static fixed pools, typed generation-safe object pools, slabs, checkpoint arenas and LIFO stacks; deterministic exhaustion/recovery tests |
| Bounded heaps | Independent first-fit instances; distinct bounded TLSF with checked/unchecked policies; experimental fully checked segregated heap retained |
| Physical memory | Bitmap and buddy allocation, 64-bit addresses, contiguous/aligned pages, reservations and generation-safe release; physical memory is never dereferenced |
| Regions and ownership | Deterministic capability selection, exclusive/shared readonly leases, DMA state transitions with injected mapping/cache/quiescence |
| Standard integration | Actual opt-in C allocation and global C++ replacements, allocator_traits-compatible adapter and PMR; configurable registry budget and injected synchronization |
| Diagnostics/hardening | Capacity/live/requested/peak/free accounting, integrity checks, exact-pointer checks where documented, generation handles, optional guard/poison wrapper |
| Integration | Installable independent CMake targets, presets, standalone find_package consumer, pinned Nix shell definition, CI configuration, linker/QEMU and FreeRTOS examples |

Raw allocator pointers have lifetime preconditions. The default bounded TLSF mode assumes exact live pointers and intact metadata; checked mode adds scans. None of these mechanisms provides MPU/MMU/IOMMU isolation. Native APIs introduce no hidden blocking, and general heap operations are not advertised ISR-safe.

## Executed validation

- GCC 11 Debug and optimized, Clang 14 Debug and optimized: 22 integrated tests pass in each final configuration. Reports are under reports/; local Clang uses explicitly selected GCC 11 standard-library paths.
- GCC ASan+UBSan: 18 native/explicit-runtime tests pass; global interposition executables are deliberately separate. LeakSanitizer is disabled because tracing prevents its execution.
- GCC TSan: native synchronized allocator and runtime registry concurrency tests pass with non-PIE executables and process ASLR disabled. Default-PIE startup originally failed with unexpected mapping; tools/check_tsan.sh reproduces the working configuration.
- Independent first-fit small-state model: 1,508,598 exhaustive sequences, 7,448,703 decisions. Buddy model: 271,453 sequences. These are bounded enumerations, not formal verification.
- Clang libFuzzer with ASan/UBSan: first fit 199,637 inputs, experimental segregated 140,110 inputs, checked bounded TLSF 86,182 inputs; each campaign ran 61 seconds. No detected sanitizer/model failure. Inputs are not allocation counts.
- Host threaded adapter: 32,000 verified allocations and cross-thread releases. Injected runtime lock: 40,000 allocate/reallocate/release sequences, also tested with actual global new routing.
- Actual Cortex-M4 QEMU firmware: malloc/new/vector/PMR, startup allocation, exceptions/nothrow, exhaustion/recovery, linker sections, pools/arena and simulated DMA. All test resources return to the startup baseline; one process-lifetime allocation remains live. ELF/map/stack/footprint evidence is in embedded.md.
- Actual AArch64 QEMU user execution: 19 test executables, including native allocators, models, concurrency and standard allocation integration. M0/M0+/M7/A9 are compile/dependency evidence only.
- Actual FreeRTOS V11.3.3 POSIX kernel: priority inheritance 1→4→1, two priority-ordered blocked waiters, exhaustion, cross-task payload checks and complete pool recovery. Upstream inputs are hash-pinned and built only in an isolated temporary snapshot.
- Instantiated core symbol audits on x86-64, AArch64 and ARM variants found no unintended allocator/exception/RTTI dependencies. Byte operations and compiler arithmetic helpers are permitted.
- Installed-package consumer builds and executes out of tree. Nix flake evaluation succeeds; a complete new Nix development-shell build was not performed. CI files were created but no remote CI run was triggered.

## Stress and performance

Four seeded first-fit campaigns executed **130,000,000 operation selections**, comprising **51,447,706 successful verified allocations**, **51,447,706 releases**, **9,071,467 successful reallocations** and **18,033,315 expected failures**. That is **102,895,412 allocation/release operations**, with reallocations reported separately. Every run checks payload patterns, nonoverlap, accounting, integrity and final full recovery of its 32768-byte heap. No payload/invariant failure was detected. Raw counts and pinned binary SHA-256 are in reports/stress-summary.json. The runs lasted 82.02, 82.15, 35.39 and 15.61 seconds respectively; the first two ran concurrently. These are accelerated stress campaigns, **not overnight endurance**.

Equivalent 65536-byte total control-plus-backing host benchmarks compare first fit, experimental segregated allocation and bounded TLSF. Bounded TLSF median allocate/release: 56/41 ns; first fit: 205/228 ns. Different validation policies and host scheduling materially affect these numbers; observed maxima are not WCET. See performance.md for failure counts, fragmentation, budgets and caveats. No independent external TLSF implementation was benchmarked.

On x86-64, default first-fit control metadata is 14440 bytes; bounded TLSF control is 8432 bytes plus 64-byte in-band headers. Cortex-M4 acceptance firmware includes libstdc++/Newlib and exception support: 87756 bytes text, 1744 initialized data, measured stack high-water 1904 bytes. These are distinct from isolated core footprint.

## Provenance and corrected failures

Elysium inventory reproduced uint32 allocation-size wraparound and duplicate pool recycling in temporary copied-source harnesses. Ordinary-new null failure and long critical-section traversal were confirmed by inspection. The portable implementations retain useful first-fit/coalescing and linker-region deployment concepts without importing OS protection enforcement.

Independent reviews found and fixed ignored release refusal during runtime realloc, default release poisoning that violated failed-realloc payload preservation, and incomplete bounded-TLSF offset validation. Dedicated regressions preserve the failures. The buddy tree gained explicit leaf/index guards after optimized warning analysis. These findings are evidence of the review process, not a claim that no other defects exist.

Public C++20 N4861, POSIX alignment, GNU linker and published TLSF research documents were acquired with SHA-256 manifests. The original authors' TLSF site still timed out; a published-paper mirror and author bibliography supplied the research. Restricted documents are not included. Third-party provenance and source limitations are in references.md and THIRD_PARTY.md.

## Outstanding mission work

**No one-hour, eight-hour or 24-hour wall-clock campaign has been executed.** tools/endurance.py is only smoke-tested; it records binary identity and actual elapsed duration, and does not turn a short run into endurance evidence. Long-duration validation must use an immutable reviewed revision/configuration and be repeated after relevant fixes.

Also incomplete: broader workload/heap-size distributions and sustained TLSF stress; fuzzing of every ownership/region/page/runtime interface; independent allocator benchmarks; comprehensive standards/errata traceability; formal verification; real embedded RTOS/ISR/SMP regressions; actual noncoherent DMA hardware/cache behavior; ThreadX/Zephyr/Picolibc integration; physical boards/Renode; board-specific STM32/Zynq mappings; multiple regions inside a single heap instance; configurable TLSF class geometry; page reference counting/zones; quarantine and comprehensive allocation-tag/event/latency instrumentation; exception-disabled standard throwing-new policy.

The local workspace initially had no usable Git metadata, and read-only GitHub ref discovery returned no refs. Local Git metadata was initialized for this delivery. No remote was configured and no publication occurred. Local commit identifiers are supplied in the delivery response and available in git log.
