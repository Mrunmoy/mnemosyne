// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <mnemosyne/arena.hpp>
#include <mnemosyne/dma.hpp>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/lease.hpp>
#include <mnemosyne/page.hpp>
#include <mnemosyne/pool.hpp>
#include <mnemosyne/region.hpp>
#include <mnemosyne/synchronized.hpp>
#include <mnemosyne/tlsf.hpp>

// Explicit instantiation retains header-only member code in dependency audits.
template class mnemosyne::first_fit_heap<32>;

template class mnemosyne::static_pool<64, 8, 32>;
template class mnemosyne::object_pool<unsigned, 8>;

extern "C" mnemosyne::error probe_pool(mnemosyne::fixed_pool& p, std::span<std::byte> bytes,
                                       std::span<mnemosyne::pool_slot> slots) noexcept
{
    auto status = p.initialize(bytes, slots, 32, 32);
    if (status != mnemosyne::error::none)
        return status;
    auto a = p.allocate(16, 16);
    if (!a)
        return a.status;
    return p.release(a.value.data);
}
extern "C" mnemosyne::error probe_objects(mnemosyne::object_pool<unsigned, 8>& p,
                                          unsigned value) noexcept
{
    auto h = p.create(value);
    if (!h)
        return h.status;
    auto object = p.get(h.value);
    if (!object)
        return object.status;
    *object.value += 1;
    return p.destroy(h.value);
}
extern "C" mnemosyne::error probe_arena(mnemosyne::arena& a, std::size_t size) noexcept
{
    auto marker = a.checkpoint();
    auto p = a.allocate(size, 64);
    if (!p)
        return p.status;
    return a.rollback(marker);
}
extern "C" mnemosyne::error probe_pages(mnemosyne::page_allocator& p,
                                        std::span<std::uint64_t> bitmap,
                                        std::span<mnemosyne::page_record> records) noexcept
{
    auto e = p.initialize(UINT64_C(0x100000000), 4096, records.size(), bitmap, records);
    if (e != mnemosyne::error::none)
        return e;
    e = p.reserve(UINT64_C(0x100000000), 1);
    if (e != mnemosyne::error::none)
        return e;
    auto a = p.allocate(2, 2);
    if (!a)
        return a.status;
    return p.release(a.value);
}
extern "C" mnemosyne::error
probe_regions(mnemosyne::region_manager& manager,
              std::span<const mnemosyne::region_descriptor> regions) noexcept
{
    auto e = manager.initialize(regions);
    if (e != mnemosyne::error::none)
        return e;
    auto allocation = manager.allocate(32, 32, mnemosyne::capability::dma);
    return allocation.status;
}
extern "C" mnemosyne::error probe_dma(mnemosyne::dma_buffer& dma, mnemosyne::allocation memory,
                                      mnemosyne::resource resource,
                                      mnemosyne::dma_hooks hooks) noexcept
{
    auto e = dma.initialize(memory, resource, hooks, 32);
    if (e != mnemosyne::error::none)
        return e;
    e = dma.submit(mnemosyne::dma_direction::bidirectional);
    if (e != mnemosyne::error::none)
        return e;
    e = dma.complete();
    if (e != mnemosyne::error::none)
        return e;
    return dma.release();
}
extern "C" mnemosyne::error probe_leases(mnemosyne::resource r, mnemosyne::allocation allocation,
                                         mnemosyne::shared_lease_control& c) noexcept
{
    auto lease = mnemosyne::shared_read_lease::create(c, r, allocation);
    if (!lease)
        return lease.status;
    auto second = lease.value.share();
    if (!second)
        return second.status;
    auto e = second.value.reset();
    if (e != mnemosyne::error::none)
        return e;
    return lease.value.reset();
}
extern "C" mnemosyne::error probe_exclusive(mnemosyne::resource r,
                                            mnemosyne::allocation allocation) noexcept
{
    mnemosyne::exclusive_lease first(r, allocation);
    mnemosyne::exclusive_lease second(static_cast<mnemosyne::exclusive_lease&&>(first));
    return second.reset();
}

extern "C" mnemosyne::error probe_segregated(std::span<std::byte> memory, std::size_t size) noexcept
{
    mnemosyne::segregated_heap h;
    auto initialized = h.initialize(memory);
    if (initialized != mnemosyne::error::none)
        return initialized;
    auto a = h.allocate(size, 32);
    if (!a)
        return a.status;
    auto b = h.reallocate(a.value.data, size + 1);
    if (b)
        (void)h.release(b.value.data);
    else
        (void)h.release(a.value.data);
    auto z = h.callocate(2, size, 16);
    if (z)
        (void)h.release(z.value.data);
    return h.verify();
}
struct probe_lock
{
    void lock() noexcept {}
    void unlock() noexcept {}
};
template class mnemosyne::synchronized_allocator<mnemosyne::first_fit_heap<32>, probe_lock>;

#include <mnemosyne/buddy.hpp>
#include <mnemosyne/hardened.hpp>
#include <mnemosyne/slab.hpp>
#include <mnemosyne/stack.hpp>
template class mnemosyne::hardened_resource<16, false>;
template class mnemosyne::hardened_resource<16, true>;
extern "C" mnemosyne::error probe_buddy(mnemosyne::buddy_allocator& buddy,
                                        std::span<mnemosyne::buddy_node> nodes) noexcept
{
    auto e = buddy.initialize(UINT64_C(0x100000000), 4096, 16, nodes);
    if (e != mnemosyne::error::none)
        return e;
    e = buddy.reserve(UINT64_C(0x100000000), 1);
    if (e != mnemosyne::error::none)
        return e;
    auto a = buddy.allocate(2);
    if (!a)
        return a.status;
    e = buddy.release(a.value);
    if (e != mnemosyne::error::none)
        return e;
    return buddy.verify();
}
extern "C" mnemosyne::error probe_slab(mnemosyne::slab_allocator& slab,
                                       std::span<const mnemosyne::slab_class> classes,
                                       std::span<mnemosyne::slab_record> records) noexcept
{
    auto e = slab.initialize(classes, records, true);
    if (e != mnemosyne::error::none)
        return e;
    auto a = slab.allocate(32, 32);
    if (!a)
        return a.status;
    return slab.release(a.value.data);
}
extern "C" mnemosyne::error probe_stack(mnemosyne::stack_allocator& stack,
                                        std::span<std::byte> memory,
                                        std::span<mnemosyne::stack_record> records) noexcept
{
    auto e = stack.initialize(memory, records);
    if (e != mnemosyne::error::none)
        return e;
    auto a = stack.allocate(32, 32);
    if (!a)
        return a.status;
    return stack.release(a.value.data);
}
#include <mnemosyne/tlsf_bounded.hpp>
template class mnemosyne::tlsf_bounded<false>;
template class mnemosyne::tlsf_bounded<true>;

#include "recovery_probe.cpp"

#include <mnemosyne/compact_heap.hpp>
#include <mnemosyne/page_sharing.hpp>
#include <mnemosyne/page_zones.hpp>
template class mnemosyne::tlsf_bounded<false, 65536, 4>;
extern "C" mnemosyne::error probe_compact(mnemosyne::compact_heap& heap,
                                          std::span<std::byte> memory) noexcept
{
    auto e = heap.initialize(memory);
    if (e != mnemosyne::error::none)
        return e;
    auto a = heap.allocate(17, 64);
    if (!a)
        return a.status;
    auto b = heap.reallocate(a.value.data, 99);
    if (b)
        return heap.release(b.value.data);
    return heap.release(a.value.data);
}
extern "C" mnemosyne::error
probe_page_sharing(mnemosyne::page_reference_pool& pool, mnemosyne::page_allocator& source,
                   mnemosyne::page_allocation allocation,
                   std::span<mnemosyne::page_owner_record> owners,
                   std::span<mnemosyne::page_reference_record> refs) noexcept
{
    auto e = pool.initialize(owners, refs);
    if (e != mnemosyne::error::none)
        return e;
    auto a = pool.adopt(source, allocation);
    if (!a)
        return a.status;
    auto b = pool.share(a.value);
    if (b)
    {
        e = pool.release(b.value);
        if (e != mnemosyne::error::none)
            return e;
    }
    return pool.release(a.value);
}
extern "C" mnemosyne::error probe_page_zones(mnemosyne::page_zone_manager& manager,
                                             std::span<const mnemosyne::page_zone> zones) noexcept
{
    auto e = manager.initialize(zones);
    if (e != mnemosyne::error::none)
        return e;
    auto a = manager.allocate(2, 2, 1, true);
    if (!a)
        return a.status;
    return manager.release(a.value);
}
