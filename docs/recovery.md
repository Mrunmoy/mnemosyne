# Recoverable buffer ownership

`recovery.hpp` is an optional caller-storage module for asynchronous ownership where release can legitimately fail. It adds no allocator, OS lock, logging system or hardware dependency. `buffer_registry` retains allocation identity, owner, DMA hooks, mapping state and lease counts in a caller-provided `span<buffer_record>`. The registry, records, owner resources and callback contexts must outlive every active record, facade and completion token. Records must be fresh, dedicated storage; copying or reconstructing them while live violates the contract.

All registry access, facade destruction, diagnostics and callbacks require application serialization. **Hooks, observers and owner release callbacks must not reenter the registry**, even synchronously. An observer may enqueue a notification in an independent bounded queue; it must not call back into registry operations. There is no hidden lock. The concurrency test demonstrates one injected application mutex discipline, not implicit thread safety.

## Adoption and recovery

Adopt an existing owned CPU allocation with `registry.adopt(owner, memory)`. Failed adoption leaves ownership with the caller. It rejects zero/overflowing ranges, overlapping registered allocations, overlap with registry metadata, and exhausted record/generation budgets. This API intentionally does not allocate first and then attempt rollback: rollback could fail when no persistent record is available.

A successful `buffer_handle` identifies registry instance, record index and generation. Generation numbers never wrap: records reaching the configured generation budget retire after release. Transfer epochs also stop at their budget. These safeguards apply only within the registry lifetime; handles cannot survive destruction/reconstruction or a reboot. `recovery_handle(index)` enumerates active records, and `inspect(handle)` exposes state, reference count, transfer epoch and last release/recovery error. Thus losing a facade or a copied handle does not discard the only recovery information.

`release(handle)` requires no live lease and no unresolved DMA mapping. A refused release retains the record and payload in `release_pending`; callers can inspect, reacquire or retry. The backend must preserve valid ownership and payload when returning an error. A backend that frees storage and then reports failure cannot be made recoverable by a wrapper. Successful release invalidates the generation handle. Destroying a registry with active records is a fatal ownership-contract violation, including intentional quarantine: keep the registry alive until recovery or whole-system shutdown/reset.

## Leases

`recoverable_exclusive_lease::acquire` creates a move-only writable lease. `recoverable_shared_lease::acquire` and `.share()` create bounded shared readonly leases. Exclusive access cannot coexist with other references; direct registry views and DMA submission are blocked while any lease exists. Reference-count limits are explicit, and overflow/exhaustion leaves existing leases intact. Returned spans are borrowed views and must not be used after the controlling lease ends or ownership changes.

A facade's `reset()` relinquishes its reference. If the last reference's backend release is refused, the facade detaches and returns that error while the registry retains a discoverable pending record with zero references. **This differs from the legacy infallible lease reset**, which retains its local ownership on refusal. Recoverable facade destruction follows the same detach-to-record policy, so it cannot silently lose a refused allocation. `.recovery_handle()` remains useful after reset; a registry observer and enumeration also locate pending releases. Move construction transfers the facade; move assignment is deliberately absent.

## DMA protocol

Configure DMA hooks and constraints while the allocation is CPU-owned and unleased. `submit(handle, direction)` validates and maps storage, performs cache preparation and returns a generation-and-transfer token. The driver must start hardware only after success. `map` and `prepare` must not start a transfer. A successful map must support a paired infallible `unmap`, including rejected constraints or failed preparation. Mapping/cache operations, barriers and actual controller checks belong to the injected platform implementation.

| State | CPU view/release | Recovery meaning |
|---|---|---|
| cpu_owned, completed | Allowed when unleased | CPU ownership established |
| failed_quiesced, cancelled_quiesced | Allowed when unleased | Failed/cancelled outcome **and** hardware quiescence/cache completion established |
| device_owned | Blocked | Hardware may access the allocation |
| ownership_uncertain | Blocked | Timeout, failed cancellation, or completion without proven quiescence |
| quarantined | Blocked | Lost transfer facade or failed cache completion; mapping retained |
| release_pending | CPU access/retry allowed when unleased | Backend refused release; durable ownership remains |

A timeout calls `mark_uncertain` and never clears pinning. `complete(token, outcome)` checks actual injected quiescence first. False/error-as-false leaves ownership uncertain. Cache-finish failure quarantines the allocation without unmapping it; retry must be supported by the platform finish hook. Only quiescence plus successful cache finish permits unmapping and transition to a CPU state. Failed/cancelled driver status alone is never evidence of quiescence. Controller reset can permit recovery only when the injected quiescence check can actually establish safety after reset.

The move-only `dma_transfer` facade quarantines a still-active record on destruction. Its token may be retained, or recovered from an enumerated handle plus `inspect().transfer`. A late callback cannot complete a newer transfer: generation and epoch must both match. A stale facade's destructor cannot quarantine a reused record or a newer transfer. No automatic cancellation or controller reset is attempted.

## Cache lines, device constraints and scatter/gather

The configured cache-line size must be a power of two. Both allocation start and entire extent must be multiples of it, so cache maintenance need not touch an adjacent allocation's cache line. Device alignment and a checked half-open device-address range apply to the full mapped extent. Capability masks and contiguous-memory requirements are checked without fallback. These declarations are application-provided facts; the platform mapper and optional `accept` callback must establish actual controller accessibility/translation/coherency. Alignment alone does not prove DMA safety.

Simultaneously mapped ranges cannot overlap within a mapping domain. A domain identity distinguishes separate device/IOMMU address spaces where the same numeric address is legitimate. Each successful map/unmap pair must have independent ownership semantics; a mapper must not invalidate another mapping when rolling back a rejected map.

`describe_scatter(tokens, output)` exports bounded caller-owned address/length descriptors only after validating the complete token group, common domain/direction and duplicate rejection. Failure leaves output unchanged. It does not start hardware, atomically submit/cancel a group, retain descriptor-array lifetime, or make uncertain hardware safe. The application owns those policies and must keep all referenced mappings and descriptor storage valid until the group is quiescent.

## Legacy APIs and failure policy

`exclusive_lease` and `shared_read_lease` remain lightweight APIs for resources guaranteeing release success on valid live ownership. Explicit reset refusal still retains ownership and allows retry. Destructors now call an optional `ownership_failure_handler` and then fail-stop if release is refused, rather than silently dropping the allocation. A shared control object cannot be destroyed with references outstanding. Legacy `dma_buffer` requires explicit successful release before destruction; asynchronous loss/recovery should use the registry API instead.

The handler must not return. GCC/Clang `__builtin_trap` is a fallback if it does return and the default if no handler is supplied. This introduces no heap, exception or RTTI dependency. Other compiler families require a deliberate platform fail-stop implementation; their support is not claimed. A fatal handler is a contract violation policy, not normal recovery. Subprocess tests preserve these destructor failures without terminating the test runner.

## Budget, complexity and limitations

On tested x86-64, a record is 224 bytes and a registry object is 64 bytes. On Cortex-M4, they are 152 and 48 bytes. Metadata is additional reserved storage, not free heap capacity. The generic record includes optional DMA state even for lease-only use; choose a small record budget or the legacy infallible lease when appropriate. No existing pool/heap consumer must include this module.

Handle lookup, lease counting and individual state transitions are constant-size bookkeeping plus injected callback cost. Adoption, mapping-overlap checks, registry destruction and statistics scan the record budget. `verify` and duplicate/scatter validation can be quadratic. Callback timing, cache operations and allocator release cost are not bounded by these bookkeeping statements. No ISR safety or hard-real-time latency is claimed.

The registry protects documented ownership transitions; it does not enforce memory protection, validate arbitrary CPU address accessibility, make saved raw pointers safe, survive arbitrary metadata corruption, or manage page tables/IOMMUs. `verify` detects enumerated invariant corruption but mutation APIs assume intact metadata. Persistent here means an application-owned object retained across facade lifetimes, **not crash-consistent or nonvolatile storage**.

## Validation

- Initial tests failed to compile before the new APIs existed; implementation followed the specified error/state contracts.
- A copied `4d6ddfd` legacy destructor reproducer shows a refused release returning from destruction without a surviving control object. New subprocess tests establish fail-stop handling; explicit reset remains retryable.
- Independent ownership-state model: 271453 sequences and 1332588 decisions, 95451 adoptions/releases, 13186 transfers/completions, 2256 expected release refusals, full final recovery and payload checks.
- Boundary regressions cover record/reference/generation/transfer limits, retirement, stale handles/tokens, overlapping CPU/device ranges, mapping domains, cache-line start/extent, device-range overflow, capability/contiguity rejection, map/prepare/finish failures and scatter failure atomicity.
- Four-thread regression: 40000 allocations, cross-thread releases and DMA transfers; delayed completion, quarantine, failed cache finish and refused final shared release are exercised. ASan/UBSan and TSan passed with external serialization. TSan uses non-PIE plus process ASLR disabled as in the root validation tools.
- Independent allocator-workstream review supplied `test_recovery_review.cpp`: stale facade destruction beside a newer transfer, failed finish retry, refused last shared release/reacquisition, mapping boundaries and unknown-state corruption. Review prompted explicit state validation and invalid legacy direction rejection.
- `tests/fuzz_recovery.cpp` drives the independent state oracle against production code. The initial Clang14 ASan/UBSan campaign executed 670687 inputs in 121 seconds, coverage 411/features 3000, no detected failure. This preceded the added reviewer hardening checks; final commit-pinned qualification is recorded separately rather than attributing that run to changed code.
- `examples/ownership_arm/build.sh` executes native pool-only recovery on Cortex-M4 QEMU. It uses `-nostdlib -fno-exceptions -fno-rtti`; map/quiescence/cache callbacks are simulations. It is protocol execution evidence, not physical DMA coherency evidence.

Use `tools/check_recovery.sh` for the direct host/AArch64 suite, `RECOVERY_SANITIZE=1` for ASan/UBSan, and `RECOVERY_RUNNER=/path/to/qemu-aarch64 CXX=/path/to/aarch64-g++` for user-mode AArch64 execution. Commands, final source identities, firmware footprint and run counts are preserved in the accompanying reports.

Final immutable source qualification at `eb911c74f9c7331489942b343d9a8cee1059166c` passed the eight-test GCC ASan/UBSan, Clang14 and AArch64/QEMU suites, TSan concurrency test and Cortex-M4 acceptance. A fresh ASan/UBSan fuzz campaign executed 617730 inputs in 121 seconds (coverage 426, features 3141) without a finding. See `reports/recovery-final-manifest.txt` for source/executable identities and `reports/recovery-final-*.txt` plus `reports/fuzz-recovery-final.txt` for logs. These bounded runs do not establish exhaustive hardware or interleaving correctness.
