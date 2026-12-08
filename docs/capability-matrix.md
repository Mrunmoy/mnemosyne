# Capability matrix and deployment limits

This matrix describes implemented behavior and available execution evidence. It does not certify a product, establish worst-case timing, or claim physical-board qualification.

| Component | Implemented capability | Qualification evidence | Main limits |
|---|---|---|---|
| External first-fit | Caller-owned storage, configurable external descriptor budget, coalescing, alignment, realloc | Eight-hour seeded traces, exhaustive tests, native/ARM runtime | Linear traversal; descriptor exhaustion can precede byte exhaustion |
| Compact first-fit | Small external control, in-band 32-bit extents, coalescing and validated chain | Post-fix eight-hour continuous campaign, exhaustive tests, fuzzing, M4 execution | Linear traversal and validation; extent representation limits region size; no constant-time claim |
| Configurable TLSF | Compile-time maximum size, subdivisions, minimum request and alignment; optional checked policy | Eight-hour configured campaign, geometry tests, fuzzing, M4 execution | Class rounding can reject requests despite sufficient raw free bytes; checked policy adds traversal; in-band metadata remains significant |
| Segregated heap | Earlier selectable size-class allocator | Direct tests and fuzzing | Experimental; not interchangeable with bounded TLSF guarantees |
| Pools/slabs | Caller-owned fixed storage, bounded metadata, optional synchronization | Direct tests, independent models, fuzzing, native-pool firmware, RTOS execution | Synchronization and object lifetimes remain caller responsibilities |
| Arena/stack | Explicit reset/checkpoint or LIFO allocation | Direct and model/fuzz tests | Object lifetimes must end before reclamation; no arbitrary release |
| Physical pages/buddy | Numeric physical addresses, contiguous allocation, reservation, generation handles | Models, boundary tests, fuzzing, AArch64 execution | No virtual mapping, page-table installation, MMU/MPU enforcement or TLB handling |
| Page zones/sharing | Capability selection, explicit exhaustion fallback, bounded distinct reference identities | Direct regressions, bounded sharing model, compiler/sanitizer/cross tests | Shared external serialization; borrowed views do not transfer ownership; metadata must outlive handles |
| Recoverable leases/DMA | Persistent ownership records, quarantine, generation/transfer identities, cache/domain constraints, scatter description | State-machine model, concurrency/TSan, fuzzing, native-pool M4 firmware | Hardware quiescence/cache callbacks are injected and must be truthful; no real DMA controller exercised |
| Standard C | Actual malloc/calloc/realloc/free/aligned allocation dispatch | Host contracts, Newlib ARM firmware | Explicit runtime installation and release contract; libc-specific integration remains opt-in |
| Throwing C++ | Actual global new/delete, new_handler, arrays, alignment, containers | Host contracts, startup/shutdown tests, ARM firmware | Exception-enabled runtime dependency is intentional |
| Exception-disabled C++ | Separate replacement target, nothrow failure, injected fatal policy, native allocator/PMR adapters | Host policy tests, installed M0/M4 consumers, symbol audits | Fatal callback cannot return normally; optional prebuilt PMR library may contain RTTI |
| Synchronization | Injected locks, cross-thread transfer, optional context recursion detection | Host concurrency/TSan, real FreeRTOS, ThreadX and Zephyr execution | General heaps are not advertised ISR-safe; no universal SMP/priority/WCET guarantee |
| Installed package | Independent interface targets and optional runtime archives | Extracted host consumers and installed ARM consumers | Host binary package is architecture/toolchain specific; use source for other targets |

## Platform evidence

- x86-64 Linux: host compiler/sanitizer/model execution and real RTOS host ports.
- Cortex-M4: QEMU execution of throwing and nonthrowing runtime, native ownership, compact/TLSF and ThreadX applications.
- Cortex-M0: QEMU microbit execution of exception-disabled installed-package consumer.
- AArch64: cross-compiled tests executed under QEMU user emulation.
- Zephyr: native simulation, including kernel allocation and priority-inheritance tests.
- Cortex-M7, Cortex-A9, RP2040, ESP32 and physical hardware: not qualified by this run. No occupied hardware or debug probes were used.
- Picolibc and Renode: no completed runtime qualification. Newlib and Newlib-nano supply the actual ARM libc evidence.

## Known limitations

Finite testing cannot prove absence of all defects. Metadata validation detects documented inconsistencies, not every coherent arbitrary overwrite. Raw pointer reuse is not generation-safe unless the selected API supplies a generation handle. No OS protection boundary is provided.

Soak workloads are single-threaded heap campaigns. Separate concurrency tests do not turn them into eight-hour concurrent or DMA-hardware campaigns. The original external-first-fit soak consists of independent drained traces. Latency histograms include host scheduling; benchmark synchronization and validation policies differ and are disclosed.

The final configured-TLSF timed fuzzer required a fixed-address rerun after pre-banner signal recursion; the initial attempts are excluded from successful results and their cause was not established. See `reports/final/requalification/environment-notes.md`.

LeakSanitizer cannot execute under the test environment's ptrace arrangement; ASan/UBSan results exclude leak-detector coverage. Capacity/accounting and ownership checks independently verify recovery within the exercised workloads.

GitHub workflow definitions are locally linted and their scripts exercised, but hosted workflows, signing, attestation and publication have not run. Release publication remains disabled and requires owner approval. The packaged SBOM is a labeled file inventory with hashes and notices, not a claim of SPDX/CycloneDX certification.
