# Independent static and physical allocator models

`tools/check_static_models.sh` compiles the production headers against independent state models and executes 4096 deterministic 1024-byte inputs per target, without exceptions or RTTI. Each target also exports `LLVMFuzzerTestOneInput` for Clang libFuzzer; compile its source alone with `-fsanitize=fuzzer,address,undefined -O1 -g -std=c++20 -Iinclude`. Do not link the replay driver into libFuzzer.

`fuzz_static_allocators.cpp` tracks two pool class capacities, requested bytes and slab fallback policy without reading production metadata. It checks allocation outcomes, payload preservation across live allocations, alignment, invalid/interior/double release, exact aggregate accounting and full recovery. Separate mathematical offsets track arena alignment/rollback marker invalidation and stack LIFO exhaustion/release behavior. Caller buffers have fixed explicit alignment, making expected padding independent of production helper functions.

`fuzz_frames.cpp` uses independent 32-page occupancy arrays. It compares first eligible placement, alignment, fragmented exhaustion, reservations and their failure atomicity, immediate stale releases and free-page accounting for bitmap pages and buddy orders. Production `verify()` supplies an additional check, not the model oracle. Permanent reservations are intentionally retained at end; every live dynamic allocation is released.

`fuzz_regions.cpp` compares region interval validity using subtraction-based distance checks and independently computes capability selection. Inputs include near-maximum physical addresses, empty extents, overlaps, adjacency and unavailable capability combinations.

These models cover valid metadata and bounded configurations. They do not claim exhaustive metadata-corruption, generation-wrap, concurrency, hardware or timing validation. Runtime independence review and rerun evidence is in `reports/runtime-independent-review.txt`; fuzz campaign identities, commands and counts are in `reports/static-fuzz-manifest.txt`.

The final bounded ASan/UBSan campaigns passed with leak detection disabled: 362514 static allocator inputs, 1896533 region inputs, and 464971 frame inputs. GCC11 host and GCC13.2 AArch64/QEMU replay each passed 4096 deterministic inputs per model. No production defect was found in this validation pass.
