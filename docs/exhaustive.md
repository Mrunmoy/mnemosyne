# Bounded exhaustive heap validation

`tests/test_heap_exhaustive.cpp` replays every operation sequence of length zero through five over 17 operations against a freshly initialized 32-byte, 64-byte-aligned `first_fit_heap<32>`. Three independent client slots allow live fragmentation, release of middle allocations and reallocation while neighbors remain live. The operation alphabet is:

- Allocate into the first empty client slot: `(size,alignment)` of `(1,1)`, `(3,4)`, `(7,8)`, `(17,16)` or `(33,1)`.
- Release client slot 0, 1 or 2.
- Reallocate each of the three slots to size 0, 2 or 19.

Selections targeting an absent allocation or a full client table are no-ops and are not counted as successful allocator operations. The maximum request intentionally exceeds capacity. Smaller requests also fail because of live fragmentation and because reallocation must preserve the old block until replacement succeeds.

The independent reference uses one occupancy boolean per byte and a record of each client's payload and reservation extent. It scans free byte runs to calculate the first aligned fit and reserves alignment padding. Shrinkage retains the existing extent, matching the documented allocator policy; growth is calculated while the old extent remains occupied. It does not read allocator metadata or use allocator statistics to compute expected results. The metadata budget exceeds the maximum number of sequence-created fragments, so this campaign evaluates byte-capacity behavior rather than metadata exhaustion (covered elsewhere).

After every executed operation, independent checks verify exact expected addresses, alignment, bounds, nonoverlap of payload ranges, each live payload pattern, requested/live/reserved/free accounting and production integrity checks. Reallocation verifies all required preserved bytes before installing a new pattern. Failed reallocation leaves the original model and payload intact. Every sequence ends by releasing all remaining allocations and requiring complete capacity recovery and one largest free block spanning the entire heap. A failure prints its complete operation sequence and failing expression for deterministic reproduction.

## Executed evidence

GCC 11 optimized `-O3 -Wall -Wextra -Wpedantic -Werror -UNDEBUG -fno-exceptions -fno-rtti`, Clang 14 optimized and GCC ASan/UBSan runs passed. Sanitizer execution disabled LeakSanitizer because the execution host uses ptrace. Each campaign executed:

| Measurement | Count |
|---|---:|
| Sequences, including shorter prefixes | 1,508,598 |
| Operation selections, including no-ops | 7,448,703 |
| Successful explicit allocations | 1,596,191 |
| Successful explicit releases, including cleanup | 1,424,419 |
| Successful nonzero reallocations | 283,428 |
| Successful zero-size reallocations that release | 171,772 |
| Expected allocation/reallocation failures | 643,890 |

The explicit allocation count equals releases plus zero-size reallocations. Allocation and release performed internally by moving reallocation are counted as one reallocation, not additional successful API operations. These are bounded exhaustive sequences for one size/alignment alphabet, not exhaustive verification of all heap states, a formal proof, or wall-clock endurance testing.

## Independent hardening/runtime review

Review reproduced a failure in the original poisoning wrapper: a fallible backend rejected release during `runtime::reallocate`; the wrapper had already overwritten the original payload with `0xdd`, so realloc returned null with changed original bytes. The concrete reproduction observed byte 221 instead of 42 with one allocation still live. The integration fix makes freed-memory poisoning opt-in and requires an infallible backend for that mode. Default hardening preserves payload when backend release fails.

`tests/test_hardened_review.cpp` preserves the regression: a default hardened resource wraps a backend that rejects precisely the next release. It verifies failed realloc leaves every original byte and its ownership intact, cleans up the replacement, and subsequently recovers all capacity. The test links `src/runtime.cpp` and passes with optimized warnings-as-errors. Runtime synchronization hooks were reviewed against their pre-client configuration and nonreentrant callback contracts; no additional defect was established. This source review does not prove priority safety or race freedom outside those contracts.
