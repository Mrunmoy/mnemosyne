# TLSF mechanism with selectable validation

`mnemosyne::tlsf_bounded<Checked>` is separate from the earlier experimental `segregated_heap`. It implements class-boundary rounding, two-level bitmap selection of a list head, rounded block splitting and immediate neighbour coalescing. Allocation and release bookkeeping in the default `Checked=false` configuration have no loop over blocks or free-list entries. This is an algorithmic operation-count property for a fixed integer width, not a measured hard-real-time guarantee.

## Preconditions and validation modes

Both modes require caller-owned CPU-accessible storage aligned to `alignof(std::max_align_t)`, at least one header plus one alignment quantum. Initialization trims trailing incomplete quantum bytes and rejects live reinitialization. No metadata is allocated from a system heap. Allocator and storage outlive allocations and resource views; all access, including diagnostics, requires caller synchronization.

**Unchecked/default release and realloc require an exact live pointer previously returned by this instance, and intact allocator metadata.** Null release succeeds. Elementary address/alignment rejection exists but does not make arbitrary pointers safe. Passing an interior pointer, a stale pointer, a previously released pointer or corrupting metadata violates the unchecked contract and can cause undefined behavior. This explicit precondition is essential to direct header lookup without a linear ownership search. Do not expose unchecked release to untrusted pointers.

`tlsf_bounded<true>` validates the physical chain, neighbour links, class membership, free-list links, bitmap consistency and live counters before mutation. It searches exact live payload identities before release/realloc, rejecting interior, foreign and duplicate pointers without treating their contents as a header. Physical membership checking makes full verification worst-case quadratic in block count. This mode is therefore not constant-time. A detected structural error returns `corrupt` before mutation. Arbitrary coherent metadata forgery, races and use-after-free are not memory protection guarantees.

`verify()` and `stats()` perform full structural scans in both modes. They belong outside timing-sensitive allocator critical sections. Initialization clears a fixed-size class table. Cumulative allocation/release/failure counters are size_t and may wrap after their representable operation count; live-byte/accounting values remain bounded by configured storage.

## Allocation behavior

Native size zero and non-power-of-two alignment are rejected. Search classes use 16 equal subdivisions of each power-of-two range. Request-plus-header bytes are checked and rounded to both the storage quantum and class lower boundary. The next occupied class is selected through bit scans, and only its head is removed; there is no within-class fit scan. A sufficiently large remainder becomes a free block; otherwise the allocation owns the entire selected extent.

Over-alignment adds a conservative checked search allowance, then creates at most one leading free block and one trailing free block. Leading padding is either zero or large enough to hold a complete free block. The live header always sits immediately before payload, permitting direct release lookup. Conservative class/alignment rounding may report exhaustion despite a physically fitting block below the chosen class threshold; it is not best-fit search. Immediate coalescing rejoins at most two neighbouring blocks.

`callocate` checks multiplication before allocation and clears requested bytes. `reallocate` allocates a replacement, copies the minimum old/new requested size, then releases the original; failure preserves original bytes. It does not shrink or expand in place, and a shrink can fail under memory pressure. Zero-size realloc is rejected. Realloc's alignment argument specifies the new alignment; the default does not preserve a larger previous alignment. Clearing/copying time scales with payload size. Raw storage release does not invoke user object destructors.

## Accounting and footprint

On the tested x86-64 ABI each block header is 64 bytes and each allocator instance is 8,432 bytes. The minimum block extent is 80 bytes. The instance contains 1,024 list heads, 64 second-level bitmaps and one first-level bitmap; first-level indexing supports size_t widths up to 64 bits. Every block's metadata consumes supplied backing storage. Class count is currently fixed, not a runtime tuning parameter.

Statistics report managed capacity and free block extents including in-band headers; `allocated_bytes` includes live headers, rounded slack and unsplit tails. `requested_bytes` excludes that overhead. `metadata_bytes` counts all current in-band headers, excluding the allocator object. `largest_free_block` is an extent, not a guaranteed user-allocation size. `failures` counts search exhaustion only. Peak allocated bytes measures peak simultaneous live extent. Code footprint, target stack usage and target latency have not been measured for this implementation.

## Reference traceability

The implementation follows the mapping/search and rounded-split design in Masmano et al., *Implementation of a constant-time dynamic storage allocator*, Software: Practice and Experience 38 (2008), 995–1026, DOI [10.1002/spe.858](https://doi.org/10.1002/spe.858), §§4.2–4.3 and 5. Its first-level logarithmic ranges, linear subdivisions, rounded search threshold, bitmap-directed list-head choice and immediate neighbour merging correspond to those sections. The rounding policy ensures a released isolated block remains reusable for the same request size. No paper code or third-party implementation was copied.

Author bibliography: [University of York](https://www.cs.york.ac.uk/rts/publications/Masmano2008.html). Acquired publisher-formatted paper: [mirror PDF](https://www.wide-dot.com/tlsf/paper/spe_2008.pdf), local `/tmp/mnemosyne-reference-final/tlsf-implementation-paper`, SHA-256 `debf4ac3a1350f59bffbe3d1bd25cd99f3202d1913a22355d9a0edbd6f726cf4`. The published paper is copyrighted and is not redistributed in this repository. See the acquisition report for acquisition evidence.

## Executed tests and limits

Tests were written first and initially failed to compile because the new header did not exist. `tests/test_tlsf_bounded.cpp` exercises both validation modes with all request sizes 1–4096 (including freed-hole reuse beside a live guard), every power-of-two alignment through 4096, checked overflow rejection, zero initialization, live reinitialization, failed realloc preservation and 100,000 mixed selections per mode. Every selection checks structural invariants; successful allocations are independently checked for bounds, alignment and overlap and filled with patterns checked before release and across reallocations. Periodic scans verify all live payloads. Both configurations produced 57,032 successful allocations, 57,032 releases and 143 expected exhaustion outcomes per mixed campaign, with complete final recovery. These counts exclude setup/boundary regressions.

GCC optimized strict/no-exceptions/no-RTTI and ASan+UBSan runs passed; LeakSanitizer is disabled under the tracing environment. Independent review identified a header-offset validation gap, fixed by requiring an exact header-sized payload offset in live blocks and zero offset in free blocks. Additional integration evidence belongs in the consolidated validation report. No formal proof, overnight endurance, ARM execution or independent TLSF performance comparison is claimed by these tests.
