# Initial v0.1.0 release preparation

The feature-frozen candidate is `1160a57ebc2ce8bcec35d523e82881fe863afa27`. Allocator/runtime behavior and public symbols are frozen. This preparation aligns comments/formatting, examples, packaging and release interfaces; it does not repeat unaffected endurance runs.

## Canonical interfaces

`tools/build.sh help` lists all commands. `all` runs Debug, ASan/UBSan, MinSizeRel, focused installed examples and the ARM dependency/footprint audit. Missing required tools fail explicitly. `validate` runs the compiler matrix, examples and configured optional cross/emulator/RTOS stages. Set `ARM_CXX`, `QEMU_ARM`, `AARCH64_CXX`, `QEMU_AARCH64`, `FREERTOS_KERNEL_DIR`, `THREADX_SOURCE_DIR` and `ZEPHYR_SOURCE_DIR` for applicable stages. `MNEMOSYNE_RUN_TSAN=1` enables the host TSan stage. `soak` is explicit; neither `all` nor `validate` starts an eight-hour campaign.

`tools/release.sh package v0.1.0 --revision <sha> --output <empty-directory>` packages an exact committed snapshot and validates extracted consumers. `next-version` starts at v0.1.0 or increments the largest stable local tag's patch version. `list` reads local release tags; `list --remote` is an explicit read-only GitHub query. `check <directory>` verifies checksums, provenance, source ZIP identity and the installed file inventory. `clean` preserves `dist/`, including recovery bundles.

`trigger --dry-run` describes the prepared dispatch without contacting GitHub. Actual dispatch refuses unless `MNEMOSYNE_ALLOW_RELEASE_DISPATCH=1` is explicitly set after owner authorization. The command takes an exact 40-character current main SHA and stable version. The server-side workflow independently requires `MNEMOSYNE_RELEASES_ENABLED=true` and the `release` environment. No dispatch, push, tag or publication was executed during preparation.

## Eligibility

Manual workflow dispatch must originate on main and identify its exact current tip. The gate queries the CI workflow for a completed successful **push** run with that SHA, main branch and this repository as head repository. PR/fork CI and success for another SHA do not qualify. Automatic workflow-run eligibility additionally checks `merge_commit_sha == selected_sha`, `merged_at`, and a main base in this repository; merely associating a commit with a PR is insufficient. Requiring the current tip conservatively excludes stale successful runs after main advances.

Preparation checks out the selected SHA, creates consistent v0.1.0 package metadata and refuses duplicate tags/already released commits. Publication is a separate job with only the permissions needed for release creation and provenance attestation. Checksum verification and pinned artifact actions are retained. Untrusted pull-request events use hosted runners; the optional private overnight runner accepts only an explicitly enabled manual dispatch on main.

## History and evidence

The complete proposed publication history is local main. Original author/committer identities and commit bodies were audited; no unsolicited signature or redundant self co-author trailer required removal, so no history was rewritten. A complete `git bundle --all` recovery bundle was verified before edits. Historical commit IDs, campaign manifests, logs, footprint and benchmark evidence remain unchanged. Raw technical evidence may retain historical paths; public prose no longer includes transient task coordination.

Delivery includes the final full Git log with subject/body/author/committer/trailers, recovery bundle and verification report, source archive, checksums, validation report, example coverage matrix and package inventory. Hosted release execution and attestation remain unexecuted until explicit owner approval. Before enabling publication, the owner must configure required-reviewer protection on the `release` environment; this local preparation does not claim to have inspected or changed remote environment settings.

The completed local checks, precise execution classes, package policies and remaining limitations are consolidated in the [v0.1.0 validation report](../reports/release/validation.md). The [example matrix](../examples/README.md) and [canonical command results](../reports/release/canonical-commands.json) accompany it.
