# Mnemosyne coding standard

The read-only convention reference is Charon's `docs/CODING_STANDARD.md`, `CONTRIBUTING.md`, `.clang-format`, CMake targets and `tools/build.sh` / `tools/release.sh`. Mnemosyne is a memory subsystem: bounded heap allocation and optional standard C/C++ compatibility are intentional product features, so Charon's network-stack prohibition on all allocation is not copied into this API.

## Language and ownership

Use C++20. Native core code uses no exceptions, RTTI, OS dependency or hidden external heap. Caller-owned storage, metadata, injected hooks and allocator objects must outlive their users. Check every fallible public call. Return `error`/`result<T>`; do not introduce implicit fallback or silently release ownership after a refused operation. Standard-runtime translation units retain the exception/errno behavior required by their selected compatibility contract. Fatal-policy callbacks must not return.

The accepted release candidate `1160a57` is feature-frozen. Release preparation may add documentation, examples, build/package tooling and mechanical formatting, but does not rename public symbols, change layouts, add allocator features or change failure behavior. Existing internal trailing-underscore fields and local `auto` usage are retained to avoid unrelated implementation churn; new code follows the naming below. Existing deliberate `(void)` discards are individually audited and documented as invariant-dependent cleanup or rollback, rather than rewritten under a release freeze. They are not a precedent for ignoring errors in new code.

## Naming and formatting

Use snake_case for files, namespaces, types, functions and variables; PascalCase for template parameters. New private data members use `m_`; new private constants use `k_`. Public names remain source-compatible. Include units in sizes/times where ambiguity matters. Use explicit types in new teaching examples; reserve `auto` for iterators, structured bindings and lambdas where practical.

Use Allman braces, four spaces, 100-column wrapping, type-bound pointers/references, no tabs, and the repository `.clang-format` (derived from Charon, clang-format 18). Run `tools/build.sh format` or `format-fix`. Formatting must not change tokens or allocator semantics. Keep includes grouped: own header, project headers, platform headers, standard headers. No parent-relative `../` includes. Existing same-directory internal header includes remain supported in both source and installed packages.

## Public contracts and comments

Headers have SPDX, `#pragma once`, file-level Doxygen and ownership/error/timing contracts. Document state transitions, borrowed views, alignment, exhaustion and synchronization assumptions. Adjacent implementation comments explain why a check or cleanup is necessary; preserve technical history and references. Do not claim ISR safety, constant end-to-end latency, arbitrary-corruption resistance or hardware validation without evidence. Stable compatibility overloads inherit their class/file contract; do not duplicate implementation narratives in source files.

Prefer `[[nodiscard]]` for new fallible interfaces. Do not retroactively impose new diagnostics on the frozen public API during release preparation. Examples check results explicitly in Release too; assertions alone are not user-facing error handling. Objects must be destroyed before arena rollback or raw-storage reclamation. Any example using simulated DMA must state that callbacks do not validate a real cache or device.

## Build, tests and delivery

Use target-scoped CMake settings, `mnemosyne::<component>` aliases and exported dependencies. Core/runtime, tests and examples have separate CMakeLists files. Avoid global include paths and compiler flags. Keep throwing and exception-disabled global-new policies mutually exclusive. New examples compile with warnings as errors and consume exported targets through `find_package`.

Canonical commands are `tools/build.sh` and `tools/release.sh`; scripts under `scripts/` and focused tools remain implementation helpers. Build directories are isolated by configuration. Failures propagate unchanged. Nix is optional. `clean` only removes `build/`, preserving historical delivery and recovery artifacts under `dist/`.

Use concise imperative commits, optionally with Charon-style scopes (`docs:`, `build:`, `examples:`, `ci:`). Preserve genuine author/committer metadata, required copyright and third-party notices. Do not add redundant co-author trailers or tool signatures. Work on local main for this explicitly authorized release preparation. Publication requires explicit owner authorization, exact-revision hosted qualification and the configured release gates. Release workflows require exact-commit CI and a separately enabled publication gate.

Historical evidence under `reports/endurance/` is immutable. Do not reformat or relabel those logs. Source changes are checked against the frozen candidate independently of the accepted earlier qualification. Repeat relevant short validation, not unaffected eight-hour campaigns.
