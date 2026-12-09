# Frozen-source convention audit

Reference: Charon's local coding standard, contributing guide, clang-format, CMake and canonical tools, inspected read-only. Iris and Hephaestus README badges were inspected read-only. No reference repository was changed.

Applied to actual Mnemosyne files: Charon Allman/four-space/type-bound pointer formatting; SPDX identification on project-owned source and tooling; public file/module and operation Doxygen contracts; explicit comments for invariant-dependent cleanup; separate source/test/example CMake ownership; exported-target public examples; canonical build/release commands in CI and documentation. The banner was losslessly optimized and decoded RGBA pixels compared exactly.

The 29 production headers/translation units are compared with accepted candidate 1160a57 using a token digest that preserves string/character literal contents and removes comments/whitespace. All match. This confirms no allocator/runtime token changes or new production files. The manifest is reports/feature-freeze.json; tools/check_feature_freeze.py also runs through the canonical format command. Historical endurance artifacts and benchmark/footprint records are unchanged.

Release-freeze exceptions are explicit in docs/CODING_STANDARD.md: existing trailing-underscore members, local auto usage, public naming and diagnostics are retained. No mechanical private-member rename or new nodiscard diagnostic is imposed on the accepted API. Charon's zero-allocation and no-errno rules are adapted to Mnemosyne's deliberate bounded heap and standard-runtime interfaces. The existing bounded loops and invariant-dependent discarded returns are retained, with rationale beside each occurrence.

Reviewed discarded returns: static_pool initialization is guaranteed by array/static_assert construction; object_pool clear uses the current live identity; heap reallocations release the still-live old block under external serialization; runtime rollback relies on its infallible backend-release contract; recoverable lease/transfer destructors retain refused ownership in persistent registry/quarantine state. These are documented existing contracts, not proof against application misuse.

Public teaching examples check every fallible call in Release builds; expected exhaustion, stale identities and ownership refusal are explicit. Hardware statements distinguish host simulation, real RTOS execution under simulation/emulation and unqualified physical hardware.
