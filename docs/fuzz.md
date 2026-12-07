# Heap fuzzing and independent review

A Clang 14 libFuzzer campaign executed production `first_fit_heap<32>` over a 2048-byte aligned backing array. The independent model records 16 live slots, checks numerical intervals and requested-byte totals, and validates per-byte patterns after every operation. Operations include allocation, zero-initialized allocation, release, grow/shrink/zero reallocation, invalid alignment, controlled interior-pointer rejection and checked multiplication overflow. Failed reallocations leave the independently tracked original buffer subject to subsequent pattern validation. Every input ends with full release and a full-capacity allocation/release check.

Input bytes are commands; the runner uses coverage feedback rather than a configured loop of repeated allocation/free. ASan and UBSan instrument the actual production header. Seed files in `tests/fuzz_corpus/heap` cover coalescing, reallocation and limits. This is a short fuzz regression campaign, not endurance evidence or a proof of correctness.

## Executed campaign

Host x86-64, Ubuntu Clang 14.0.0, GCC 11 standard-library headers. Seed 1729; maximum input length 1024; requested runtime 60 seconds. Actual final libFuzzer statistics:

```text
Final coverage: 189 points, 1240 features; corpus: 337 inputs / 27 KiB
Done 199637 runs in 61 second(s)
stat::number_of_executed_units: 199637
stat::average_exec_per_sec:     3272
stat::new_units_added:          763
stat::slowest_unit_time_sec:    0
stat::peak_rss_mb:              124
```

No sanitizer diagnostics, model invariant failures or crash artifacts were produced. Executions count complete fuzzer inputs; these are **not** allocation/deallocation counts. LeakSanitizer was disabled because this environment runs under ptrace; ASan and UBSan remained enabled.

Reproduction (copy tracked seeds into a disposable corpus before running, because libFuzzer writes corpus additions):

```sh
clang++ -std=c++20 -O1 -g -fsanitize=fuzzer,address,undefined \
  -fno-omit-frame-pointer -isystem /usr/include/c++/11 \
  -isystem /usr/include/x86_64-linux-gnu/c++/11 \
  -L/usr/lib/gcc/x86_64-linux-gnu/11 -Iinclude tests/fuzz_heap.cpp \
  -o /tmp/mnemosyne-fuzz-heap
mkdir -p /tmp/mnemosyne-fuzz-corpus
cp tests/fuzz_corpus/heap/* /tmp/mnemosyne-fuzz-corpus/
ASAN_OPTIONS=detect_leaks=0 /tmp/mnemosyne-fuzz-heap \
  /tmp/mnemosyne-fuzz-corpus -seed=1729 -max_total_time=60 \
  -max_len=1024 -print_final_stats=1
```

Source SHA-256 at execution:

- `include/mnemosyne/heap.hpp`: `1caf604d0838593b6f20500116deff9c49a0d4781df88a725129d534d77f7671`
- `tests/fuzz_heap.cpp`: `8abc326011b391cc3a906f4ded9a13178f4fc9e7e8569423e62b62a222f7127a`

## Independent adversarial review

Inspection covered `heap.hpp`, `runtime.cpp`, `adapters.hpp`, and `global_new.cpp`. A runtime defect was identified: reallocation ignored an injected backend's release failure and returned a replacement while retaining the original allocation. The implementation now rejects the reallocation and attempts to release the replacement. `tests/test_review.cpp` reproduces the old failure using a backend refusing release of the original buffer, and verifies the corrected behavior. A temporary copy with the old release behavior aborts on the regression assertion; the fixed source passes GCC ASan/UBSan.

The review tests additionally verify descriptor-budget exhaustion accounting, in-place reallocation, full recovery, allocator propagation between different resources and allocation multiplication failure. No first-fit memory-integrity defect was found in this review and campaign.

Subsequent integration added injected runtime lock hooks and concurrent host regressions; see runtime.md. This fuzz campaign itself does not establish concurrent thread safety. If an injected backend refuses both the original release and cleanup of the replacement, cleanup cannot guarantee recovery; production runtime backends must release their valid unpinned allocations reliably. The review does not establish arbitrary metadata-corruption containment, RTOS priority safety or embedded runtime compatibility.

## Experimental segregated allocator campaign

`tests/fuzz_segregated.cpp` uses the same independent payload/interval oracle against production `segregated_heap`, preserving requested alignment on realloc and accommodating its documented zero-realloc rejection and in-band header budget. Clang ASan/UBSan libFuzzer, seed 1984, max length 1024, executed **140,110 inputs in 61 seconds**, final coverage **397**, features **2684**, corpus 384 inputs / 26 KiB, peak RSS 113 MiB. No detected sanitizer or model failures. Raw output is reports/fuzz-segregated.txt. This is a short fuzz campaign, not overnight endurance. CMake option `MNEMOSYNE_FUZZ=ON` builds both Clang harnesses.

## Bounded TLSF campaign

`tests/fuzz_tlsf_bounded.cpp` applies that oracle to `tlsf_bounded<true>`, including controlled invalid-pointer rejection. Clang ASan/UBSan libFuzzer, seed 7817, max input length 1024, completed **86,182 inputs in 61 seconds** with no detected sanitizer/model failure; peak RSS 86 MiB. The checked policy shares normal mapping/splitting/coalescing code with the unchecked policy, but this fuzz campaign does not test arbitrary invalid inputs against the unchecked precondition-based release path. Full raw final coverage/features/corpus counts are in reports/fuzz-tlsf-bounded.txt. These executions are not a substitute for a long-duration campaign.
