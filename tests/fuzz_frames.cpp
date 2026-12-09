// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdint>
#include <mnemosyne/buddy.hpp>
#include <mnemosyne/page.hpp>
using namespace mnemosyne;
// Independent occupancy oracle: no allocator metadata/tree is inspected.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* bytes, std::size_t length)
{
    constexpr std::uint64_t base = 0x100000, page_size = 4096;
    std::array<std::uint64_t, 1> bitmap{};
    std::array<page_record, 32> records{};
    std::array<buddy_node, 63> nodes{};
    page_allocator pages;
    buddy_allocator buddy;
    assert(pages.initialize(base, page_size, 32, bitmap, records) == error::none);
    assert(buddy.initialize(base, page_size, 32, nodes) == error::none);
    std::array<bool, 32> po{}, bo{};
    std::array<page_allocation, 32> ph{};
    std::array<buddy_allocation, 32> bh{};
    auto first = [](const auto& used, std::size_t count, std::size_t align)
    {
        for (std::size_t start = 0; start + count <= 32; ++start)
        {
            if (start % align)
                continue;
            bool clear = true;
            for (std::size_t j = 0; j < count; ++j)
                if (used[start + j])
                    clear = false;
            if (clear)
                return start;
        }
        return std::size_t{32};
    };
    for (std::size_t i = 0; i + 3 < length && i < 4096; i += 4)
    {
        const auto op = bytes[i] % 6;
        const std::size_t slot = bytes[i + 1] % 32;
        if (op == 0 && !ph[slot].owner)
        {
            const std::size_t n = bytes[i + 2] % 34, align = std::size_t{1} << (bytes[i + 3] % 7);
            auto position = n ? first(po, n, align) : 32;
            auto result = pages.allocate(n, align);
            assert(result.status == (!n ? error::invalid_argument
                                        : (position == 32 ? error::exhausted : error::none)));
            if (result)
            {
                assert(result.value.address == base + position * page_size);
                ph[slot] = result.value;
                for (std::size_t j = 0; j < n; ++j)
                    po[position + j] = true;
            }
        }
        else if (op == 1 && ph[slot].owner)
        {
            auto old = ph[slot];
            assert(pages.release(old) == error::none);
            assert(pages.release(old) == error::stale_handle);
            auto start = (old.address - base) / page_size;
            for (std::size_t j = 0; j < old.count; ++j)
                po[start + j] = false;
            ph[slot] = {};
        }
        else if (op == 2 && !bh[slot].owner)
        {
            const unsigned order = bytes[i + 2] % 7;
            const std::size_t n = std::size_t{1} << order;
            const auto position = first(bo, n, n);
            auto result = buddy.allocate(order);
            assert(result.status == (position == 32 ? error::exhausted : error::none));
            if (result)
            {
                assert(result.value.address == base + position * page_size);
                bh[slot] = result.value;
                for (std::size_t j = 0; j < n; ++j)
                    bo[position + j] = true;
            }
        }
        else if (op == 3 && bh[slot].owner)
        {
            auto old = bh[slot];
            assert(buddy.release(old) == error::none);
            assert(buddy.release(old) == error::stale_handle);
            auto start = (old.address - base) / page_size;
            for (std::size_t j = 0; j < (std::size_t{1} << old.order); ++j)
                bo[start + j] = false;
            bh[slot] = {};
        }
        else if (op >= 4)
        {
            auto& occupied = op == 4 ? po : bo;
            const std::size_t n = bytes[i + 2] % 10;
            error expected = (!n || slot + n > 32) ? error::invalid_argument : error::none;
            if (expected == error::none)
                for (std::size_t j = 0; j < n; ++j)
                    if (occupied[slot + j])
                        expected = error::busy;
            const auto result = op == 4 ? pages.reserve(base + slot * page_size, n)
                                        : buddy.reserve(base + slot * page_size, n);
            assert(result == expected);
            if (result == error::none)
                for (std::size_t j = 0; j < n; ++j)
                    occupied[slot + j] = true;
        }
        std::size_t pf = 0, bf = 0;
        for (std::size_t j = 0; j < 32; ++j)
        {
            pf += !po[j];
            bf += !bo[j];
        }
        assert(pages.free_pages() == pf && buddy.free_pages() == bf);
        assert(pages.verify() == error::none && buddy.verify() == error::none);
    }
    for (auto h : ph)
        if (h.owner)
            assert(pages.release(h) == error::none);
    for (auto h : bh)
        if (h.owner)
            assert(buddy.release(h) == error::none);
    assert(pages.verify() == error::none && buddy.verify() == error::none);
    return 0;
}
