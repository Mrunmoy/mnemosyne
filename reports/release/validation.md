# v0.1.0 local release qualification

Prepared on 10 December 2026 (Australia/Sydney). The accepted feature freeze is `1160a57ebc2ce8bcec35d523e82881fe863afa27`; the release-preparation implementation tested here is `52098e1718becfb776db5df43ad3e166e34dcc8a`. The delivery commit adds evidence/documentation only. The final source commit is recorded in the delivery's `provenance.json`, ZIP comment and complete publication log. No push, tag, dispatch or publication was performed.

## Scope and source preservation

The actual Charon repository was inspected read-only. Its Allman/clang-format 18 policy, public contract comments, scoped CMake layout, canonical tools and documentation conventions were applied. Frozen public names, internal legacy names and layouts remain unchanged; the documented exceptions avoid behavioral churn. All 29 production C++ headers/translation units match the accepted candidate's token hashes after removing comments and formatting. No allocator implementation changed during this preparation. See [source audit](source-audit.md), [coding standard](../../docs/CODING_STANDARD.md) and `feature-freeze.json` one directory above.

The selected banner was losslessly re-encoded: 1,774 × 887 pixels, 3,120,986 to 2,983,418 bytes, with identical decoded RGBA pixels. Public documentation drops transient coordination material while retaining technical explanations and provenance. History was audited without rewriting: real author/committer identities and complete bodies/trailers remain intact.

## Current compiler and sanitizer execution

All seven isolated host configurations passed via `tools/build.sh validate`. Exact canonical commands, revision, elapsed times and log hashes are in [host-matrix.json](host-matrix.json); the named raw logs are beside it. The local toolchain/upstream-path environment is preserved in [validation-environment.sh](validation-environment.sh); the top-level invocation was `source /tmp/mnemosyne-release-env.sh` followed by `tools/build.sh validate`. Upstream inputs are copied or archived into temporary snapshots before building.

| Configuration | Passed tests |
|---|---:|
| GCC 11 Debug | 49/49 |
| GCC 11 Release | 49/49 |
| GCC 11 MinSizeRel | 49/49 |
| Clang 14 Debug | 49/49 |
| Clang 14 Release | 49/49 |
| GCC ASan + UBSan | 42/42 |
| GCC exception-disabled runtime | 46/46 |

The sanitizer configuration deliberately excludes global allocator interposition; dedicated runtime configurations cover those contracts. Formatting, shellcheck, actionlint and the configured clang-analyzer checks passed. Canonical command execution, including explicit non-repetition of composite aliases, is recorded in [canonical-commands.json](canonical-commands.json).

## Current platform execution

`tools/build.sh validate` completed with exit status 0. [platform-validation.log](platform-validation.log) preserves the full combined output, pinned upstream revisions, exact compiler/emulator versions and firmware hashes.

| Stage | Result and execution class |
|---|---|
| TSan | 4/4 native/runtime/ownership concurrency checks; non-PIE, ASLR disabled |
| Cortex-M4 | Throwing runtime, all allocator firmware variants and ownership application; QEMU |
| Cortex-M0 and M4 | Exception-disabled runtime and fatal-policy acceptance; QEMU |
| Installed ARM | Independent exported-target consumer, actual installed archives; Cortex-M4 QEMU |
| AArch64 | 36/36 checks executed with QEMU user mode |
| FreeRTOS V11.3.3 | Real POSIX port; inheritance 1→4→1, priority-ordered waiters, exhaustion, cross-task release and full recovery |
| ThreadX `4b6e8100d932a3a67b34c6eb17f84f3bffb9e2ae` | Real kernel on Cortex-M4 QEMU; inheritance/restoration and 60,000 allocator cycles |
| Zephyr `ec2bcaaad8a1696a9df1a41a019d0e09b4af2b88` | Real native_sim kernel; inheritance/restoration, cross-thread release, 60,000 allocator cycles and 20,000 native slab cycles |

No physical hardware was used. The RTOS tests above are integration regressions; the separate preserved equal-budget allocator comparisons remain the comparative performance evidence.

## Historical qualification

All five eight-hour campaigns retain their original manifests, logs, completion records and commit IDs. Every hash in `reports/endurance/index.json` was checked; see [preservation results](endurance-preservation.json). No eight-hour campaign was repeated. The accepted [qualification report](../../docs/qualification-report.md) retains the earlier allocator-specific requalification rationale and results; it is not relabeled as a campaign on the release-preparation commit.

The original real FreeRTOS heap4 / ThreadX byte-pool benchmark data, equal-total-storage methodology and detailed embedded footprint measurements are unchanged. See [comparison](../../docs/allocator-comparison.md), [raw comparative summary](../allocator-comparison-summary.md), [footprint](../../docs/embedded-footprint.md) and [capabilities](../../docs/capability-matrix.md). The additional canonical host benchmark in `benchmark.log` is a functionality/regression observation from a shared host, not a replacement performance claim.


The current Cortex-M4 cross-compiled footprint audit reproduced these control sizes (bytes; control is additional to managed storage):

| Managed bytes | External first-fit, 256 descriptors | Compact | TLSF S4 | TLSF S16 |
|---:|---:|---:|---:|---:|
| 4096 | 7220 | 52 | 304 | 928 |
| 65536 | 7220 | 52 | 376 | 1192 |
| 1048576 | 7220 | 52 | 448 | 1456 |

In-band headers remain 16 bytes for compact and 32 for TLSF. [Current raw footprint](arm-footprint.json) records the compiler, command, object hash and all geometries.

## Examples and packages

The [example coverage matrix](../../examples/README.md) maps each requested capability to source, build command, expected behavior and execution class. Both runtime policy installations independently build and run 15 examples: 16 distinct focused executables across the two policies. A separate single-example configure/build/test also passed. The full package test additionally runs four extracted consumers (pool, heap, PMR and runtime), checks selective pool linking, and compiles/executes an extracted Cortex-M4 no-exception package consumer in QEMU.

The source ZIP/TAR contain committed sources, documentation, examples and historical/current evidence, with no build products. Binary packages target Linux x86-64 throwing and no-exception runtime policies, and Cortex-M4 soft-float no-exception runtime. Each contains headers, exported CMake targets, static libraries, license/notices, examples, documentation, file inventory and source/version provenance. All package/configuration versions are 0.1.0. These binaries are toolchain/ABI-specific; rebuild the source for other targets.

## Recovery and release controls

`recovery-1160a57.bundle` is the complete pre-preparation recovery bundle. Its SHA-256 is `ccb3799d77c0e5cf5017b1888a018fda546cd0c933a049c5b23302805110d5aa`. `git bundle verify`, restoration into a bare repository and `git fsck --full` succeeded. The fsck report lists one preserved dangling checkpoint tree, not corruption. Restored main is the exact accepted candidate. This is a recovery artifact, not part of the source ZIP. See [bundle verification](recovery-verification.txt) and [restore verification](recovery-restore.txt).

Nine release eligibility cases passed. Successful push CI must match the exact selected current main commit and repository; automatic release additionally requires the PR's actual merge_commit_sha, merged state and main base. Private overnight execution requires an explicitly enabled manual dispatch on main. Pull requests use hosted runners. Release publication requires an independently enabled variable and release environment; actual hosted execution/attestation has not been exercised or authorized locally. Required-reviewer protection must be configured by the owner before enabling that environment; remote settings were not inspected or modified.

## Genuine limitations

- QEMU and native RTOS ports are execution evidence, not physical-board qualification. No reserved hardware or ecosystem repository was modified.
- DMA callbacks are simulated. Real cache coherence, DMA controllers, MPU/MMU programming, interrupt behavior and worst-case timing remain platform responsibilities.
- Sanitizer results are host-specific. ASan leak detection is disabled in this ptraced environment; TSan requires non-PIE executables with process ASLR disabled. These conditions are recorded rather than generalized to every deployment.
- The 15-example no-exception package suite includes native examples and exception-enabled adapter examples; the `noexcept_cpp` executable and embedded no-exception firmware explicitly use `-fno-exceptions -fno-rtti`.
- Doxygen configuration and source contracts are supplied; generated HTML documentation is not an artifact of this qualification.
- The complete proposed publication log covers main; the original recovery bundle also preserves historical refs. No remote publication or history rewrite was performed.
- Finite tests and historical endurance runs do not establish absence of all defects, arbitrary-pointer safety, ISR safety or hard real-time bounds. Existing detailed capability/contract limitations remain applicable.
