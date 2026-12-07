# Elysium memory infrastructure inventory

Inspected read-only on 2026-12-07 at `/home/mrumoy/sandbox/embedded/rtos/ms-os`, HEAD `774af00f6065123927746c404152f4f0cefdd5bb`. Existing unrelated dirty documentation/log/reference files were left untouched. Paths and line numbers below refer to that local snapshot. No Elysium build, checkout, reset or modification was performed. Two isolated host reproductions compiled copied sources under `/tmp/mnemosyne-elysium-inventory`; architecture interrupt control was replaced with a no-op stub, so these establish sequential allocator defects only.

## Inventory and preservation decisions

| Component | Evidence | Portable lessons and boundary |
|---|---|---|
| First-fit coalescing heap | `kernel/inc/kernel/heap.hpp`; `kernel/src/core/heap.cpp:28–310` | Keep an independently selectable first-fit algorithm: address-ordered free list, splitting, immediate two-neighbour coalescing, bounded backing storage and accounting. Replace singleton globals with instances, unchecked arithmetic with checked size/address operations, and architecture locking with injection. Linear search remains linear; do not label it constant-time. |
| Runtime hooks | `kernel/src/core/heap_operators.cpp:13–46` | Existing new/delete route directly to the heap. `_sbrk` returns -1; that does **not** route libc malloc through this allocator. Runtime replacements need distinct tests and C++ failure handling, aligned and nothrow overloads. |
| Block pool | `kernel/inc/kernel/block_pool.hpp`; `kernel/src/core/block_pool.cpp:19–139` | Caller-owned buffer and embedded singly linked free list yield constant operation count. Initialization rounds block size but takes no actual buffer length. Synchronization is explicitly caller-owned. Add checked extent/alignment and allocation-state metadata for duplicate-release detection. |
| Physical frames | `kernel/src/arch/cortex-a9/address_space.cpp:30,247–310`; `kernel/inc/kernel/mmu_a9.hpp:27–50` | 512 boolean availability entries manage 4 KiB pages starting at physical 0x02000000. Allocation scans contiguous runs; allocation result is an integer physical address. Extract the mechanism conceptually into a configurable page allocator; leave address-space policy and mapping elsewhere. |
| MMU | `kernel/inc/kernel/mmu_a9.hpp`; `kernel/src/arch/cortex-a9/address_space.cpp` | Descriptor helpers, permissions, allowlists, L1/L2 pools and map/unmap policy are Elysium concerns. Portable frame ownership should not install tables, enforce privilege or invalidate TLBs. |
| MPU/cache | `kernel/inc/kernel/mpu.hpp`; `kernel/src/arch/cortex-{m3,m4,m7,a9}/mpu.cpp` | Cortex-M configures stack/heap permission regions. A9 implementation now manages MMU/cache behavior, despite the older phase-3 document describing it as a stub. Hardware barriers/cache operations must remain injected mechanisms. |
| Linker regions | `startup/{stm32f207zgt6,stm32f407zgt6,stm32h743iit6,pynq-z2}/linker.ld`; `kernel/src/core/kernel.cpp:118` | Preserve `_heap_start` / `_heap_end` deployment. F207/F407 reserve 16 KiB, H743 128 KiB. PYNQ has a 16 KiB NOLOAD heap and separate section-aligned NOLOAD `.dma_nc` arena (`linker.ld:167–188`). New examples must validate application-owned bounds and overlap and explicitly initialize metadata, with independent instances per supplied region. |

The original first-fit design attributes its algorithm to OSTEP chapter 17. Inspected implementation files carry `SPDX-License-Identifier: MIT` and `Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>`. No top-level license text was found by the inventory's filename search; preserve file notices if adapting source and resolve complete licensing text before redistributing copied code. This inventory recommends independently implemented checked mechanisms and retention of regression intent; it does not import Elysium implementation files.

## Findings and reproductions

1. **Allocation-size overflow reproduced.** `heap.cpp:191` adds a 32-bit header size to a 32-bit request before unchecked rounding (`:73–75`). A 4096-byte host buffer accepted `heap_alloc(UINT32_MAX)` and reported only 16 bytes used. Host reproduction output: `heap UINT32_MAX returned_nonnull=1 used=16`. On a 32-bit target the header size differs but the arithmetic remains unchecked. Reject requests before header addition and alignment; verify failure leaves state unchanged.
2. **Ordinary new failure is incorrect by inspection.** `heap_operators.cpp:19–26` directly returns nullable `heap_alloc`, including for zero-size input, and narrows size_t to uint32_t. The host heap tests intentionally exclude this translation unit. No embedded-runtime execution was performed in this inventory. Native null-on-exhaustion is distinct from ordinary throwing new; isolate exception-aware compatibility and define a terminating failure handler for exception-disabled ordinary new.
3. **Critical sections contain linear traversal, confirmed by inspection.** Allocation establishes `arch::critical_section` at `heap.cpp:197` before the scan at `:203`; free at `:269` calls address-order insertion (`:85`); stats at `:283` scans all free blocks (`:295`). `kernel/inc/kernel/arch.hpp:64–82` defines the guard in terms of interrupt disable/enable. No latency or priority test was executed here. A lock adapter cannot turn first-fit into constant-time operation; require context-specific policy and bound/measure critical-section duration.
4. **Heap pointer validation is limited.** `heap.cpp:254–267` only checks a numerical heap range and an allocated bit at `ptr-sizeof(header)`. It does not establish exact allocation identity, header alignment, sane extent or authentic metadata. It reads the header before entering the critical section. Interior pointers with forged payload bits could pass the check; unaligned pointers can cause invalid header accesses. This was identified statically, not executed as a corruption test. Native hardened release should validate identity and metadata before mutation under the same synchronization as release.
5. **Pool double free reproduced.** `block_pool::free` checks bounds and block alignment, then unconditionally links the block and increments availability. Allocate one block, free it twice, then allocate twice: both releases returned true and both resulting live allocations were identical. Output: `pool first_free=1 second_free=1 duplicate_live=1`. Track allocation state; reject duplicate release without changing counts or links.
6. **Additional checked-arithmetic gaps.** `heap_init` rounds start and narrows pointer difference to uint32_t (`heap.cpp:138,149`) without validating reversed/oversized input. Pool initialization rounds size and multiplies size/count without overflow checks. Physical free checks `idx + count` (`address_space.cpp:303`), which can wrap; it lacks allocation extent/ownership tracking and accepts already-free ranges. These findings were not executed against physical-frame code.
7. **Reset and synchronization require explicit lifetime contracts.** Heap/pool resets discard live state. Pool docs correctly require external synchronization; the phase-3 prose more broadly says all allocators are protected, which should not override the actual code. Page allocation/free functions contain no internal synchronization in the inspected implementation. Preserve operation-level ownership requirements rather than inheriting broad thread-safety claims.

Reproduction method: copy `heap.cpp`, `block_pool.cpp` and their public headers into an isolated temporary directory, provide `kernel/arch.hpp` containing only `namespace elysium::kernel::arch { struct critical_section {}; }`, compile with `c++ -std=c++20 -O0`, and run these sequences:

```cpp
alignas(16) unsigned char heap[4096]{};
heap_init(heap, heap + sizeof heap);
auto* excessive = heap_alloc(UINT32_MAX); // observed non-null, used_size == 16
alignas(16) unsigned char blocks[64]{};
block_pool pool;
pool.init(blocks, 16, 4);
auto* p = pool.allocate();
auto first = pool.free(p);
auto second = pool.free(p);
auto* a = pool.allocate();
auto* b = pool.allocate(); // observed first && second && a == b
```

This isolated diagnostic executable returned success only when both historical defects were reproduced. It did not fill the oversized allocation or attempt out-of-bounds writes.

## Historical regression coverage to retain

`test/kernel/test_heap.cpp` covers zero allocation, alignment, exhaustion, invalid external pointers, split/no-split, first-hole selection, adjacent and both-neighbour coalescing, high-water accounting, reset, fragmented allocation/release, critical-section entry for stats, and full recovery. Preserve these behaviors with independently calculated capacity and content assertions. Its random-pattern test is short and is not evidence of endurance or coverage-guided fuzzing. Add size overflow, over-alignment, invalid interior pointers, double release, independent heaps, failed realloc preservation, corruption containment and concurrent diagnostics.

`test/kernel/test_block_pool.cpp` covers rounded block size, distinct allocations, exhaustion, low-water count, invalid/misaligned release, reuse, reset and full recovery. Preserve those scenarios and add duplicate release, wrong-pool release, generation reuse, undersized storage, arithmetic overflow and live-object destruction.

`test/kernel/test_mmu_a9.cpp` covers descriptor encodings, access permissions, DMA section attributes and ELF-loader cases. These are policy/hardware regression references, not portable allocator tests. `test/kernel/test_address_space.cpp:26,113,167` additionally covers section/page allocation and contiguous mapping; retain portable exhaustion/contiguity/recovery behavior while leaving descriptor and privilege tests in Elysium.

Design sources inspected: `docs/design/phase-3-memory-management.md`, `phase-38-a9-mmu-app-loader.md`, `phase-55-mmu-phase-e.md`; related narrative references are `docs/saga/ch04-memory.html`, `ch20-a9-mmu-pages.html`, and `docs/architecture/sec01-memory-maps.html`. Older design prose contains superseded A9-stub and naming details; current implementation is the inventory authority.

## Source fingerprints

SHA-256 of inspected local implementation files:

| Path | SHA-256 |
|---|---|
| `kernel/src/core/heap.cpp` | `32566e007fdad2a8a92840d676c2ef06227a95b4b0550d77b64ffa4602786b39` |
| `kernel/src/core/heap_operators.cpp` | `e82c92235d15270ff89e834aaeca5060caf6dd97360a4af5bb3400a31895a484` |
| `kernel/src/core/block_pool.cpp` | `3544fb2fa03c8f42805724137aad21604fa06d5f7893e539d82d9bbf8e02f7c6` |
| `kernel/src/arch/cortex-a9/address_space.cpp` | `e790b7a567b5a51083fa378455dd0ba694d1204d75b3240e78a07068b9fa7fdc` |

No Elysium firmware, host suite, first-fit/TLSF comparison or hardware behavior was validated by this inventory. The two executed reproducers are diagnostic evidence, not acceptance of a replacement allocator.
