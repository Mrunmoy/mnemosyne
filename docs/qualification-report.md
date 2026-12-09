# Consolidated local qualification report

Implementation qualification revision: `d05deac09ee6da3eeaee366c85814614474c6035`. Subsequent delivery changes are documentation, evidence and validation tooling; the final archive's exact delivery revision is supplied in `provenance.json` beside the ZIP and in Git archive metadata. This report does not assign historical soak evidence to changed implementations.

## Outcome and scope

The local integration preserves external-metadata first-fit, compact first-fit, configurable TLSF, pools, slabs, arena/stack allocation, physical pages/buddy, native ownership and optional standard-runtime adapters. It adds recoverable DMA/lease ownership, page zones/sharing and a separately selected exception-disabled C++ runtime. Core deployment remains caller-owned/linker-provisioned, exception-free and independent of an OS. No ecosystem repository was modified and no branch, tag or release was published.

The final host matrix passes GCC Debug/Release/MinSizeRel and Clang Debug/Release (48 tests each), ASan/UBSan (41 tests, global replacements intentionally excluded), and exception-disabled runtime (45 tests). Tests include direct regressions, bounded exhaustive models, independent allocation/frame/region models, concurrency and actual runtime contracts. TSan passes native concurrency, runtime concurrency/reentrancy and recoverable ownership transfer. LeakSanitizer is excluded due the host ptrace limitation. Exact commands, timings and logs are in `reports/final/host/`.

ARM execution passes throwing runtime, compact/configured variants, installed no-exception M4/M0 consumers, native ownership and the instantiated-core dependency audit. AArch64 cross-compiled tests execute successfully under QEMU. See `reports/final/cross/`. Actual RTOS results are retained in the original reports and final reruns; these are emulation/native simulation, not physical-board qualification.

## Preserved eight-hour campaigns

Every original manifest and complete log is in `reports/endurance/`; `index.json` preserves their SHA256 hashes. The original external-first-fit run contains 5,294 independently seeded, fully drained traces. The other campaigns are continuous workloads retaining long-lived allocations.

| Campaign | Actual seconds | Allocations | Releases | Reallocations | Expected failures | Recovered bytes |
|---|---:|---:|---:|---:|---:|---:|
| 1d6a39a-compact | 28800.003 | 1,351,452,813 | 1,351,452,813 | 525,156,317 | 542,005,043 | 16,384 |
| 1d6a39a-configured | 28800.035 | 50,103,288 | 50,103,288 | 16,626,404 | 33,839,664 | 262,144 |
| 4d6ddfd | 28808.226 | 2,095,150,554 | 2,095,150,554 | 369,273,071 | 734,693,840 | 32,768 |
| 7ac6d2e-compact | 28800.003 | 152,186,956 | 152,186,956 | 31,695,827 | 294,230,984 | 32,768 |
| ba6d4bb-tlsf | 28800.011 | 160,563,410 | 160,563,410 | 51,452,168 | 117,062,040 | 65,536 |

Exact tested revisions:

- 1d6a39a-compact: `1d6a39a78b0f067459f73ffcf892318e1adf01d9`.
- 1d6a39a-configured: `1d6a39a78b0f067459f73ffcf892318e1adf01d9`.
- 4d6ddfd: `4d6ddfd17b4a6cac71c70ec1b7c7e56559a93950`.
- 7ac6d2e-compact: `7ac6d2e5e331268d1a9a4be09e1117a0898e1cc5`.
- ba6d4bb-tlsf: `ba6d4bbcb17059303b90ac51dc55fe5870a7c893`.

All continuous campaigns ended with zero live allocations, zero unexpected failures, zero payload violations, zero metadata violations and complete recovery. Every original first-fit trace returned success, zero payload errors and 32,768 recovered bytes. Failed allocation attempts are expected under these bounded fragmentation workloads and are never counted as successful allocations.

## Changes since endurance and requalification

`docs/requalification.md` and `reports/endurance/source-comparison.json` record the comparison. Current compact/core headers exactly match the post-fix `7ac6d2e` soak; current configurable TLSF/core exactly match `1d6a39a`. External first-fit/core match their baseline after formatting normalization. The earlier default TLSF soak predates configurable geometry and remains historical evidence only. Current default TLSF receives finite mixed-capacity/boundary qualification and coverage-guided fuzzing in addition to the configured implementation's preserved soak. Page ownership changes receive their separate model, regression, sanitizer and cross-platform tests. No unaffected eight-hour campaign was repeated.

The extra current-default workload executes 2,000,000 checked decisions on 64 KiB. Supplementary 200,000-decision workloads cover checked TLSF on 4 KiB and default TLSF on 1 MiB; the latter reaches 1,120 live allocations. Counts, payload/metadata checks and final recovery are preserved in `reports/final/requalification/`. Additional default/configured fuzzing completed 80,544 and 208,079 inputs respectively, each over 61 seconds, under ASan/UBSan. The configured run used fixed process addressing after two pre-banner stalled attempts; those attempts are excluded and documented in the environment notes. No finite campaign constitutes a proof of absence of all failures.

## Defects and independent review

Reproduced regressions include overlapping physical-page bitmap/record storage, an impossible compact payload offset accepted by verification, and a page-sharing source-pointer mismatch followed before validation. Fixes reject these states before mutation or dereference. Runtime work also addresses backend recursion, C free errno behavior, release refusal handling and aligned_alloc error classification. Tests retain each relevant failure contract.

Separate source reviews covered allocator, runtime and ownership code. Their original reports and source/binary hashes remain available; integrated validation separately reruns the integrated host, emulator, dependency, concurrency and installed-consumer tests. The earlier 2,724,018 static/frame/region fuzz inputs and 617,730 ownership fuzz inputs are separately recorded, commit-pinned evidence, not newly counted final-run inputs. No formal verification claim is made.

## Embedded footprint and real RTOS comparisons

`docs/embedded-footprint.md` provides actual Cortex-M4 control sizes for 4 KiB through 1 MiB heaps, per-block metadata, total firmware text/data/BSS and observed stack high-water. A 64 KiB region requires 7,220 external-control bytes for first-fit/256 descriptors, 52 for compact, or 376 for TLSF/four subdivisions. Compact/TLSF additionally use 16/32-byte in-band headers on this ARM target; alignment, splitting and class rounding add workload-dependent overhead. Static metadata is explicitly additional to managed storage.

`reports/allocator-comparison-summary.md` and the full raw report contain the actual FreeRTOS heap4 and ThreadX byte-pool comparison. Each allocator gets 65,536 total allocator-storage bytes, including rounded control; kernel stacks and system state are separately excluded. Three repeats of two identical traces across four allocators total 2.4 million scheduled decisions. All payload, alignment and recovery checks pass. Mixed-workload successful allocations per trace are compact 20,961, configured TLSF 19,840, heap4 20,974 and ThreadX 21,016, out of 50,061 attempts. Latency percentiles, failed-call costs and refill/max-request capacity are published without hiding unfavorable results. ThreadX deferred coalescing and TLSF class-rounding losses are disclosed. Host SCHED_OTHER timings are not board WCET or equivalent synchronization guarantees.

## Packaging, capabilities and limitations

The installable package exports independent native targets and optional runtime archives. Extracted host consumers pass pool, heap, PMR and standard-runtime execution. Pool-only symbol checks reject unrelated heap/runtime linkage. Installed ARM consumers use only installed headers/archives and pass under M0/M4 QEMU with no unintended exception/RTTI/out-of-line atomic dependencies in the default no-exception fixture. Final package validation and checksums are supplied beside the archives.

Source ZIP/TAR archives come from Git objects, excluding untracked build directories and binary build outputs. They include source, documentation, tests and qualification evidence. Host binaries are supplied separately with file inventory, license notices and provenance. Restricted reference PDFs are not redistributed. GitHub workflows are linted locally; hosted CI, release attestation/signing and publication have not executed.

See `docs/capability-matrix.md` for component and platform status and known limitations, including physical hardware, Picolibc, Renode, real DMA/cache effects, ISR/SMP timing and raw-pointer misuse limits. Finite success does not certify a product. Publication remains subject to explicit owner approval.
