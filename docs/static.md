# Pools and arenas

Include `mnemosyne/pool.hpp` for runtime `fixed_pool`, inline-storage `static_pool<BlockSize, Count, Alignment>`, and `object_pool<T, Count>`. Include `mnemosyne/arena.hpp` for a raw-storage bump arena.

All storage is caller-owned or inline. Instances cannot be copied or moved. Operations require external serialization; no ISR or priority scheduling claims are made. No component calls the system allocator. A resource view can wrap a fixed pool or arena using `as_resource`.

## Fixed pools

`fixed_pool::initialize(bytes, slots, block_size, alignment)` accepts one `pool_slot` per block. Storage must start at the requested alignment and contain at least `round_up(block_size, alignment) * slots.size()` bytes. Metadata and managed storage must not overlap. Block capacity is the rounded size. Initialization rejects invalid arithmetic and refuses to replace a pool with live allocations. The allocator neither constructs nor destroys payload objects.

Allocation and release take constant work. The free-list indices and live flags reside in separate metadata, not writable payload bytes. Exact block boundaries and live flags reject interior pointers and double releases. Index checks detect some metadata corruption, but are not a memory protection mechanism. Caller-provided metadata must remain private to the allocator. Raw pointers cannot identify stale ownership after the same block is allocated again.

Capacity, allocated bytes and free bytes count complete blocks; requested bytes count user requests; metadata bytes are `sizeof(pool_slot) * count`, excluding the allocator control object. `largest_free_block` is one rounded block when any is available. The control object's size is measured with `sizeof(fixed_pool)` for the target ABI. `static_pool` embeds both backing bytes and metadata and rounds block size identically.

## Typed objects

`object_pool<T,N>::create(args...)` accepts nothrow constructors and returns a pool-specific generation handle. `get(handle)` returns a borrowed `T*`; it is invalidated by destruction. `destroy(handle)` invokes the destructor and increments the generation. Generation rollover permanently retires a slot, avoiding stale generation reuse. `clear()` and the pool destructor destroy remaining objects. Destructors must be nothrow. Handles must not outlive their pool; recreating a pool at the same address is not protected by these handles.

Creation scans at most N inline slots. Get/destroy take constant work. Each slot contains `sizeof(T)` storage plus a 64-bit generation, live flag and ABI padding; the exact budget is `sizeof(object_pool<T,N>)`. This is a bounded object store, not a lock-free implementation.

## Arenas

`arena(span<byte>)` advances an offset with checked size and address alignment. Zero-sized allocation is invalid. Individual non-null release returns `incompatible`; null release succeeds. `checkpoint()` captures an opaque owner, offset and epoch. `rollback(marker)` reclaims everything after the checkpoint and invalidates **all** existing markers, including older checkpoints. `reset()` reclaims everything. Failed allocation or invalid rollback leaves the cursor unchanged. At epoch exhaustion rollback/reset refuse further reclamation rather than accepting reused tokens.

The caller must destroy objects and terminate all borrows into reclaimed storage **before** reset or rollback. The arena has no destructor registry. Capacity is the supplied span size, while `used()` includes alignment padding. Arena operations take constant work. A separate LIFO stack allocator and multi-size slab selector are not implemented by these components.

## Provenance and validation

Elysium `kernel/inc/kernel/block_pool.hpp`, `kernel/src/core/block_pool.cpp`, and `test/kernel/test_block_pool.cpp` were inspected read-only. They use an in-payload pointer free list with caller synchronization. Mnemosyne is a new implementation with separate metadata and checked `size_t` arithmetic; no Elysium source was copied. Historical regression scenarios retained in new tests include unique blocks, exhaustion, full recovery, invalid pointers, alignment, reuse and accounting. Additional coverage includes double release, overflow, overlapping metadata, live reinitialization, 256 occupancy-subset transitions, typed lifetime destruction, foreign/stale handles, and stale/foreign arena checkpoints.

`tests/test_static.cpp` is a standalone assertion-based executable. Tests first failed to compile before implementation; the implemented test runs with exceptions and RTTI disabled. These are regression and bounded-state tests, not formal verification or a soak campaign.
