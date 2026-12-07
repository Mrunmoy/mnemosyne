# Configurable TLSF geometry

The existing `tlsf_bounded<Checked>` spelling remains valid with unchanged allocation policy. Additional compile-time parameters are:

```cpp
// Checked, MaximumHeap, Subdivisions, MinimumAllocation, BlockAlignment
mnemosyne::tlsf_bounded<false, 65536, 4> small_heap;
```

MaximumHeap defaults to SIZE_MAX. It limits the supplied span and determines first-level count as bit_width(MaximumHeap). It need not be a power of two. Subdivisions defaults 16 and accepts 1, 2, 4, 8 or 16. MinimumAllocation defaults 1; smaller nonzero user requests reserve this minimum while requested-byte statistics retain the actual user size. BlockAlignment defaults max_align_t, must be a power of two, and cannot be smaller than size_t/pointer alignment. The complete minimum physical block must fit MaximumHeap. Invalid combinations fail compile-time assertions; oversize/unaligned/too-small supplied spans fail initialization without replacing existing state.

A rounded search requirement exceeding configured maximum or actual capacity returns controlled exhaustion before table indexing. Search still uses fixed bitmap operations and one list head. Checked mode retains full structural scans. More subdivisions reduce size-class rounding at the expense of a larger table; larger minimum blocks or alignment increase internal overhead. Native pointers remain in free lists and headers. Compact offset-based TLSF links and elimination of unreachable low classes remain unimplemented; no such savings are claimed.

At 64 KiB maximum on x86-64, S4 control metadata is 696 bytes versus 8432 bytes for the original all-address-space S16 default. At 16 KiB on Cortex-M4, S4 control is 336 bytes, S16 control 1056 bytes, compared with 7220 bytes for external first-fit 256. TLSF in-band headers remain 64 bytes on x86-64 and 32 bytes on Cortex-M4. `reports/allocator-footprint.json` measures 4 KiB through 1 MiB configurations from actual host and Cortex-M4 object data; backing storage is additional. `tests/allocator_footprint.cpp` is the reproducible compiler input.

Configuration tests cover S1/S2/S4/S8/S16, min 1/32/64, alignment 8/16/64, irregular 10000-byte maximum, actual capacity trimming, largest class boundaries and unsupported request rejection. All-size 1..8192 freed-hole reuse tests cover ordinary alignment; over-aligned search retains conservative allowances and can fail despite a physically fitting aligned block. The 900000-decision mixed suite includes both compact and configured TLSF variants with independent payload/range/nonoverlap accounting.

Reducing geometry creates unused high bitmap bits. Adversarial fault injection found those bits needed explicit validation; both first- and second-level masks are now checked before mutation. Temporary copies with either check removed fail deterministic regressions. This is a new configuration-hardening correction, not an asserted defect in the original full-width/default geometry where those bits were all assigned.

The original default regressions continue to pass (200000 mixed decisions across checked/unchecked plus 20480 boundary cases). GCC/Clang optimized and GCC ASan/UBSan configuration tests pass. A 121-second configured-TLSF ASan/UBSan libFuzzer campaign executes 210171 inputs without a detected sanitizer/model failure. Actual Cortex-M4 QEMU runs the 64 KiB/S4 backend through standard C/C++ allocation and returns to the exact startup baseline.

Equivalent 65536-byte total control-plus-backing comparisons are in reports/benchmark-compact.txt. The compact heap served 17577 allocations, configured S4 TLSF 16754, default TLSF 16064 and external first fit 15345 on the same workload. Compact uses full validation per operation and is slower here; benchmark median allocate/release 869/892 ns versus configured TLSF 97/76 ns. These host measurements include scheduling noise and different validation policies; they are not WCET or universal rankings.
