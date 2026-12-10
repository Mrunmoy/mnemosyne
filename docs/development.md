# Development and package validation

Use CMake directly or the scripts below with a C++20 compiler, CMake and Ninja. Nix remains optional; `scripts/setup.sh --check` inspects existing prerequisites and `--print-debian` prints a package-manager command without installing it.

- `tools/build.sh release` builds and tests MinSizeRel in `build/release`; `MNEMOSYNE_BUILD_DIR` selects an isolated directory and `MNEMOSYNE_JOBS` limits parallelism (default two).
- `tools/build.sh debug` builds and runs CTest with assertions enabled even in optimized configurations. Extra arguments are passed to CMake.
- `tools/build.sh validate` executes GCC/Clang configurations, ASan/UBSan, exception-disabled runtime and core dependency checks. Optional toolchain variables enable the corresponding emulator checks. TSan is explicitly enabled with `MNEMOSYNE_RUN_TSAN=1` because host address-space support varies.
- `tools/build.sh format` or `tools/build.sh format-fix` uses `CLANG_FORMAT`; CI uses clang-format 18. `scripts/analyze.sh` accepts `CLANG_TIDY` and extra compiler arguments.
- `scripts/fuzz.sh compact_heap 120` runs actual libFuzzer with ASan/UBSan in a writable temporary corpus. `CXX` must identify a Clang toolchain with libFuzzer. Set `ASAN_OPTIONS=detect_leaks=0` only on hosts where LeakSanitizer cannot execute, and record that limitation.
- `scripts/stress.sh` forwards arguments to the independently checked workload. `tools/build.sh soak` snapshots an exact commit before compilation; see [campaigns](campaigns.md).
- `tools/build.sh benchmark` runs the heap benchmark. Timing under host scheduling is observational, not a worst-case execution-time guarantee.
- `tools/release.sh package v0.1.0 --revision HEAD --output /tmp/mnemosyne-package` requires an empty output directory. It builds a committed snapshot, tests and installs it, creates source TAR/ZIP and host binary packages, extracts the binary package, then builds and executes pool, heap, PMR and global-runtime consumers. Pool symbols are checked for unrelated heap/runtime dependencies. The inventory and provenance identify every packaged file and the exact source commit. Uncommitted edits and build directories are excluded.

The default package contains the exception-enabled global C++ target when selected. For exception-disabled consumers, configure with `MNEMOSYNE_GLOBAL_NEW_NOEXCEPT=ON` and leave `MNEMOSYNE_GLOBAL_NEW=OFF`; selecting both is a configuration error. The native no-exception adapters depend on the independently installed `failure_policy` library. Native core targets remain exception-free.

CI definitions cover host compiler/build variants, sanitizers, short fuzzing, core symbol checks, emulation, formatting, static analysis and extracted consumers. Scheduled workflows extend stress/fuzz coverage. The eight-hour self-hosted job requires a dedicated runner and an explicit repository variable; it does not run untrusted pull-request jobs.

Release preparation follows the ecosystem's patch-version convention, starting at `v0.1.0` when no stable tags exist. The release workflow is disabled until `MNEMOSYNE_RELEASES_ENABLED` is set. Manual and automatic release paths require successful push CI for the exact current main commit. Automatic eligibility additionally requires that SHA to be the actual merge commit of a merged pull request targeting main. The workflow packages that exact revision, rejects duplicate tags or an already tagged commit, and uses a separate `release` environment for publication; owner approval protection must be configured before enabling releases. Signing/provenance attestations require GitHub's service and have not been executed locally. No script publishes a release or pushes a branch as a side effect of local validation.

For the complete canonical command surface, release gates, explicit toolchain variables and the independent example matrix, see [release preparation](release-preparation.md) and [examples](../examples/README.md). `tools/release.sh package v0.1.0 --arm --output dist/v0.1.0` additionally packages and executes extracted Cortex-M4 no-exception consumers when ARM_CXX and QEMU_ARM are supplied. Host throwing and no-exception binary packages are generated separately.

## Locked sanitizer compiler

The hosted Nix environment uses Clang 18 for the complete ASan/UBSan suite, selected by `MNEMOSYNE_SANITIZER_CXX`. Native GCC 13 builds and GCC TSan remain in the matrix. The first hosted run exposed GCC 13.2's instrumented stack-alignment behavior: a standalone `alignas(64)` 256-byte local array, with no Mnemosyne headers, had address remainder 32 under the locked GCC ASan/UBSan build and remainder 0 under Clang 18. The same defect caused over-aligned library fixtures to fail before valid allocator use. No allocator implementation, assertion, sanitizer flag or test was removed to resolve this toolchain issue.

Outside the locked environment, the sanitizer command uses the selected `CXX` unless `MNEMOSYNE_SANITIZER_CXX` is explicitly supplied. Use a toolchain that honors over-aligned stack objects under instrumentation.
