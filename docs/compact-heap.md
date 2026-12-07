# Compact first-fit heap

`compact_heap` is an independently usable first-fit heap using caller-owned CPU-accessible memory. Initialize a default-constructed instance with `initialize(span)` and inject it using `as_resource` where required. The existing external-metadata `first_fit_heap<N>` remains available; this variant trades in-band headers and linear structural checks for much smaller external control storage.

Each physical block starts with four uint32 fields: total extent, previous extent, requested size and payload offset. Headers are aligned to `max_align_t`. Extents include header, alignment padding and any unsplittable tail. The chain has no free-list pointers: first-fit search walks physical extents, release searches exact live payload identity, and adjacent free blocks coalesce. Every mutation verifies structural bounds and aggregate live accounting before use. Allocation/release are O(number of blocks), with no constant-time or ISR-safety claim. No metadata comes from an external heap.

On tested x86-64: control 104 bytes, header 16 bytes, minimum physical block 32 bytes. On Cortex-M4: control 52 bytes, header 16 bytes, minimum block 24 bytes. The default external descriptor heap costs 14440/7220 control bytes respectively for 256 descriptors. These are ABI-specific measured sizes, not zero-cost metadata claims. In-band overhead scales with block count; the maximum theoretical live count for tiny allocations is capacity/minimum-block, reduced by alignment and workload fragmentation.

Storage start must be aligned to `max_align_t`; capacity is at least header plus one alignment quantum and at most UINT32_MAX. Trailing incomplete alignment bytes are excluded. Initialization fails while allocations remain live and leaves the old instance intact on invalid input. Memory and allocator instances must outlive all clients. Copies and moves are disabled. External synchronization is required for all operations, including diagnostics.

Native zero allocation and zero reallocation are rejected; null release succeeds. Alignment must be a nonzero power of two. Reallocation's explicit/default alignment specifies the new requirement, rather than automatically retaining a larger old alignment. Existing slack is used when sufficient; otherwise allocate-copy-release preserves the old allocation on failure. Shrinking does not split its tail. Callers manage object lifetime; byte copying does not establish general C++ object relocation.

Release rejects foreign, interior and already-released pointers by exact identity. Stale raw pointers after address reuse cannot be distinguished. Structural corruption returns `corrupt` before allocator metadata mutation, but coherent forged metadata or arbitrary writes into the control object are not prevented. This is diagnostic validation, not memory protection.

Statistics use the shared extent accounting: allocated bytes include live headers/padding/tails, requested bytes count user requests, free bytes/largest free block include free-block header storage. `metadata_bytes` counts current in-band headers; add sizeof(compact_heap) for the external cost. Cumulative size_t event counters can wrap after their representable operation count.

## Executed validation

Tests were written first and initially failed for the absent header. Direct cases cover overflow, alignment, busy/invalid initialization, failed realloc preservation, interior/double release, exhaustion and full coalescing. The independent per-byte occupancy model explores 1,508,598 sequences (7,448,703 decisions), verifies exact first-fit results and retained bytes, and records 1,234,406 allocations/releases, 174,123 successful reallocations and 140,264 rejected zero reallocations. GCC optimized and ASan/UBSan executions pass.

The mixed independent payload/interval oracle covers 4 KiB and 64 KiB heaps with 64 live slots and 100000 decisions each; GCC/Clang optimized and GCC ASan/UBSan pass. A 121-second Clang libFuzzer ASan/UBSan campaign executed 222225 inputs without a detected sanitizer/model failure. LeakSanitizer was disabled under tracing. No wall-clock overnight result is claimed here.

Actual Cortex-M4 QEMU acceptance with this backend and a 64 KiB linker heap passes malloc/new/vector/PMR, startup allocation, constructor failure, nothrow exhaustion and recovery to the initial runtime baseline. `tools/check_allocator_firmware.py` reproduces it. The simulated DMA test in that application does not establish physical-controller behavior.
