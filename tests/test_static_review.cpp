// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdio>
#include <mnemosyne/arena.hpp>
#include <mnemosyne/pool.hpp>
using namespace mnemosyne;
int main()
{
    alignas(64) std::array<std::byte, 256> memory{};
    std::array<pool_slot, 8> slots{};
    fixed_pool pool;
    assert(pool.allocate(1, 1).status == error::invalid_argument);
    assert(pool.initialize(memory, slots, 17, 32) == error::none);
    // Configured blocks include their rounded alignment capacity.
    auto full = pool.allocate(32, 32);
    assert(full);
    assert(pool.release(full.value.data) == error::none);
    auto saved = slots[0].next;
    slots[0].next = 999;
    assert(pool.allocate(1, 1).status == error::corrupt);
    slots[0].next = saved;
    assert(pool.stats().live_allocations == 0);
    assert(pool.initialize(memory, slots, 32, 32) == error::none);
    std::array<void*, 8> pointers{};
    for (auto& p : pointers)
    {
        auto a = pool.allocate(1, 1);
        assert(a);
        p = a.value.data;
    }
    for (auto p : pointers)
        assert(pool.release(static_cast<std::byte*>(p) + 1) == error::invalid_pointer);
    assert(pool.stats().live_allocations == 8);
    for (auto p : pointers)
        assert(pool.release(p) == error::none);
    for (std::size_t shift = 0; shift < 64; ++shift)
    {
        arena a(std::span<std::byte>(memory).subspan(shift));
        for (std::size_t alignment = 1; alignment <= 64; alignment *= 2)
        {
            auto before = a.checkpoint();
            auto used = a.used();
            auto block = a.allocate(3, alignment);
            if (block)
            {
                assert(reinterpret_cast<std::uintptr_t>(block.value.data) % alignment == 0);
                assert(a.rollback(before) == error::none && a.used() == used);
            }
        }
        auto old = a.checkpoint();
        assert(a.reset() == error::none);
        assert(a.allocate(1, 1));
        assert(a.rollback(old) == error::stale_handle);
    }
    std::puts("independent static review regressions passed");
}
