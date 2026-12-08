# Endurance provenance and proportionate requalification

All five completed campaigns are preserved under `reports/endurance/`. Each directory contains its original manifest and complete workload log; continuous campaigns also include their completion record. `index.json` records hashes of those preserved files. The original first-fit campaign used separately seeded traces, each drained to full recovery; it was not a single continuously populated heap. The other four retained long-lived allocations throughout their eight hours.

`source-comparison.json` compares current allocator headers and their shared core against the actual tested Git revisions, both byte-for-byte and after applying the repository's clang-format 18 style:

- External-metadata first-fit and shared core differ from `4d6ddfd` only in formatting. Their normalized source matches. Final compiler/sanitizer/model checks cover integration; another eight-hour run is unnecessary.
- Default TLSF at `ba6d4bb` predates configurable geometry. The template implementation changed, so its historical eight-hour result is not relabelled as a current-default result. The current implementation is byte-identical to the configured-TLSF eight-hour snapshot at `1d6a39a`; final tests cover both default and configured geometry, with additional finite default/checked workloads and fuzzing.
- Compact first-fit at `1d6a39a` predates the payload-offset alignment check. That change was independently reproduced, fixed, regression-tested and soaked again for eight hours at `7ac6d2e`. Current compact and core headers are byte-identical to that later snapshot. No further eight-hour repetition is warranted.
- Page allocation gained validation and metadata-overlap checks, and page sharing/zones are new. These are outside the heap campaigns. Direct regression tests, a bounded page-sharing model, independent frame models, sanitizer runs and cross-execution qualify those changes separately.

Formatting does not establish binary identity. Final integration builds and execution results are recorded independently, retaining the historical source/binary hashes and configuration of every earlier campaign. Host latency measurements include scheduling effects and are not worst-case execution-time bounds.
