# Development and package validation

Use CMake directly or the scripts below with a C++20 compiler, CMake and Ninja. Nix remains optional; `scripts/setup.sh --check` inspects existing prerequisites and `--print-debian` prints a package-manager command without installing it.

- `scripts/build.sh Release` builds in `build/Release`; `MNEMOSYNE_BUILD_DIR` selects an isolated directory and `MNEMOSYNE_JOBS` limits parallelism (default two).
- `scripts/test.sh Debug` builds and runs CTest with assertions enabled even in optimized configurations. Extra arguments are passed to CMake.
- `scripts/validate.sh` executes GCC/Clang configurations, ASan/UBSan, exception-disabled runtime and core dependency checks. Optional toolchain variables enable the corresponding emulator checks. TSan is explicitly enabled with `MNEMOSYNE_RUN_TSAN=1` because host address-space support varies.
- `scripts/format.sh --check` or `--fix` uses `CLANG_FORMAT`; CI uses clang-format 18. `scripts/analyze.sh` accepts `CLANG_TIDY` and extra compiler arguments.
- `scripts/fuzz.sh compact_heap 120` runs actual libFuzzer with ASan/UBSan in a writable temporary corpus. `CXX` must identify a Clang toolchain with libFuzzer. Set `ASAN_OPTIONS=detect_leaks=0` only on hosts where LeakSanitizer cannot execute, and record that limitation.
- `scripts/stress.sh` forwards arguments to the independently checked workload. `scripts/soak.sh` snapshots an exact commit before compilation; see [campaigns](campaigns.md).
- `scripts/benchmark.sh` runs the heap benchmark. Timing under host scheduling is observational, not a worst-case execution-time guarantee.
- `scripts/package.sh --revision HEAD --version 0.1.0 --output /tmp/mnemosyne-package` requires an empty output directory. It builds a committed snapshot, tests and installs it, creates source TAR/ZIP and host binary packages, extracts the binary package, then builds and executes pool, heap, PMR and global-runtime consumers. Pool symbols are checked for unrelated heap/runtime dependencies. The inventory and provenance identify every packaged file and the exact source commit. Uncommitted edits and build directories are excluded.

The default package contains the exception-enabled global C++ target when selected. For exception-disabled consumers, configure with `MNEMOSYNE_GLOBAL_NEW_NOEXCEPT=ON` and leave `MNEMOSYNE_GLOBAL_NEW=OFF`; selecting both is a configuration error. The native no-exception adapters depend on the independently installed `failure_policy` library. Native core targets remain exception-free.

CI definitions cover host compiler/build variants, sanitizers, short fuzzing, core symbol checks, emulation, formatting, static analysis and extracted consumers. Scheduled workflows extend stress/fuzz coverage. The eight-hour self-hosted job requires a dedicated runner and an explicit repository variable; it does not run untrusted pull-request jobs.

Release preparation follows the ecosystem's patch-version convention, starting at `v0.1.0` when no stable tags exist. The release workflow is disabled until `MNEMOSYNE_RELEASES_ENABLED` is set. It additionally requires successful main-branch push CI associated with a merged pull request, packages the exact tested revision, rejects duplicate tags or an already tagged commit, and uses a separate protected `release` environment for publication. Signing/provenance attestations require GitHub's service and have not been executed locally. No script publishes a release or pushes a branch as a side effect of local validation.
