# Release lifecycle

Production allocator functionality is feature-frozen. Changes after the accepted local candidate are limited to publication, packaging, documentation and CI integration. Historical endurance evidence keeps its original tested revisions.

## Build and qualify

Use `tools/build.sh help` for native, compiler, sanitizer, cross-build, emulator, examples, package-consumer and RTOS commands. CI executes these canonical commands on GitHub-hosted Ubuntu runners. `flake.lock` pins the Nix package collection; `nix develop .#ci --command tools/build.sh <command>` reproduces its compiler/emulator environment. Nix remains optional for local users with suitable toolchains.

RTOS source revisions are pinned in CI. `tools/build.sh rtos freertos|threadx|zephyr` requires the corresponding `FREERTOS_KERNEL_DIR`, `THREADX_SOURCE_DIR` or `ZEPHYR_SOURCE_DIR`. Build helpers snapshot inputs before compiling and never modify upstream repositories. Neither ordinary CI nor `validate` starts an eight-hour campaign.

## Release qualification

The lifecycle is feature branch → PR checks → merge to main → main-push CI → eligible release. Superseded PR builds are cancelled; main-push qualification is retained. Manual and automatic paths require successful completed push CI for the exact selected main-history commit in this repository. The selected commit must still belong to main, but may remain eligible if main has subsequently advanced. Packaging always checks out that selected SHA.

Automatic eligibility additionally requires a genuinely merged PR targeting main whose actual `merge_commit_sha` equals the selected SHA. Direct pushes receive CI but cannot automatically release. Manual dispatch supplies an exact qualified SHA and version. The initial v0.1.0 release uses this manual path. Eligibility is rechecked after the release environment gate, immediately before publication.

`tools/release.sh next-version` selects v0.1.0 when there are no stable tags, otherwise increments the highest stable tag's patch version. Full tag history is fetched. Duplicate tags and already released commits are rejected. The release workflow is serialized and requires `MNEMOSYNE_RELEASES_ENABLED=true` plus the configured `release` environment policy.

## Packages

`tools/release.sh package v0.1.0 --arm --revision <sha> --output <empty-directory>` creates exact-commit source ZIP/TAR, Linux x86-64 throwing/no-exception packages and a Cortex-M4 soft-float no-exception package. `tools/release.sh check <directory>` verifies checksums, source identity, versions and file inventories. Extracted host examples and an extracted ARM firmware consumer execute before packaging succeeds. Binary ABI/toolchain limitations are recorded in package provenance; other targets should rebuild from source.

Source packages exclude build outputs, downloaded reference documents and private recovery artifacts. Recovery bundles and internal recovery refs remain private. Technical qualification evidence is retained. `tools/release.sh trigger SHA v0.1.0` dispatches only when `MNEMOSYNE_ALLOW_RELEASE_DISPATCH=1`; the server independently enforces qualification and authorization.

The [local qualification report](../reports/release/validation.md), [example matrix](../examples/README.md), [capability matrix](capability-matrix.md) and original five endurance campaigns distinguish historical evidence, native simulation, QEMU execution and physical-hardware gaps. Hosted execution and actual publication are recorded separately; local logic tests alone do not demonstrate an automatic merged-PR release.
