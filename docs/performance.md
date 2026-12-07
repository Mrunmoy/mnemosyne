# Host heap comparison

An executed equivalent-budget baseline is recorded in `reports/benchmark.txt`. This compares the production first-fit API with the explicitly experimental segregated heap, **not** first fit against established TLSF. No ARM timing or worst-case execution-time conclusion follows from these measurements.

## Workload and accounting

`tests/benchmark_heaps.cpp` runs 20,000 fixed-seed (`0x40d3218`) replacement requests for each heap. Each step selects one of 64 live slots, releases its previous allocation if present, and requests 1–2048 bytes aligned to 16. The slot, size and payload pattern sequence is identical across heaps regardless of allocation success. Exhaustion therefore changes actual live populations and release counts, but not the request trace. All successful allocations are checked for alignment and non-overlap, filled with an independent byte pattern, and checked before release. Every 512 requests the runner validates all payloads, heap integrity and fragmentation. Cleanup checks full capacity recovery. Unexpected errors abort even in optimized NDEBUG builds.

Each heap receives a 65,536-byte **managed-resource budget**, comprising the allocator object plus backing buffer. First fit uses `first_fit_heap<256>` with 14,440 object bytes and 51,088 backing bytes (8 bytes unused after rounding). Segregated uses 2,224 object bytes and 63,312 backing bytes. Per-block segregated headers consume that backing capacity; first-fit metadata occupies its fixed object. This accounts for metadata instead of awarding both heaps equal payload buffers plus unequal free metadata. Test bookkeeping, timing sample arrays, stack alignment padding and compiled code are outside the resource budget. Both are single-threaded without locking.

Elapsed nanoseconds enclose only each API call, including its built-in work. Payload fills/checks, independent overlap checks, periodic explicit `verify`, stats and sorting are outside timed intervals. Segregated allocation and release automatically perform full structural verification; first-fit allocation/release do not. Consequently this comparison measures **current configured APIs with different defensive costs**, not isolated algorithm speed with equal hardening. Allocation samples include expected exhaustion. Cleanup releases are verified/countable but excluded from latency distributions.

Fragmentation is sampled `1 - largest_free_extent / sum_free_extents` when free bytes are nonzero. Extents include block bookkeeping in the segregated implementation, so this is not directly a maximum-user-request metric. Reported peak block bytes include live-block internal overhead; both differ from peak requested bytes. Maximum sampled fragmentation and maximum measured latency are empirical values, not bounds.

## Recorded results

Host x86-64, Ubuntu GCC 11.4.0, C++20, `-O2 -DNDEBUG -fno-exceptions -fno-rtti`. One run on 2026-12-07; host scheduling, instrumentation environment and clock overhead were not isolated. Times can vary substantially between runs.

| Measure | First fit | Experimental segregated |
|---|---:|---:|
| Successful allocations / all releases | 15,345 / 15,345 | 16,996 / 16,996 |
| Expected allocation failures | 4,655 | 3,004 |
| Allocate median / p95 / p99, ns | 211 / 324 / 381 | 1,526 / 1,906 / 2,403 |
| Release median / p95 / p99, ns | 218 / 395 / 474 | 1,574 / 1,998 / 2,554 |
| Largest measured allocate / release latency, ns | 25,701 / 24,144 | 40,293 / 43,075 |
| Peak live block extent bytes | 47,317 | 59,984 |
| Worst sampled external fragmentation | 0.907840 | 0.897436 |
| Final recovered managed free extent bytes | 51,088 | 63,312 |

The segregated baseline is substantially slower on this workload, consistent with its automatic exhaustive structural validation. Its smaller fixed metadata budget permits more managed backing storage and fewer failures. Neither result establishes superiority for other configurations. All completed payload/overlap checks passed; this short benchmark is not a stress or soak campaign.

Reproduce from the repository root:

```sh
c++ -std=c++20 -O2 -DNDEBUG -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-rtti -Iinclude tests/benchmark_heaps.cpp -o /tmp/mnemosyne-benchmark
/tmp/mnemosyne-benchmark
```

Snapshot SHA-256:

- `include/mnemosyne/heap.hpp`: `1caf604d0838593b6f20500116deff9c49a0d4781df88a725129d534d77f7671`
- `include/mnemosyne/tlsf.hpp`: `cdb069ab4f05752c55ea0f29f5781dac1713b60ad3d47f592c6f320169aca60e`
- `tests/benchmark_heaps.cpp`: `916f73096b9ced67c26e65b847c9ec8f6d2097e4d9cd315e2f21ade79634aebe`

## Independent TLSF limitation

Local established TLSF source and its revision/checksum are inventoried in `docs/tlsf.md`. This ESP-IDF variant hardcodes 4-byte internal alignment (`tlsf_control_functions.h:19–25`) while its free headers contain pointers and size_t. It has not been validated as a suitable x86-64 comparison configuration, so it was not included as an unqualified benchmark competitor. No source from that repository was copied, changed or built. A validated 32-bit host/target configuration or an appropriate independent upstream host port remains required. The original TLSF publication remains unavailable in the acquired references. Additional work includes equal-hardening configurations, additional distributions/seeds, latency histograms, code footprint, stack usage, locking/contended runs and target measurements.

## Bounded TLSF comparison

The subsequent identical workload includes `tlsf_bounded<>` in reports/benchmark-tlsf.txt. All three receive the same 65536-byte total control-object-plus-backing budget and 20,000 request selections. The bounded TLSF control object consumes 8432 bytes, leaving 57104 backing bytes; it served 16,064 allocations with 3936 expected failures. Median allocation/release was 56/41 ns versus first-fit's 205/228 ns. Observed maximums were 18,992/24,951 ns; these are host measurements under scheduling noise, not WCET guarantees. All payload checks and final coalescing/recovery checks passed.

Bounded TLSF uses exact-live-pointer/intact-metadata preconditions in this benchmark. The experimental segregated allocator includes per-operation structural validation, while first fit and bounded TLSF have periodic verification outside timed calls. These safety policies are materially different. Bounded TLSF is faster in this workload but does not replace the checked policy for untrusted release inputs. More workloads, independent implementations and hardware timing remain needed.
