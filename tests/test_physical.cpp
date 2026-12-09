// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdio>
#include <mnemosyne/dma.hpp>
#include <mnemosyne/lease.hpp>
#include <mnemosyne/page.hpp>
#include <mnemosyne/region.hpp>
using namespace mnemosyne;
struct hooks_state
{
    bool done{};
    int prepared{}, completed{}, unmapped{}, releases{};
};
int main()
{
    std::array<std::uint64_t, 2> bits{};
    std::array<page_record, 65> records{};
    page_allocator p;
    assert(p.initialize(0x100000000ULL, 4096, 65, bits, records) == error::none);
    assert(p.reserve(0x100001000ULL, 2) == error::none);
    assert(p.free_pages() == 63);
    auto a = p.allocate(4, 4);
    assert(a && a.value.address % 16384 == 0);
    assert(p.release(a.value) == error::none);
    assert(p.release(a.value) == error::stale_handle);
    auto b = p.allocate(4, 4);
    assert(b && b.value.address == a.value.address);
    assert(p.release(a.value) == error::stale_handle);
    assert(p.reserve(b.value.address, 1) == error::busy);
    assert(p.allocate(66).status == error::exhausted);
    assert(p.release(b.value) == error::none);
    std::array<page_allocation, 63> live{};
    for (auto& h : live)
    {
        auto r = p.allocate(1);
        assert(r);
        h = r.value;
    }
    assert(!p.allocate(1));
    for (auto h : live)
        assert(p.release(h) == error::none);
    assert(p.free_pages() == 63);
    assert(p.initialize(UINT64_MAX - 4095, 4096, 65, bits, records) == error::overflow);
    assert(p.free_pages() == 63); // Failed initialization preserves configuration.
    std::array<region_descriptor, 2> regions{
        {{0x1000, 0x1000, capability::read | capability::write, {}},
         {0x3000, 0x1000, capability::read | capability::dma, {}}}};
    region_manager rm;
    assert(rm.initialize(regions) == error::none);
    assert(rm.select(capability::dma).value == 1);
    assert(rm.select(capability::execute).status == error::incompatible);
    regions[1].begin = 0x1800;
    region_manager invalid;
    assert(invalid.initialize(regions) == error::invalid_argument);
    alignas(64) std::array<std::byte, 128> memory{};
    hooks_state state;
    resource owner{&state, nullptr, [](void* v, void*) noexcept
                   {
                       ++static_cast<hooks_state*>(v)->releases;
                       return error::none;
                   }};
    dma_hooks hooks{&state,
                    [](void*, allocation, dma_direction) noexcept -> result<std::uint64_t>
                    { return {0x2000}; },
                    [](void* v, allocation, dma_direction) noexcept
                    {
                        ++static_cast<hooks_state*>(v)->prepared;
                        return error::none;
                    },
                    [](void* v) noexcept { return static_cast<hooks_state*>(v)->done; },
                    [](void* v, allocation, dma_direction) noexcept
                    {
                        ++static_cast<hooks_state*>(v)->completed;
                        return error::none;
                    },
                    [](void* v, std::uint64_t, std::size_t) noexcept
                    { ++static_cast<hooks_state*>(v)->unmapped; }};
    dma_buffer dma;
    assert(dma.initialize({memory.data(), memory.size()}, owner, hooks, 64) == error::none);
    assert(dma.submit(dma_direction::from_device) == error::none);
    assert(dma.cpu_view().status == error::busy);
    assert(dma.release() == error::busy);
    assert(dma.complete() == error::busy);
    state.done = true;
    assert(dma.complete() == error::none);
    assert(dma.cpu_view());
    assert(state.prepared == 1 && state.completed == 1 && state.unmapped == 1);
    assert(dma.release() == error::none);
    assert(state.releases == 1);
    {
        exclusive_lease one(owner, {memory.data(), memory.size()});
        exclusive_lease two(static_cast<exclusive_lease&&>(one));
        assert(!one.view().data);
        assert(two.view().size == 128);
    }
    assert(state.releases == 2);
    shared_lease_control control;
    {
        auto first = shared_read_lease::create(control, owner, {memory.data(), memory.size()});
        assert(first);
        auto second = first.value.share();
        assert(second && control.references() == 2);
        assert(shared_read_lease::create(control, owner, {memory.data(), memory.size()}).status ==
               error::busy);
        assert(first.value.reset() == error::none);
        assert(state.releases == 2);
        assert(second.value.view().size() == 128);
    }
    assert(control.references() == 0 && state.releases == 3);
    // Independent shadow occupancy, using individual page booleans rather than allocator metadata.
    std::array<std::uint64_t, 2> random_bits{};
    std::array<page_record, 65> random_records{};
    page_allocator random_pages;
    assert(random_pages.initialize(0x200000000ULL, 4096, 65, random_bits, random_records) ==
           error::none);
    std::array<bool, 65> shadow{};
    std::array<page_allocation, 65> handles{};
    std::uint64_t seed = 0x123456789abcULL;
    std::size_t verified_allocations = 0, verified_releases = 0;
    for (std::size_t operation = 0; operation < 100000; ++operation)
    {
        seed ^= seed << 13;
        seed ^= seed >> 7;
        seed ^= seed << 17;
        auto slot = static_cast<std::size_t>(seed % handles.size());
        if (handles[slot].count)
        {
            auto h = handles[slot];
            auto start = static_cast<std::size_t>((h.address - 0x200000000ULL) / 4096);
            assert(random_pages.release(h) == error::none);
            for (std::size_t j = 0; j < h.count; ++j)
            {
                assert(shadow[start + j]);
                shadow[start + j] = false;
            }
            handles[slot] = {};
            ++verified_releases;
        }
        else
        {
            auto count = static_cast<std::size_t>(1 + (seed >> 8) % 9);
            auto alignment = static_cast<std::size_t>(1ULL << ((seed >> 16) % 4));
            std::size_t expected = shadow.size();
            for (std::size_t start = 0; start + count <= shadow.size(); ++start)
            {
                if (start % alignment)
                    continue;
                bool available = true;
                for (std::size_t j = 0; j < count; ++j)
                    available = available && !shadow[start + j];
                if (available)
                {
                    expected = start;
                    break;
                }
            }
            auto actual = random_pages.allocate(count, alignment);
            assert(static_cast<bool>(actual) == (expected != shadow.size()));
            if (actual)
            {
                assert(actual.value.address == 0x200000000ULL + expected * 4096);
                for (std::size_t j = 0; j < count; ++j)
                {
                    assert(!shadow[expected + j]);
                    shadow[expected + j] = true;
                }
                handles[slot] = actual.value;
                ++verified_allocations;
            }
        }
        std::size_t expected_free = 0;
        for (bool occupied : shadow)
            if (!occupied)
                ++expected_free;
        assert(random_pages.free_pages() == expected_free);
    }
    for (auto h : handles)
        if (h.count)
        {
            assert(random_pages.release(h) == error::none);
            ++verified_releases;
        }
    assert(random_pages.free_pages() == 65 && verified_allocations == verified_releases);
    std::printf(
        "physical model: %zu allocations, %zu releases; regions, DMA and lease tests passed\n",
        verified_allocations, verified_releases);
}
