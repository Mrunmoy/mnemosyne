# Runtime allocation qualification

## Exception-disabled integration

`global_new_noexcept.cpp` is an alternative to `global_new.cpp`; never link both replacement sets into one executable. Compile it and `failure_policy.cpp` with `-fno-exceptions -fno-rtti`, linking the ordinary runtime dispatcher. This mode supports scalar/array, aligned, sized-delete and nothrow forms. It requires no exception or RTTI runtime symbols in its own translation units.

Ordinary allocation first attempts the registered resource, then invokes `std::new_handler` and retries when a handler is installed. When no handler remains, `runtime::allocation_fatal` invokes the configured `failure_handler`. The callback receives the failure reason, size and alignment and must not allocate, throw or return. Size is requested bytes for allocation failures and the requested element count when adapter byte multiplication overflows. A returning callback is followed by `abort()`, so ordinary new cannot return an invalid result. A null callback selects abort directly. Configure the callback before concurrent clients start; its lifetime encompasses all allocations and shutdown. A handler that repeatedly returns without making progress can loop indefinitely, matching the selected new-handler retry behavior; this is not a bounded-time API.

Nothrow forms use the same allocation/new-handler retry path, returning null when no handler remains instead of invoking the fatal allocation policy. An exception-disabled application must not install a throwing new-handler. These are explicit toolchain-mode contracts, not a claim that disabled exceptions behave as an ISO exception-enabled runtime.

`noexcept_allocator<T>` and `noexcept_memory_resource` in `adapters_noexcept.hpp` provide explicit injected-resource adapters. They link only `failure_policy.cpp`, not the global dispatcher or replacement operators. Overflow, allocation failure and refused release invoke the nonreturning policy. They do not silently redirect to the system heap. Standard library container length errors and other internal library failures remain toolchain behavior and may call the toolchain's own abort function.

Existing exception-enabled adapters retain their failure exceptions. Both adapter families treat refusal to release a valid owned allocation as a fatal contract violation; silently ignoring a release error previously lost ownership. Recoverable/pinned resources belong in explicit native ownership APIs rather than standard container deallocation.

## Reentrancy, registration and shutdown

Backend reentrancy is rejected in null-hook single-thread mode. For a locked runtime, the optional fourth `synchronization` field `context_id` supplies a stable nonzero identity unique among simultaneously active execution contexts. The dispatcher checks that identity before acquiring the lock, rejecting same-context recursion instead of deadlocking or overwriting the pending registry slot. The identity callback must not allocate, reenter or change identity during an operation. Registry mutation occurs under the configured lock; owner identity is cleared before unlocking.

A reentrant allocation returns null; release and registration return `busy`. Reentrant diagnostics may observe the current live count without reacquiring its own lock. Startup synchronization reconfiguration is rejected while an operation or allocation is active. Configuration remains a startup/shutdown operation: callers must stop all clients, including waiters, before changing hooks; it is not a concurrent lock-replacement facility.

Context-based detection uses only lock-free pointer-sized atomic loads/stores. `context_guard_supported()` reports the target property. On targets such as Cortex-M0 where the compiler does not guarantee lock-free pointer atomics, context-ID configuration returns `incompatible`; single-thread recursion detection and externally locked, strictly nonreentrant operation remain available without libatomic. No unsynchronized fallback flag read is made before locking in that locked mode. Locked mode without a context-ID callback has a nonreentrant backend precondition even on supported targets. Lock callbacks themselves must never allocate or reenter.

The regression reproduced the original slot-overwrite hazard before remediation. It now checks lockless recursion, recursion through a nonrecursive mutex, rejected synchronization changes and four concurrent context-ID clients: 4,002 allocations/releases and 8,004 rejected nested calls. ASan/UBSan and TSan passed the host regression; TSan used a non-PIE executable with process ASLR disabled. A separate multiple-translation-unit test initializes the provider before two static clients, rejects replacement while they own memory, then verifies that both static destructors release before provider shutdown. GCC/Clang constructor-priority attributes are test-platform mechanisms, not portable initialization guarantees.

## C boundary behavior

The actual C replacement now preserves errno across successful `free`, even if an injected backend changes it, and reports `EINVAL` for rejected aligned-allocation arguments rather than mislabeling them as exhaustion. Its existing stricter interface requires an integral size/alignment multiple. `posix_memalign` accepts arbitrary sizes and leaves the output unchanged on failure. Zero-size C allocations reserve a nonzero native allocation; realloc(p,0) selects release-and-null behavior. Null release succeeds, calloc multiplication overflow fails, and failed realloc preserves the original bytes and registry ownership.

Standard C/C++ release requires a backend that releases valid live allocations reliably. `free`, release-and-null `realloc(p,0)`, and global delete abort on refused release because they have no recoverable error result. Use native `runtime::release` or an explicit ownership mechanism when release can legitimately be refused. The qualification tests include an errno-changing backend and a refused-release subprocess; they do not infer that arbitrary foreign or stale C pointers are valid inputs.

Authoritative POSIX Issue 8 sources: [free](https://pubs.opengroup.org/onlinepubs/9799919799/functions/free.html) and [aligned_alloc](https://pubs.opengroup.org/onlinepubs/9799919799/functions/aligned_alloc.html). Acquisition hashes are in `reports/qualification/runtime-references.json`; documents remain outside the repository. The stricter size-multiple policy is documented separately from the POSIX valid-alignment/error requirements.

## Executed embedded evidence

`examples/arm/build_noexcept.sh` builds actual firmware, checks the final ELF for exception symbols and, by default, RTTI, then runs QEMU when `QEMU_ARM` is supplied. It uses the installed ARM GCC 14.3.1 toolchain's `nano.specs` runtime, caller-controlled linker sections and no modified standard-library headers or injected namespace-std declarations. `_sbrk` fails the test if invoked. Startup registers the allocator before static construction. The firmware exercises actual malloc/calloc/realloc/new/delete, over-aligned arrays, std::vector, a dedicated standard allocator, nothrow exhaustion, full recovery, native pools/arena and simulated DMA. Its final ordinary-new exhaustion must reach the configured policy, which checks the failure payload and exits QEMU successfully; returning from ordinary exhaustion fails the test.

- Cortex-M4 `mps2-an386`: 256 KiB linker heap, 256 descriptors, 1,024 runtime registry entries.
- Cortex-M0 `microbit`: 4 KiB linker heap, 32 descriptors, 64 runtime registry entries, 16 KiB total simulated SRAM. This also executes the non-lock-free context-guard fallback. Heap control metadata is 948 bytes.
- Each run reports eight successful allocations, eight releases, three expected failures, zero startup-retained allocations and complete heap recovery before the final deliberate fatal-policy test. These are acceptance counts, not stress evidence.

Set `MNEMOSYNE_NOEXCEPT_PMR=1` for the separate Cortex-M4 PMR variant. It executes successfully without exception machinery, but the vendor's precompiled libstdc++_nano PMR object includes RTTI for memory_resource and its default resources. The script explicitly reports that dependency instead of claiming a fully RTTI-free PMR firmware. The default dedicated-allocator firmware has neither exception nor RTTI machinery in the entire linked ELF. An RTTI-free PMR runtime would require a suitably configured standard-library build; no private standard-library implementation was substituted.

`reports/qualification/noexcept-*.txt` preserve actual output and linked footprint. Stack painting measures only this workload's high-water mark, not worst-case usage. Newlib nosys link warnings for unimplemented signal/process stubs remain visible; those facilities are not exercised. Picolibc has not been executed by this qualification.

## Reproduction

`tools/check_runtime.sh` compiles and executes host C boundaries, container propagation, new-handler behavior, static lifetime, recursion and exception-disabled policy tests. It verifies exact subprocess outcomes: configured fatal exit 73 and SIGABRT if a handler incorrectly returns. `CXX` and `EXTRA_CXX_FLAGS` select an existing compiler; the local Clang 14 invocation used GCC 11 header/library paths recorded in the qualification report.

For embedded execution, set `ARM_CXX` and `QEMU_ARM`, then run `examples/arm/build_noexcept.sh`. Set `ARM_BOARD=microbit` and a distinct `ARM_BUILD_DIR` for Cortex-M0; use a separate directory for the optional PMR mode. Build products are isolated under `/tmp` by default. These examples execute emulated machines, not physical boards or real DMA controllers.

### Installed ARM package acceptance

`tools/check_installed_arm.sh` builds and installs the CMake package with the
exception-disabled global-new policy, then builds a separate `find_package`
consumer from copied firmware fixtures. The consumer has no source include path.
Its link map must show the installed global-new, global-C, runtime and failure
policy archives. The full firmware symbol audit rejects exception, RTTI and
out-of-line atomic machinery. QEMU must exit successfully and print the injected
ordinary-new failure-policy marker.

Both Cortex-M4 (`mps2-an386`) and Cortex-M0 (`ARM_BOARD=microbit`) passed with GCC
14.3.1 and QEMU 8.2.7. M4 text/data/BSS are 6217/80/310704 bytes and painted stack
high-water is 1272 bytes; M0 values are 6545/80/8112 and 1312 bytes. Each ran eight
successful allocation/release pairs, three expected failures, and recovered its
full heap before the deliberate ordinary-new fatal-policy test. Reports and
archive/ELF hashes are under `reports/qualification/installed-arm-*`.

Set `ARM_CXX`, `QEMU_ARM`, and optionally `ARM_BUILD_DIR` (fresh directory),
`ARM_BOARD` and `MNEMOSYNE_SOURCE_ROOT` to reproduce. The last variable is useful
for qualifying another checkout's pending package integration. This establishes
these two emulator/toolchain/package configurations, not universal libc or board
compatibility. The existing nosys `_kill`/`_getpid` linker warnings arise from
Newlib's abort fallback; the firmware injects its own nonreturning policy.
