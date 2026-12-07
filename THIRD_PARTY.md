# Provenance

Mnemosyne implementations are independently authored. Read-only architectural sources include Elysium (MIT), Matthew Conte TLSF as vendored by ESP-IDF (BSD-3-Clause), and Linux buddy documentation/source (GPL-2.0). No implementation code from those allocators was incorporated. Exact inspected revisions and hashes, where available, are in docs/elysium-inventory.md, docs/tlsf.md and docs/buddy.md.

The Nix lock reuses the exact nixpkgs input revision and hash already pinned in local Elysium; no Elysium source was modified. Nixpkgs and toolchain dependencies retain their own licenses. The embedded acceptance executable links the installed ARM GCC/Newlib/libstdc++ toolchain and is not distributed as a binary release here.

Public standards/reference downloads are kept outside the repository; source links and acquisition hashes do not grant redistribution rights.
